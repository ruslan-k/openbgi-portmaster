/*
 * This file is part of OpenBGI (https://openbgi.net).
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * font.c - glyph rasteriser, glyph cache and font cache (inc/bgi/gfx/font.h)
 *
 * The original draws each character with GDI into an 8-bit DIB whose
 * palette runs from white (index 0) to black (255), at gAaScale times the
 * requested size, and then averages gAaScale x gAaScale blocks into a
 * (2*size) x size coverage cell.  Only the GDI call itself is delegated to
 * the OS layer (OS_FontRender); the oversampling, the box filter, the
 * cell layout, the ink-extent metrics and the LRU cache are reproduced
 * here exactly.  The painting helpers at the end turn a coverage cell into
 * pixels of a bitmap in the three screen formats.
 */
#include "bgi/gfx/font.h"
#include "bgi/gfx/bmpops.h" // FontNames_Resolve
#include "bgi/strutil.h"    // TextPutChar

// ---- antialiasing parameters ("90 0D") ---------------------------------------------------------
int gAaShift = 0;
int gAaScale = 1;
int gAaRowShift = 0;

/* "90 0D": level 0..3 selects the oversampling (2, 4, 8 or 16 samples per
 * axis); levels above 3 are ignored (0), negative levels switch
 * oversampling off.  1 when applied.  The globals are read both when a
 * font is created (the buffer size) and when a glyph is rendered (the
 * filter), so a change does not apply cleanly to fonts already open. */
int Gfx_SetAntialias(int level)
{
	/* BGI_AA_LEVEL overrides whatever the game asks for: the frame is halved
	 * onto a 640x480 panel, so supersampled glyphs only survive as blur. */
	static int forced = -2;
	if(forced == -2)
	{
		const char* e = getenv("BGI_AA_LEVEL");
		forced = e ? atoi(e) : -2;
	}
	if(forced != -2)
		level = forced;
	if(level > 3)
		return 0;
	switch(level)
	{
		case 0:
			gAaShift = 2;
			gAaScale = 2;
			gAaRowShift = 1;
			break;
		case 1:
			gAaShift = 4;
			gAaScale = 4;
			gAaRowShift = 2;
			break;
		case 2:
			gAaShift = 6;
			gAaScale = 8;
			gAaRowShift = 3;
			break;
		case 3:
			gAaShift = 8;
			gAaScale = 16;
			gAaRowShift = 4;
			break;
		default:
			gAaShift = 0;
			gAaScale = 1;
			gAaRowShift = 0;
			break; // level < 0
	}
	return 1;
}

// ---- FontRaster --------------------------------------------------------------------------------

FontRaster_t* FontRaster_New(void)
{
	FontRaster_t* f = (FontRaster_t*)BGI_Alloc(sizeof *f);
	memset(f, 0, sizeof *f);
	f->pool = (uint8_t*)BGI_Alloc(2); // placeholders, replaced by init
	f->slots = (GlyphSlot_t*)BGI_Alloc(2 * sizeof(GlyphSlot_t));
	return f;
}

// release the OS font and the oversampling buffer; the cells stay allocated
void FontRaster_Close(FontRaster_t* f)
{
	if(!f->open)
		return;
	OS_FontClose(f->os);
	f->os = NULL;
	BGI_Free(f->ss);
	f->ss = NULL;
	f->open = 0;
}

void FontRaster_Delete(FontRaster_t* f)
{
	FontRaster_Close(f);
	BGI_Free(f->pool);
	BGI_Free(f->slots);
	BGI_Free(f);
}

// the glyph cells and the cache slots for `capacity` glyphs of `size`
static void FontRaster_AllocCells(FontRaster_t* f, int size, int capacity)
{
	int i;
	f->cellW = size * 2;
	f->cellBytes = f->cellW * size;
	BGI_Free(f->pool);
	f->pool = (uint8_t*)BGI_Alloc((size_t)f->cellBytes * (size_t)capacity);
	BGI_Free(f->slots);
	f->slots = (GlyphSlot_t*)BGI_Alloc((size_t)capacity * sizeof(GlyphSlot_t));
	f->capacity = capacity;
	f->used = 0;
	f->lru = NULL;
	for(i = 0; i < capacity; i++)
	{
		memset(&f->slots[i], 0, sizeof f->slots[i]);
		f->slots[i].g.pixels = f->pool + (size_t)i * f->cellBytes;
	}
}

/* open the OS font at gAaScale times the size, with the average
 * (half-width) character width gAaScale * size * widthPct / 200 so that a
 * full-width glyph fills the whole cell, and allocate the oversampling
 * buffer of renderW * gAaScale x gAaScale * size bytes (rows dword
 * aligned).  1 ok, 0 when the OS refuses the font. */
static int FontRaster_CreateFont(FontRaster_t* f, const char* face, int size, int widthPct, int bold, int italic)
{
	f->glyphW = (size * widthPct) / 100;
	// an italic font gets a DIB a quarter wider for the shear
	f->renderW = italic ? (size * widthPct * 5) / 400 : f->glyphW;
	if(f->renderW > f->cellW)
		f->renderW = f->cellW;
	f->ssH = gAaScale * size;
	f->ssW = f->renderW * gAaScale;
	f->os = OS_FontOpen(face, f->ssH, (gAaScale * size * widthPct) / 200, bold, italic);
	if(!f->os)
		return 0;
	f->ssPitch = (f->ssW + 3) & ~3; // DIB rows are dword aligned
	f->ssBytes = f->ssPitch * f->ssH;
	f->ss = (uint8_t*)BGI_Alloc((size_t)(f->ssBytes ? f->ssBytes : 1));
	f->size = size;
	f->widthPct = widthPct;
	f->bold = bold;
	f->italic = italic;
	return 1;
}

/* (re)open the rasteriser: `capacity` glyphs are cached.  0 ok, 0x80000001
 * capacity < 2, 0x80000002 size not 4..200, 0x80000003 width not 25..200,
 * 0x80000004 the font could not be created. */
int FontRaster_Init(FontRaster_t* f, const char* face, int size, int widthPct, int bold, int italic, int capacity)
{
	/* BGI_FONT_SCALE: percentage applied to the game's requested cell height.
	 * The frame is halved onto a 640x480 panel, so the text reads small; the
	 * whole cell layout follows `size`, so scaling here is self-consistent. */
	static int pct = -1;
	int req = size;
	if(pct < 0)
	{
		const char* e = getenv("BGI_FONT_SCALE");
		pct = e ? atoi(e) : 100;
		if(pct < 50 || pct > 300)
			pct = 100;
	}
	size = (size * pct + 50) / 100;
	/* BGI_FONT_FLOOR: the scripts ask for the speaker name at two very
	 * different sizes - about 9 px in some scenes and 26 in others - so the
	 * name is either unreadable or right. A floor on the cell height makes
	 * every font at least this big, whatever path opened it. */
	{
		static int floor_px = -1;
		if(floor_px < 0)
		{
			const char* e = getenv("BGI_FONT_FLOOR");
			floor_px = e ? atoi(e) : 0;
			if(floor_px < 4 || floor_px > 64)
				floor_px = 0;
		}
		if(floor_px > 0 && size < floor_px)
			size = floor_px;
	}
	/* BGI_FONT_SMALL: the story text is requested at 9 px in the 1280x960
	 * frame, i.e. 7 px after the halving, while menus ask for 26-38 px. A
	 * separate multiplier for the small requests lets the dialogue grow to a
	 * readable size without blowing up the menus. */
	{
		static int small = -1, smallmul = -1;
		if(small < 0)
		{
			const char* e = getenv("BGI_FONT_SMALL");
			small = e ? atoi(e) : 0;
			e = getenv("BGI_FONT_SMALL_MUL");
			smallmul = e ? atoi(e) : 3;
			if(smallmul < 1)
				smallmul = 1;
		}
		if(small > 0 && req <= small)
			size = req * smallmul;
	}
	/* BGI_FONT_MIN: a floor for any request that still ends up too small */
	{
		static int mn = -1;
		if(mn < 0)
		{
			const char* e = getenv("BGI_FONT_MIN");
			mn = e ? atoi(e) : 0;
		}
		if(mn > 0 && size < mn)
			size = mn;
	}
	if(getenv("BGI_FONT_DEBUG"))
		fprintf(stderr, "font: req=%d pct=%d final=%d cap=%d\n", req, pct, size, capacity);
	FontRaster_Close(f);
	if(capacity < 2)
		return (int)0x80000001;
	if(size < 4 || size > 512)
		return (int)0x80000002;
	if(widthPct < 25 || widthPct > 200)
		return (int)0x80000003;
	FontRaster_AllocCells(f, size, capacity);
	if(!FontRaster_CreateFont(f, face, size, widthPct, bold, italic))
		return (int)0x80000004;
	f->open = 1;
	return 0;
}

/* draw one character through the OS layer and reduce it into `cell`
 * (box filter of gAaScale x gAaScale samples, or a plain copy without
 * oversampling); the columns right of renderW are cleared.  Fills the ink
 * extent into g->left .. g->bottom. */
static void FontRaster_Render(FontRaster_t* f, Glyph_t* g, uint8_t* cell, int code)
{
	char str[8];
	int len, x, y, size = f->size, cw = f->cellW, gw = f->renderW;

	// the character's bytes in the text encoding (Shift-JIS, or UTF-8 from "81 00")
	len = TextPutChar(str, (uint32_t)code);
	str[len] = 0;
	memset(f->ss, 0, (size_t)f->ssBytes);
	OS_FontRender(f->os, str, len, f->ss, f->ssPitch, f->ssW, f->ssH);

	if(code == 0x20 || code == (gTextUtf8 ? 0x3000 : 0x8140))
	{ // spaces: blank cell, half advance
		memset(cell, 0, (size_t)f->cellBytes);
		g->left = 0;
		g->top = 0;
		g->right = size / 2 - 1;
		g->bottom = size - 1;
		return;
	}

	if(gAaScale > 1)
	{
		const uint8_t* rowBase = f->ss;
		uint8_t* d = cell;
		for(y = 0; y < size; y++)
		{
			const uint8_t* col = rowBase;
			for(x = 0; x < gw; x++)
			{
				const uint8_t* p = col;
				int sum = 0, i, j;
				for(j = 0; j < gAaScale; j++, p += f->ssPitch)
					for(i = 0; i < gAaScale; i++)
						sum += p[i];
				*d++ = (uint8_t)(sum >> gAaShift);
				col += gAaScale;
			}
			for(; x < cw; x++)
				*d++ = 0;
			rowBase += f->ssPitch << gAaRowShift;
		}
	}
	else
	{
		const uint8_t* s = f->ss;
		uint8_t* d = cell;
		for(y = 0; y < size; y++)
		{
			memcpy(d, s, (size_t)gw);
			memset(d + gw, 0, (size_t)(cw - gw));
			d += cw;
			s += f->ssPitch;
		}
	}

	// ink extent: first and last column with a non-zero sample.  The
	// original leaves both uninitialised for a glyph without ink; a full
	// blank cell is used here.
	g->left = 0;
	g->right = f->glyphW - 1;
	g->top = 0;
	g->bottom = size - 1;
	for(x = 0; x < gw; x++)
	{
		for(y = 0; y < size; y++)
			if(cell[y * cw + x])
				break;
		if(y < size)
		{
			g->left = x;
			break;
		}
	}
	for(x = gw - 1; x >= 0; x--)
	{
		for(y = 0; y < size; y++)
			if(cell[y * cw + x])
				break;
		if(y < size)
		{
			g->right = x;
			break;
		}
	}
}

/* fetch the glyph of `code`, rendering it on a miss.  The slots form a
 * singly linked list from `lru`: a hit moves the slot to the front, a miss
 * takes a fresh slot while there are any and otherwise recycles the last
 * one visited.  *out receives a copy of the glyph record (its `pixels`
 * point into the cache and stay valid until the slot is recycled); the
 * result is `out`. */
const Glyph_t* FontRaster_Glyph(FontRaster_t* f, Glyph_t* out, int code)
{
	GlyphSlot_t *prev = NULL, *s = f->lru;
	int i;
	for(i = 0; i < f->used && s; i++)
	{
		if(s->g.code == code)
			break;
		prev = s;
		s = s->next;
	}
	if(i < f->used && s)
	{ // hit: unlink
		if(prev)
			prev->next = s->next;
		else
			f->lru = s->next;
	}
	else
	{
		if(f->used < f->capacity)
			s = &f->slots[f->used++];
		else
		{
			s = prev; // the tail becomes the new head
			if(!s)
				s = &f->slots[0];
		}
		s->g.code = code;
		s->g.dbcs = code >= 0x100;
		FontRaster_Render(f, &s->g, s->g.pixels, code);
	}
	s->next = f->lru;
	f->lru = s;
	*out = s->g;
	return out;
}

// ---- FontCache ---------------------------------------------------------------------------------

FontCache_t* FontCache_New(void)
{
	FontCache_t* c = (FontCache_t*)BGI_Alloc(sizeof *c);
	memset(c, 0, sizeof *c);
	c->defaultAmount = 0x40;
	return c;
}

// close every open font and drop the requests
void FontCache_Delete(FontCache_t* c)
{
	FontReq_t* r = c->requests;
	FontEntry_t* e = c->entries;
	while(r)
	{
		FontReq_t* n = r->next;
		BGI_Free(r);
		r = n;
	}
	while(e)
	{
		FontEntry_t* n = e->next;
		if(e->font)
			FontRaster_Delete(e->font);
		BGI_Free(e);
		e = n;
	}
	BGI_Free(c);
}

/* the original compares face names with its own two-bytes-at-a-time
 * strcmp; equality is all that matters */
static int SameFace(const char* a, const char* b)
{
	return strcmp(a, b) == 0;
}

/* "90 0E": remember that `amount` glyphs are to be cached for the font
 * (face, size, width, bold); a request for the same font is updated.
 * With a name, the parameters are checked first: 0x80000002 size not
 * 4..200, 0x80000003 width not 25..200, 0x80000001 amount < 2.  Without a
 * name a request with an empty name is added unchecked.  0 ok. */
int FontCache_Request(FontCache_t* c, const char* name, int size, int widthPct, int bold, int amount)
{
	FontReq_t* r;
	if(name)
	{
		if(size < 4 || size > 512)
			return (int)0x80000002;
		if(widthPct < 25 || widthPct > 200)
			return (int)0x80000003;
		if(amount < 2)
			return (int)0x80000001;
		for(r = c->requests; r; r = r->next)
		{
			if(SameFace(name, r->name) && r->size == size && r->widthPct == widthPct && ((bold != 0) == (r->bold != 0)))
			{
				r->amount = amount;
				return 0;
			}
		}
	}
	r = (FontReq_t*)BGI_Alloc(sizeof *r);
	memset(r, 0, sizeof *r);
	if(name)
		strncpy(r->name, name, sizeof r->name - 1);
	r->size = size;
	r->widthPct = widthPct;
	r->bold = bold;
	r->amount = amount;
	r->next = c->requests;
	c->requests = r;
	return 0;
}

// the glyph amount requested for a font, or the default (0x40)
int FontCache_AmountFor(FontCache_t* c, const char* name, int size, int widthPct, int bold)
{
	FontReq_t* r;
	for(r = c->requests; r; r = r->next)
		if(SameFace(name, r->name) && r->size == size && r->widthPct == widthPct && ((bold != 0) == (r->bold != 0)))
			return r->amount;
	return c->defaultAmount;
}

/* find the open font (face, size, width, bold) or open it (the face name
 * resolved through FontNames_Resolve, the glyph amount from the requests)
 * and append it to the list; *handle receives its number, one above the
 * last entry's.  0 ok, or the FontRaster_Init error (*handle is 0 then). */
/* BGI_FONT_LOGICAL / BGI_FONT_SMALL_BOOST: the game draws at 1280x960 and the
 * panel is 640x480, so the logical cell is scaled before the rasteriser sees it.
 * The story text comes through FontCache_Open, the speaker name through
 * Markup_OpenFont, which calls the rasteriser directly - both call this, or the
 * name stays at the script size and is clipped by its plate. */
int FontScale_Env(int size)
{
	int req = size;
	static int pct = -1, sm = -1, mul = -1;
	if(pct < 0)
	{
		const char* e = getenv("BGI_FONT_LOGICAL");
		pct = e ? atoi(e) : 100;
		if(pct < 50 || pct > 300)
			pct = 100;
		e = getenv("BGI_FONT_SMALL_BOOST");
		sm = e ? atoi(e) : 0;
		e = getenv("BGI_FONT_SMALL_BOOST_MUL");
		mul = e ? atoi(e) : 2;
		if(mul < 1)
			mul = 1;
	}
	if(pct != 100)
		size = (size * pct + 50) / 100;
	if(sm > 0 && size <= sm)
		size *= mul;
	/* BGI_FONT_MAX_SIZE: the speaker name is laid out into a bitmap whose
	 * height is fixed by the game at 46 px in the 1280x960 frame, so a
	 * scaled name taller than that is clipped at the top. The name is the
	 * biggest class the scripts ask for; the body is smaller and has room. */
	{
		static int max_px = -1;
		if(max_px < 0)
		{
			const char* e = getenv("BGI_FONT_MAX_SIZE");
			max_px = e ? atoi(e) : 0;
			if(max_px < 4 || max_px > 512)
				max_px = 0;
		}
		if(max_px > 0 && req >= 30 && size > max_px)
			size = max_px;
	}
	return size;
}

/* BGI_FONT_LOGICAL / BGI_FONT_SMALL_BOOST: applied once, by FontScale_Env.
 * Scaling here (not in FontRaster_Init) keeps the handle, its metrics and the
 * game's own layout in agreement, because the game reads the size back
 * through the handle. */
int FontCache_Open(FontCache_t* c, int* handle, const char* name, int size, int widthPct, int bold)
{
	return FontCache_OpenSize(c, handle, name, FontScale_Env(size), widthPct, bold);
}

/* the same open without the logical scale, for callers that already know the
 * exact cell they need (a glyph fitted to the bitmap it is drawn into) */
int FontCache_OpenSize(FontCache_t* c, int* handle, const char* name, int size, int widthPct, int bold)
{
	FontEntry_t *e, *last = NULL;
	FontRaster_t* f;
	int r;
	*handle = 0;
	for(e = c->entries; e; last = e, e = e->next)
	{
		if(SameFace(name, e->name) && e->size == size && e->widthPct == widthPct && e->bold == bold)
		{
			*handle = e->handle;
			return 0;
		}
	}
	f = FontRaster_New();
	r = FontRaster_Init(f, FontNames_Resolve(name), size, widthPct, bold, 0, FontCache_AmountFor(c, name, size, widthPct, bold));
	if(r != 0)
	{
		if(getenv("BGI_FONT_DEBUG"))
			fprintf(stderr, "fontfail: name=%s size=%d pct=%d bold=%d amount=%d r=%d\n",
			        name, size, widthPct, bold, FontCache_AmountFor(c, name, size, widthPct, bold), r);
		FontRaster_Delete(f); // the original leaks it
		return r;
	}
	e = (FontEntry_t*)BGI_Alloc(sizeof *e);
	memset(e, 0, sizeof *e);
	e->handle = (last ? last->handle : c->lastHandle) + 1;
	strncpy(e->name, name, sizeof e->name - 1);
	e->size = size;
	e->widthPct = widthPct;
	e->bold = bold;
	e->font = f;
	e->next = NULL;
	if(last)
		last->next = e;
	else
		c->entries = e;
	*handle = e->handle;
	return 0;
}

// copy the entry of `handle` into *out (italic 0); 1 found, 0 unknown handle
int FontCache_GetInfo(FontCache_t* c, FontInfo_t* out, int handle)
{
	FontEntry_t* e;
	for(e = c->entries; e; e = e->next)
	{
		if(e->handle == handle)
		{
			memcpy(out->name, e->name, sizeof out->name);
			out->size = e->size;
			out->widthPct = e->widthPct;
			out->bold = e->bold;
			out->italic = 0;
			out->font = e->font;
			return 1;
		}
	}
	return 0;
}

// "91 0F" (1.529 on): FontCache_Open, then the two extra widths stored on the rasteriser
int FontCache_OpenExtra(FontCache_t* c, int* handle, const char* name, int size, int widthPct, int bold, int extraUpright,
	int extraItalic)
{
	FontInfo_t fi;
	int r = FontCache_Open(c, handle, name, size, widthPct, bold);
	if(r == 0 && FontCache_GetInfo(c, &fi, *handle))
	{
		fi.font->extraW[0] = extraUpright;
		fi.font->extraW[1] = extraItalic;
	}
	return r;
}

// ---- glyph painting ----------------------------------------------------------------------------

// narrow a cell view to the inked columns of the glyph
void Bmp_CropGlyph(Bmp_t* b, const Glyph_t* g)
{
	b->w = g->right - g->left + 1;
	b->pixels += b->bpp * g->left;
}

/* fetch the glyph of `code` into *g and paint it into the top-left of
 * `cell` (clipped to the cell and to the font's cell size) in `colour`:
 * ARGB32 gets the colour with the coverage as alpha, RGB32 a 0/1 mask,
 * RGB16 the 5-5-5 colour scaled by the coverage; other modes are left
 * alone. */
void Font_PaintGlyph(Bmp_t* cell, Glyph_t* g, int code, FontRaster_t* font, uint32_t colour)
{
	int rows, cols, y, x;
	const uint8_t* src;
	FontRaster_Glyph(font, g, code);
	rows = cell->h < font->size ? cell->h : font->size;
	cols = cell->w < font->cellW ? cell->w : font->cellW;
	src = g->pixels;
	switch(cell->mode)
	{
		case PM_ARGB32:
		{ // colour with the coverage as alpha
			uint32_t rgb = colour & 0xffffffu;
			for(y = 0; y < rows; y++, src += font->cellW)
			{
				uint32_t* d = (uint32_t*)(cell->pixels + (size_t)y * cell->pitch);
				for(x = 0; x < cols; x++)
					d[x] = ((uint32_t)src[x] << 24) | rgb;
			}
			break;
		}
		case PM_RGB32:
		{ // 0/1 mask: any channel * coverage >= 256
			int r = (int)((colour >> 16) & 0xff), gch = (int)((colour >> 8) & 0xff), b = (int)(colour & 0xff);
			for(y = 0; y < rows; y++, src += font->cellW)
			{
				uint32_t* d = (uint32_t*)(cell->pixels + (size_t)y * cell->pitch);
				for(x = 0; x < cols; x++)
				{
					int c = src[x];
					d[x] = ((r * c) & 0xffff00) || ((gch * c) & ~0xff) || ((b * c) & ~0xff) ? 1u : 0u;
				}
			}
			break;
		}
		case PM_RGB16:
		{ // 5-5-5 colour scaled by the coverage
			int r = (int)((colour >> 16) & 0xff), gch = (int)((colour >> 8) & 0xff), b = (int)(colour & 0xff);
			for(y = 0; y < rows; y++, src += font->cellW)
			{
				uint16_t* d = (uint16_t*)(cell->pixels + (size_t)y * cell->pitch);
				for(x = 0; x < cols; x++)
				{
					int c = src[x];
					unsigned v = (((unsigned)(c * r) >> 1) & 0xfc1f) | ((unsigned)(c * gch) >> 6);
					v = (v & 0xffe0) | ((unsigned)(c * b) >> 11);
					d[x] = (uint16_t)v;
				}
			}
			break;
		}
		default:
			break;
	}
}

/* horizontal gap added on both sides of a proportionally drawn glyph,
 * from the ratio of its ink width to the font size: 4 pixels for the
 * narrowest glyphs down to 1 for those at least half the size wide */
int Font_GapFor(const Glyph_t* g, int size)
{
	static const int table[8] = {4, 4, 4, 3, 3, 3, 3, 2};
	int idx = ((g->right - g->left + 1) << 4) / size;
	return idx < 8 ? table[idx] : 1;
}

/* the variant used by the rich layout and Text_Measure: size / 16 + 1,
 * plus a share that grows for narrow glyphs (at most size / 2) */
int Font_GapFor2(const Glyph_t* g, int size)
{
	int q = (size * 4) / ((g->right - g->left) * 2 + 2) - 2;
	if(q <= 0)
		q = 0;
	else if(q > (size >> 1))
		q = size >> 1;
	return (size >> 4) + q + 1;
}

int Font_Percent(int a, int pct) // a * pct / 100
{
	return (a * pct) / 100;
}

/* OpenPlanet Engine - start menu: drawing helpers on SDL_Renderer
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE. */

#include "FeGfx.h"

#include <Platform.h>
#include <PlatformGfx.h>
#include <math.h>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "../../third_party/stb_truetype.h"
#include "../../third_party/fonts/ComicNeue-Bold.ttf.h"

/* ------------------------------------------------------------- helpers --- */

FeColor FeMix(FeColor a, FeColor b, float t)
	{
	return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t };
	}

FeRect FeRect::Intersect(const FeRect &o) const
	{
	float x1 = SDL_max(x, o.x), y1 = SDL_max(y, o.y);
	float x2 = SDL_min(x + w, o.x + o.w), y2 = SDL_min(y + h, o.y + o.h);
	return FeRect(x1, y1, SDL_max(0.0f, x2 - x1), SDL_max(0.0f, y2 - y1));
	}

int FeUtf8Next(const char *&p)
	{
	const unsigned char *s = (const unsigned char *) p;
	if (!*s) return 0;
	int cp, n;
	if (*s < 0x80) { cp = *s; n = 1; }
	else if ((*s & 0xE0) == 0xC0) { cp = *s & 0x1F; n = 2; }
	else if ((*s & 0xF0) == 0xE0) { cp = *s & 0x0F; n = 3; }
	else if ((*s & 0xF8) == 0xF0) { cp = *s & 0x07; n = 4; }
	else { p++; return 0xFFFD; }
	for (int i = 1; i < n; i++)
		{
		if ((s[i] & 0xC0) != 0x80) { p += i; return 0xFFFD; }
		cp = (cp << 6) | (s[i] & 0x3F);
		}
	p += n;
	return cp;
	}

void FeUtf8Append(std::string &s, int cp)
	{
	if (cp < 0x80) s += (char) cp;
	else if (cp < 0x800) { s += (char) (0xC0 | (cp >> 6)); s += (char) (0x80 | (cp & 0x3F)); }
	else if (cp < 0x10000) { s += (char) (0xE0 | (cp >> 12)); s += (char) (0x80 | ((cp >> 6) & 0x3F)); s += (char) (0x80 | (cp & 0x3F)); }
	else { s += (char) (0xF0 | (cp >> 18)); s += (char) (0x80 | ((cp >> 12) & 0x3F)); s += (char) (0x80 | ((cp >> 6) & 0x3F)); s += (char) (0x80 | (cp & 0x3F)); }
	}

std::string FeCp1252ToUtf8(const char *sz, size_t n)
	{
	std::string s;
	if (!sz) return s;
	for (size_t i = 0; i < n && sz[i]; i++)
		{
		int cp = PortCp1252ToUnicode((BYTE) sz[i]);
		if (cp == 0xFFFF) cp = '?';
		FeUtf8Append(s, cp);
		}
	return s;
	}

std::string FeUtf8ToCp1252(const std::string &s)
	{
	std::string r;
	const char *p = s.c_str();
	while (int cp = FeUtf8Next(p))
		{
		if (cp < 0x80 || (cp >= 0xA0 && cp <= 0xFF)) { r += (char) cp; continue; }
		int c = -1;
		for (int b = 0x80; b < 0xA0; b++) if (PortCp1252ToUnicode((BYTE) b) == cp) { c = b; break; }
		r += c > 0 ? (char) c : '?';
		}
	return r;
	}

void FeUtf8PopBack(std::string &s)
	{
	while (!s.empty())
		{
		unsigned char c = (unsigned char) s.back();
		s.pop_back();
		if ((c & 0xC0) != 0x80) break;
		}
	}

/* ---------------------------------------------------------------- font --- */

static stbtt_fontinfo FontInfo;
static bool FontInfoInit = false;

static bool EnsureFontInfo()
	{
	if (FontInfoInit) return true;
	int iOffset = stbtt_GetFontOffsetForIndex(PortFontComicNeueBold, 0);
	if (iOffset < 0 || !stbtt_InitFont(&FontInfo, PortFontComicNeueBold, iOffset)) return false;
	FontInfoInit = true;
	return true;
	}

FeFont::~FeFont()
	{
	if (Texture) SDL_DestroyTexture(Texture);
	}

bool FeFont::Init(SDL_Renderer *pRenderer, int iPixelSize)
	{
	if (!EnsureFontInfo()) return false;
	PixelSize = iPixelSize;
	Scale = stbtt_ScaleForPixelHeight(&FontInfo, (float) iPixelSize);
	int iAsc, iDesc, iGap;
	stbtt_GetFontVMetrics(&FontInfo, &iAsc, &iDesc, &iGap);
	Ascent = iAsc * Scale; Descent = -iDesc * Scale; LineGap = iGap * Scale;
	/* Latin-1 plus the cp1252 extras */
	std::vector<int> Codepoints;
	for (int c = 32; c < 127; c++) Codepoints.push_back(c);
	for (int c = 160; c < 256; c++) Codepoints.push_back(c);
	for (int b = 0x80; b < 0xA0; b++) { int u = PortCp1252ToUnicode((BYTE) b); if (u != 0xFFFF) Codepoints.push_back(u); }
	std::vector<stbtt_packedchar> Packed(Codepoints.size());
	int iSide = 256;
	std::vector<unsigned char> Bitmap;
	for (;;)
		{
		Bitmap.assign((size_t) iSide * iSide, 0);
		stbtt_pack_context pc;
		if (!stbtt_PackBegin(&pc, Bitmap.data(), iSide, iSide, 0, 1, nullptr)) return false;
		stbtt_PackSetOversampling(&pc, 1, 1);
		stbtt_pack_range Range;
		SDL_zero(Range);
		Range.font_size = (float) iPixelSize;
		Range.array_of_unicode_codepoints = Codepoints.data();
		Range.num_chars = (int) Codepoints.size();
		Range.chardata_for_range = Packed.data();
		int iOk = stbtt_PackFontRanges(&pc, PortFontComicNeueBold, 0, &Range, 1);
		stbtt_PackEnd(&pc);
		if (iOk) break;
		if (iSide >= 4096) return false;
		iSide *= 2;
		}
	/* white glyphs with coverage as alpha */
	std::vector<uint32_t> Rgba((size_t) iSide * iSide);
	for (size_t i = 0; i < Rgba.size(); i++) Rgba[i] = 0x00FFFFFFu | ((uint32_t) Bitmap[i] << 24);
	Texture = SDL_CreateTexture(pRenderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, iSide, iSide);
	if (!Texture) return false;
	SDL_UpdateTexture(Texture, nullptr, Rgba.data(), iSide * 4);
	SDL_SetTextureBlendMode(Texture, SDL_BLENDMODE_BLEND);
	SDL_SetTextureScaleMode(Texture, SDL_SCALEMODE_LINEAR);
	for (size_t i = 0; i < Codepoints.size(); i++)
		{
		const stbtt_packedchar &pc = Packed[i];
		Glyph g;
		g.x0 = pc.xoff; g.y0 = pc.yoff; g.x1 = pc.xoff2; g.y1 = pc.yoff2;
		g.s0 = pc.x0 / (float) iSide; g.t0 = pc.y0 / (float) iSide;
		g.s1 = pc.x1 / (float) iSide; g.t1 = pc.y1 / (float) iSide;
		g.xadv = pc.xadvance;
		Glyphs[Codepoints[i]] = g;
		}
	return true;
	}

const FeFont::Glyph *FeFont::Find(int iCodepoint) const
	{
	auto it = Glyphs.find(iCodepoint);
	if (it == Glyphs.end()) it = Glyphs.find('?');
	return it == Glyphs.end() ? nullptr : &it->second;
	}

float FeFont::Kern(int a, int b) const
	{
	if (!a || !b) return 0;
	return stbtt_GetCodepointKernAdvance(&FontInfo, a, b) * Scale;
	}

float FeFont::Advance(const char *&rp, int &rPrev) const
	{
	int cp = FeUtf8Next(rp);
	if (!cp) return 0;
	const Glyph *g = Find(cp);
	float f = (g ? g->xadv : 0) + Kern(rPrev, cp);
	rPrev = cp;
	return f;
	}

/* ----------------------------------------------------------------- gfx --- */

bool FeGfx::Init(SDL_Window *pWindow, SDL_Renderer *pRenderer)
	{
	Win = pWindow; R = pRenderer;
	return Win && R && EnsureFontInfo();
	}

void FeGfx::Clear()
	{
	Fonts.clear();
	Clips.clear();
	}

void FeGfx::BeginFrame()
	{
	SDL_SetRenderLogicalPresentation(R, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
	SDL_SetRenderViewport(R, nullptr);
	SDL_SetRenderScale(R, 1, 1);
	SDL_SetRenderClipRect(R, nullptr);
	SDL_SetRenderDrawBlendMode(R, SDL_BLENDMODE_BLEND);
	int iW = 0, iH = 0, iPW = 0, iPH = 0;
	SDL_GetWindowSize(Win, &iW, &iH);
	SDL_GetRenderOutputSize(R, &iPW, &iPH);
	if (iW <= 0 || iH <= 0) { iW = iPW; iH = iPH; }
	float fD = iW > 0 ? (float) iPW / iW : 1.0f;
	if (fD <= 0) fD = 1;
	if (SDL_fabsf(fD - D) > 0.01f) Fonts.clear(); /* moved to another display */
	D = fD;
	W = iPW / D; H = iPH / D;
	Clips.clear();
	SDL_SetRenderDrawColor(R, 0, 0, 0, 255);
	SDL_RenderClear(R);
	}

void FeGfx::EndFrame()
	{
	SDL_RenderPresent(R);
	}

static SDL_FColor ToF(FeColor c) { return { c.r, c.g, c.b, c.a }; }

void FeGfx::FillRect(const FeRect &r, FeColor cTop, FeColor cBottom)
	{
	SDL_Vertex v[4];
	float x1 = r.x * D, y1 = r.y * D, x2 = r.Right() * D, y2 = r.Bottom() * D;
	v[0] = { { x1, y1 }, ToF(cTop), { 0, 0 } };
	v[1] = { { x2, y1 }, ToF(cTop), { 0, 0 } };
	v[2] = { { x2, y2 }, ToF(cBottom), { 0, 0 } };
	v[3] = { { x1, y2 }, ToF(cBottom), { 0, 0 } };
	static const int idx[6] = { 0, 1, 2, 0, 2, 3 };
	SDL_RenderGeometry(R, nullptr, v, 4, idx, 6);
	}

/* outline of a rounded rect in pixels, clockwise from the top left arc, with outward normals */
void FeGfx::RoundOutline(const FeRect &r, float fRadius, std::vector<SDL_FPoint> &pts, std::vector<SDL_FPoint> &nrm)
	{
	pts.clear(); nrm.clear();
	float rad = SDL_max(0.0f, SDL_min(fRadius, SDL_min(r.w, r.h) / 2));
	int n = (int) SDL_clamp(rad / 1.5f, 3.0f, 24.0f);
	const float cx[4] = { r.x + rad, r.Right() - rad, r.Right() - rad, r.x + rad };
	const float cy[4] = { r.y + rad, r.y + rad, r.Bottom() - rad, r.Bottom() - rad };
	for (int c = 0; c < 4; c++)
		{
		float a0 = SDL_PI_F * (1.0f + 0.5f * c);
		for (int i = 0; i <= n; i++)
			{
			float a = a0 + SDL_PI_F * 0.5f * i / n;
			float ca = SDL_cosf(a), sa = SDL_sinf(a);
			pts.push_back({ cx[c] + ca * rad, cy[c] + sa * rad });
			nrm.push_back({ ca, sa });
			}
		}
	}

void FeGfx::FillRound(const FeRect &rr, float fRadius, FeColor cTop, FeColor cBottom, float fFeather)
	{
	FeRect r(rr.x * D, rr.y * D, rr.w * D, rr.h * D);
	if (r.w <= 0 || r.h <= 0) return;
	float f = SDL_max(fFeather * D, 1.0f);
	FeRect in = r.Inset(SDL_min(f / 2, SDL_min(r.w, r.h) / 2 - 0.01f));
	std::vector<SDL_FPoint> pts, nrm;
	RoundOutline(in, fRadius * D - f / 2, pts, nrm);
	size_t n = pts.size();
	std::vector<SDL_Vertex> v;
	std::vector<int> idx;
	v.reserve(1 + 2 * n); idx.reserve(9 * n);
	auto ColAt = [&](float y, float a) {
		float t = r.h > 0 ? SDL_clamp((y - r.y) / r.h, 0.0f, 1.0f) : 0;
		FeColor c = FeMix(cTop, cBottom, t); c.a *= a; return ToF(c); };
	v.push_back({ { in.CX(), in.CY() }, ColAt(in.CY(), 1), { 0, 0 } });
	for (size_t i = 0; i < n; i++) v.push_back({ pts[i], ColAt(pts[i].y, 1), { 0, 0 } });
	for (size_t i = 0; i < n; i++)
		{
		SDL_FPoint o = { pts[i].x + nrm[i].x * f, pts[i].y + nrm[i].y * f };
		v.push_back({ o, ColAt(o.y, 0), { 0, 0 } });
		}
	for (size_t i = 0; i < n; i++)
		{
		int a = 1 + (int) i, b = 1 + (int) ((i + 1) % n);
		idx.push_back(0); idx.push_back(a); idx.push_back(b);
		int oa = a + (int) n, ob = b + (int) n;
		idx.push_back(a); idx.push_back(oa); idx.push_back(ob);
		idx.push_back(a); idx.push_back(ob); idx.push_back(b);
		}
	SDL_RenderGeometry(R, nullptr, v.data(), (int) v.size(), idx.data(), (int) idx.size());
	}

void FeGfx::StrokeRound(const FeRect &rr, float fRadius, float fWidth, FeColor c)
	{
	FeRect r(rr.x * D, rr.y * D, rr.w * D, rr.h * D);
	float w = fWidth * D, f = 1.0f;
	/* centre line of the stroke lies w/2 inside the rect */
	FeRect mid = r.Inset(w / 2);
	if (mid.w <= 0 || mid.h <= 0) return;
	std::vector<SDL_FPoint> pts, nrm;
	RoundOutline(mid, fRadius * D - w / 2, pts, nrm);
	size_t n = pts.size();
	const float off[4] = { -w / 2 - f / 2, -w / 2 + f / 2, w / 2 - f / 2, w / 2 + f / 2 };
	const float alp[4] = { 0, 1, 1, 0 };
	std::vector<SDL_Vertex> v; std::vector<int> idx;
	for (int k = 0; k < 4; k++)
		for (size_t i = 0; i < n; i++)
			{
			FeColor cc = c; cc.a *= alp[k];
			v.push_back({ { pts[i].x + nrm[i].x * off[k], pts[i].y + nrm[i].y * off[k] }, ToF(cc), { 0, 0 } });
			}
	for (int k = 0; k < 3; k++)
		for (size_t i = 0; i < n; i++)
			{
			int a = k * (int) n + (int) i, b = k * (int) n + (int) ((i + 1) % n);
			int oa = a + (int) n, ob = b + (int) n;
			idx.push_back(a); idx.push_back(oa); idx.push_back(ob);
			idx.push_back(a); idx.push_back(ob); idx.push_back(b);
			}
	SDL_RenderGeometry(R, nullptr, v.data(), (int) v.size(), idx.data(), (int) idx.size());
	}

void FeGfx::Shadow(const FeRect &r, float fRadius, float fSpread, FeColor c)
	{
	FillRound(r, fRadius + fSpread / 2, c, c, fSpread);
	}

void FeGfx::FillPolygon(const std::vector<SDL_FPoint> &pts, const std::vector<FeColor> &cols)
	{
	if (pts.size() < 3) return;
	std::vector<SDL_Vertex> v; std::vector<int> idx;
	for (size_t i = 0; i < pts.size(); i++)
		v.push_back({ { pts[i].x * D, pts[i].y * D }, ToF(cols[SDL_min(i, cols.size() - 1)]), { 0, 0 } });
	for (size_t i = 1; i + 1 < pts.size(); i++) { idx.push_back(0); idx.push_back((int) i); idx.push_back((int) i + 1); }
	SDL_RenderGeometry(R, nullptr, v.data(), (int) v.size(), idx.data(), (int) idx.size());
	}

void FeGfx::FillBand(const std::vector<SDL_FPoint> &top, float fBottom, FeColor cTop, FeColor cBottom)
	{
	if (top.size() < 2) return;
	std::vector<SDL_Vertex> v; std::vector<int> idx;
	FeColor cEdge = cTop; cEdge.a = 0;
	float fb = fBottom * D;
	for (size_t i = 0; i < top.size(); i++)
		{
		float x = top[i].x * D, y = top[i].y * D;
		v.push_back({ { x, y - 1.2f }, ToF(cEdge), { 0, 0 } });  /* antialiased edge */
		v.push_back({ { x, y }, ToF(cTop), { 0, 0 } });
		v.push_back({ { x, fb }, ToF(cBottom), { 0, 0 } });
		}
	for (size_t i = 0; i + 1 < top.size(); i++)
		{
		int a = 3 * (int) i, b = a + 3;
		for (int k = 0; k < 2; k++)
			{
			idx.push_back(a + k); idx.push_back(b + k); idx.push_back(b + k + 1);
			idx.push_back(a + k); idx.push_back(b + k + 1); idx.push_back(a + k + 1);
			}
		}
	SDL_RenderGeometry(R, nullptr, v.data(), (int) v.size(), idx.data(), (int) idx.size());
	}

void FeGfx::Line(float x1, float y1, float x2, float y2, float fWidth, FeColor c)
	{
	float dx = x2 - x1, dy = y2 - y1, l = SDL_sqrtf(dx * dx + dy * dy);
	if (l <= 0) return;
	float nx = -dy / l, ny = dx / l;
	float w = fWidth * D / 2, f = 1.0f;
	float ex = dx / l * w * 0.5f, ey = dy / l * w * 0.5f; /* slight extension (round-ish caps) */
	float X1 = x1 * D - ex, Y1 = y1 * D - ey, X2 = x2 * D + ex, Y2 = y2 * D + ey;
	FeColor c0 = c; c0.a = 0;
	const float off[4] = { -w - f / 2, -w + f / 2, w - f / 2, w + f / 2 };
	const FeColor col[4] = { c0, c, c, c0 };
	SDL_Vertex v[8];
	for (int k = 0; k < 4; k++)
		{
		v[2 * k] = { { X1 + nx * off[k], Y1 + ny * off[k] }, ToF(col[k]), { 0, 0 } };
		v[2 * k + 1] = { { X2 + nx * off[k], Y2 + ny * off[k] }, ToF(col[k]), { 0, 0 } };
		}
	int idx[18], n = 0;
	for (int k = 0; k < 3; k++)
		{
		int a = 2 * k;
		idx[n++] = a; idx[n++] = a + 1; idx[n++] = a + 3;
		idx[n++] = a; idx[n++] = a + 3; idx[n++] = a + 2;
		}
	SDL_RenderGeometry(R, nullptr, v, 8, idx, n);
	}

/* ------------------------------------------------------------ textures --- */

void FeGfx::Image(SDL_Texture *pTex, const FeRect &dst, float fAlpha, const SDL_FRect *pSrc, FeColor *pMod)
	{
	if (!pTex) return;
	SDL_FRect d = { dst.x * D, dst.y * D, dst.w * D, dst.h * D };
	SDL_SetTextureAlphaModFloat(pTex, fAlpha);
	if (pMod) SDL_SetTextureColorModFloat(pTex, pMod->r, pMod->g, pMod->b);
	else SDL_SetTextureColorModFloat(pTex, 1, 1, 1);
	SDL_RenderTexture(R, pTex, pSrc, &d);
	}

void FeGfx::ImageCover(SDL_Texture *pTex, const FeRect &dst, float fAlpha)
	{
	if (!pTex || dst.w <= 0 || dst.h <= 0) return;
	float tw, th;
	SDL_GetTextureSize(pTex, &tw, &th);
	SDL_FRect src = { 0, 0, tw, th };
	float fDst = dst.w / dst.h, fSrc = tw / th;
	if (fSrc > fDst) { src.w = th * fDst; src.x = (tw - src.w) / 2; }
	else { src.h = tw / fDst; src.y = (th - src.h) / 2; }
	Image(pTex, dst, fAlpha, &src);
	}

void FeGfx::ImageTiled(SDL_Texture *pTex, const FeRect &dst, float fTileScale, FeColor mod)
	{
	if (!pTex) return;
	SDL_FRect d = { dst.x * D, dst.y * D, dst.w * D, dst.h * D };
	SDL_SetTextureAlphaModFloat(pTex, mod.a);
	SDL_SetTextureColorModFloat(pTex, mod.r, mod.g, mod.b);
	SDL_RenderTextureTiled(R, pTex, nullptr, fTileScale * D, &d);
	}

SDL_Texture *FeGfx::SurfaceToTexture(SDL_Surface *pSrc, float fRoundRadius, bool fColorKeyTopLeft)
	{
	if (!pSrc) return nullptr;
	SDL_Surface *pSfc = SDL_ConvertSurface(pSrc, SDL_PIXELFORMAT_ARGB8888);
	if (!pSfc) return nullptr;
	int w = pSfc->w, h = pSfc->h;
	uint32_t *px = (uint32_t *) pSfc->pixels;
	int iPitch = pSfc->pitch / 4;
	if (fColorKeyTopLeft)
		{
		uint32_t key = px[0] & 0xFFFFFF;
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
				if ((px[y * iPitch + x] & 0xFFFFFF) == key) px[y * iPitch + x] = 0;
		}
	if (fRoundRadius > 0)
		{
		float r = SDL_min(fRoundRadius, SDL_min(w, h) / 2.0f);
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
				{
				float fx = x + 0.5f, fy = y + 0.5f;
				float cx = fx < r ? r : (fx > w - r ? w - r : fx);
				float cy = fy < r ? r : (fy > h - r ? h - r : fy);
				float dx = fx - cx, dy = fy - cy;
				if (dx == 0 && dy == 0) continue;
				float d = SDL_sqrtf(dx * dx + dy * dy);
				float a = SDL_clamp(r - d + 0.5f, 0.0f, 1.0f);
				if (a >= 1) continue;
				uint32_t &p = px[y * iPitch + x];
				uint32_t al = (uint32_t) ((p >> 24) * a);
				p = (p & 0xFFFFFF) | (al << 24);
				}
		}
	SDL_Texture *pTex = SDL_CreateTextureFromSurface(R, pSfc);
	SDL_DestroySurface(pSfc);
	if (pTex)
		{
		SDL_SetTextureBlendMode(pTex, SDL_BLENDMODE_BLEND);
		SDL_SetTextureScaleMode(pTex, SDL_SCALEMODE_LINEAR);
		}
	return pTex;
	}

SDL_Texture *FeGfx::LoadBMP(const std::vector<uint8_t> &rData, float fRoundRadius, bool fColorKeyTopLeft)
	{
	if (rData.empty()) return nullptr;
	SDL_IOStream *pIO = SDL_IOFromConstMem(rData.data(), rData.size());
	if (!pIO) return nullptr;
	SDL_Surface *pSfc = SDL_LoadBMP_IO(pIO, true);
	if (!pSfc) return nullptr;
	SDL_Texture *pTex = SurfaceToTexture(pSfc, fRoundRadius, fColorKeyTopLeft);
	SDL_DestroySurface(pSfc);
	return pTex;
	}

/* ---------------------------------------------------------------- text --- */

FeFont *FeGfx::Font(float fSize)
	{
	int iPx = (int) SDL_lroundf(fSize * D);
	if (iPx < 6) iPx = 6;
	auto it = Fonts.find(iPx);
	if (it != Fonts.end()) return it->second.get();
	std::unique_ptr<FeFont> pFont(new FeFont);
	if (!pFont->Init(R, iPx)) return nullptr;
	FeFont *p = pFont.get();
	Fonts[iPx] = std::move(pFont);
	return p;
	}

float FeGfx::LineHeight(float fSize)
	{
	FeFont *f = Font(fSize);
	return f ? (f->Ascent + f->Descent + f->LineGap) / D : fSize;
	}

float FeGfx::TextWidth(float fSize, const std::string &s)
	{
	FeFont *f = Font(fSize);
	if (!f) return 0;
	const char *p = s.c_str(); int prev = 0; float w = 0;
	while (*p) w += f->Advance(p, prev);
	return w / D;
	}

float FeGfx::Text(float fSize, float x, float y, const std::string &sText, FeColor c, int iAlign, float fMaxW)
	{
	FeFont *f = Font(fSize);
	if (!f) return 0;
	std::string s = fMaxW > 0 ? Ellipsize(fSize, sText, fMaxW) : sText;
	float w = TextWidth(fSize, s);
	if (iAlign == FE_CENTER) x -= w / 2;
	else if (iAlign == FE_RIGHT) x -= w;
	float pen = SDL_floorf(x * D + 0.5f), base = SDL_floorf(y * D + f->Ascent + 0.5f);
	std::vector<SDL_Vertex> v; std::vector<int> idx;
	SDL_FColor fc = ToF(c);
	const char *p = s.c_str(); int prev = 0;
	while (*p)
		{
		int cp = FeUtf8Next(p);
		if (!cp) break;
		const FeFont::Glyph *g = f->Find(cp);
		if (!g) continue;
		pen += f->Kern(prev, cp); prev = cp;
		float gx = SDL_floorf(pen + 0.5f);
		if (g->x1 > g->x0)
			{
			int b = (int) v.size();
			v.push_back({ { gx + g->x0, base + g->y0 }, fc, { g->s0, g->t0 } });
			v.push_back({ { gx + g->x1, base + g->y0 }, fc, { g->s1, g->t0 } });
			v.push_back({ { gx + g->x1, base + g->y1 }, fc, { g->s1, g->t1 } });
			v.push_back({ { gx + g->x0, base + g->y1 }, fc, { g->s0, g->t1 } });
			idx.push_back(b); idx.push_back(b + 1); idx.push_back(b + 2);
			idx.push_back(b); idx.push_back(b + 2); idx.push_back(b + 3);
			}
		pen += g->xadv;
		}
	if (!v.empty()) SDL_RenderGeometry(R, f->Texture, v.data(), (int) v.size(), idx.data(), (int) idx.size());
	return w;
	}

std::string FeGfx::Ellipsize(float fSize, const std::string &s, float fMaxW)
	{
	if (TextWidth(fSize, s) <= fMaxW) return s;
	std::string r = s;
	float fDots = TextWidth(fSize, "...");
	while (!r.empty() && TextWidth(fSize, r) + fDots > fMaxW) FeUtf8PopBack(r);
	while (!r.empty() && r.back() == ' ') r.pop_back();
	return r + "...";
	}

std::vector<std::string> FeGfx::Wrap(float fSize, const std::string &s, float fMaxW)
	{
	std::vector<std::string> lines;
	size_t iStart = 0;
	for (;;)
		{
		size_t iEnd = s.find('\n', iStart);
		std::string para = s.substr(iStart, iEnd == std::string::npos ? std::string::npos : iEnd - iStart);
		/* words */
		std::string line;
		size_t p = 0;
		if (para.empty()) lines.push_back("");
		while (p < para.size())
			{
			size_t q = para.find(' ', p);
			std::string word = para.substr(p, q == std::string::npos ? std::string::npos : q - p);
			std::string cand = line.empty() ? word : line + " " + word;
			if (TextWidth(fSize, cand) <= fMaxW || line.empty())
				{
				/* a single word longer than the line: break it by characters */
				if (line.empty() && TextWidth(fSize, word) > fMaxW)
					{
					std::string part;
					const char *c = word.c_str();
					while (*c)
						{
						const char *c0 = c; FeUtf8Next(c);
						std::string next = part + std::string(c0, c - c0);
						if (TextWidth(fSize, next) > fMaxW && !part.empty()) { lines.push_back(part); part = std::string(c0, c - c0); }
						else part = next;
						}
					line = part;
					}
				else line = cand;
				}
			else { lines.push_back(line); line = word; }
			if (q == std::string::npos) break;
			p = q + 1;
			}
		if (!line.empty()) lines.push_back(line);
		if (iEnd == std::string::npos) break;
		iStart = iEnd + 1;
		}
	return lines;
	}

/* ---------------------------------------------------------------- clip --- */

void FeGfx::ApplyClip()
	{
	if (Clips.empty()) { SDL_SetRenderClipRect(R, nullptr); return; }
	const FeRect &c = Clips.back();
	SDL_Rect r = { (int) SDL_floorf(c.x * D), (int) SDL_floorf(c.y * D), 0, 0 };
	r.w = (int) SDL_ceilf(c.Right() * D) - r.x; r.h = (int) SDL_ceilf(c.Bottom() * D) - r.y;
	if (r.w <= 0 || r.h <= 0) { r.w = 1; r.h = 1; r.x = -10; r.y = -10; }
	SDL_SetRenderClipRect(R, &r);
	}

void FeGfx::PushClip(const FeRect &r)
	{
	Clips.push_back(Clips.empty() ? r : Clips.back().Intersect(r));
	ApplyClip();
	}

void FeGfx::PopClip()
	{
	if (!Clips.empty()) Clips.pop_back();
	ApplyClip();
	}

bool FeGfx::SaveShot(const char *szPath)
	{
	SDL_SetRenderClipRect(R, nullptr);
	SDL_Surface *pSfc = SDL_RenderReadPixels(R, nullptr);
	ApplyClip();
	if (!pSfc) return false;
	bool fOk = SDL_SavePNG(pSfc, szPath);
	SDL_DestroySurface(pSfc);
	return fOk;
	}

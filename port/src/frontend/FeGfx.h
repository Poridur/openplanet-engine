/* OpenPlanet Engine - start menu: drawing helpers on SDL_Renderer
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 *
 * All coordinates are in window points; FeGfx multiplies by the pixel density
 * itself (no SDL_SetRenderScale), so text is rasterized at the real pixel size
 * and stays sharp on High-DPI / Retina displays. Text is UTF-8. */
#pragma once

#include <SDL3/SDL.h>
#include <map>
#include <memory>
#include <string>
#include <vector>

struct FeColor
	{
	float r, g, b, a;
	};

inline FeColor FeRGB(uint32_t rgb, float a = 1.0f)
	{
	return { ((rgb >> 16) & 255) / 255.0f, ((rgb >> 8) & 255) / 255.0f, (rgb & 255) / 255.0f, a };
	}
inline FeColor FeAlpha(FeColor c, float a) { c.a *= a; return c; }
FeColor FeMix(FeColor a, FeColor b, float t);

struct FeRect
	{
	float x = 0, y = 0, w = 0, h = 0;
	FeRect() {}
	FeRect(float ix, float iy, float iw, float ih) : x(ix), y(iy), w(iw), h(ih) {}
	bool Contains(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
	FeRect Inset(float d) const { return FeRect(x + d, y + d, w - 2 * d, h - 2 * d); }
	FeRect Inset(float dx, float dy) const { return FeRect(x + dx, y + dy, w - 2 * dx, h - 2 * dy); }
	float Right() const { return x + w; }
	float Bottom() const { return y + h; }
	float CX() const { return x + w / 2; }
	float CY() const { return y + h / 2; }
	bool Intersects(const FeRect &o) const { return x < o.x + o.w && o.x < x + w && y < o.y + o.h && o.y < y + h; }
	FeRect Intersect(const FeRect &o) const;
	};

class FeFont
	{
	public:
		~FeFont();
		bool Init(SDL_Renderer *pRenderer, int iPixelSize);
		/* metrics in pixels */
		float Ascent = 0, Descent = 0, LineGap = 0;
		int PixelSize = 0;
		float Advance(const char *&rp, int &rPrev) const;  /* advances rp by one UTF-8 char */
		struct Glyph { float x0, y0, x1, y1, s0, t0, s1, t1, xadv; };
		const Glyph *Find(int iCodepoint) const;
		SDL_Texture *Texture = nullptr;
		float Kern(int a, int b) const;
	private:
		std::map<int, Glyph> Glyphs;
		float Scale = 0;
	};

enum FeAlign { FE_LEFT = 0, FE_CENTER = 1, FE_RIGHT = 2 };

class FeGfx
	{
	public:
		bool Init(SDL_Window *pWindow, SDL_Renderer *pRenderer);
		void Clear();
		/* per frame: reads window size and pixel density */
		void BeginFrame();
		void EndFrame();

		SDL_Renderer *R = nullptr;
		SDL_Window *Win = nullptr;
		float W = 0, H = 0;    /* window size in points */
		float D = 1;           /* pixels per point */

		/* shapes */
		void FillRect(const FeRect &r, FeColor cTop, FeColor cBottom);
		void FillRect(const FeRect &r, FeColor c) { FillRect(r, c, c); }
		/* rounded rect with vertical gradient; feather = soft edge width in points
		   (0 = one pixel antialiasing; large values give a shadow / glow) */
		void FillRound(const FeRect &r, float fRadius, FeColor cTop, FeColor cBottom, float fFeather = 0);
		void FillRound(const FeRect &r, float fRadius, FeColor c) { FillRound(r, fRadius, c, c); }
		void StrokeRound(const FeRect &r, float fRadius, float fWidth, FeColor c);
		void Shadow(const FeRect &r, float fRadius, float fSpread, FeColor c);
		void FillCircle(float cx, float cy, float rad, FeColor c) { FillRound(FeRect(cx - rad, cy - rad, 2 * rad, 2 * rad), rad, c); }
		/* filled polygon (convex or star shaped around the first point), one color per point */
		void FillPolygon(const std::vector<SDL_FPoint> &pts, const std::vector<FeColor> &cols);
		/* horizontal band whose top edge follows pTop (points, x ascending), filled down to fBottom */
		void FillBand(const std::vector<SDL_FPoint> &top, float fBottom, FeColor cTop, FeColor cBottom);
		void Line(float x1, float y1, float x2, float y2, float fWidth, FeColor c);

		/* textures */
		void Image(SDL_Texture *pTex, const FeRect &dst, float fAlpha = 1, const SDL_FRect *pSrc = nullptr, FeColor *pMod = nullptr);
		/* fit: keep aspect ratio, cover the rect (crop) */
		void ImageCover(SDL_Texture *pTex, const FeRect &dst, float fAlpha = 1);
		void ImageTiled(SDL_Texture *pTex, const FeRect &dst, float fTileScale, FeColor mod);
		/* 8-bit/24-bit BMP from memory. fRoundRadius > 0 rounds the corners (pixels of
		   the image), fColorKeyTopLeft makes the color of pixel (0,0) transparent. */
		SDL_Texture *LoadBMP(const std::vector<uint8_t> &rData, float fRoundRadius = 0, bool fColorKeyTopLeft = false);
		SDL_Texture *SurfaceToTexture(SDL_Surface *pSfc, float fRoundRadius, bool fColorKeyTopLeft);

		/* text: fSize in points; y is the top of the line box */
		FeFont *Font(float fSize);
		float TextWidth(float fSize, const std::string &s);
		float LineHeight(float fSize);
		float Text(float fSize, float x, float y, const std::string &s, FeColor c, int iAlign = FE_LEFT, float fMaxW = 0);
		/* word wrap into lines of at most fMaxW points ('\n' forces a break) */
		std::vector<std::string> Wrap(float fSize, const std::string &s, float fMaxW);
		std::string Ellipsize(float fSize, const std::string &s, float fMaxW);

		/* clipping (points); nested clips intersect */
		void PushClip(const FeRect &r);
		void PopClip();

		/* screenshot of the current back buffer (call before EndFrame) */
		bool SaveShot(const char *szPath);

	private:
		std::map<int, std::unique_ptr<FeFont>> Fonts;
		std::vector<FeRect> Clips;
		void ApplyClip();
		void RoundOutline(const FeRect &r, float fRadius, std::vector<SDL_FPoint> &pts, std::vector<SDL_FPoint> &nrm);
	};

/* UTF-8 helpers */
int FeUtf8Next(const char *&p);              /* returns code point, 0 at end */
void FeUtf8Append(std::string &s, int cp);
std::string FeCp1252ToUtf8(const char *sz, size_t n = (size_t) -1);
std::string FeUtf8ToCp1252(const std::string &s);
void FeUtf8PopBack(std::string &s);

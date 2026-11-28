// TsuchiOS boot mark: shared by the static boot logo (fbsplash.c, which
// make-bootlogo.sh turns into the bootloader's bootlogo.bmp) and the
// launcher's opening animation (src/intro.c). Both draw the same pixels for
// the same parameters, so the animation starts exactly where the bootloader
// picture leaves off.
//
// The mark is the letter T (TsuchiOS) cut from two rounded bars,
// cream on a terracotta tile, over a warm charcoal ground. Everything is a
// signed-distance shape, so edges are anti-aliased at any size and the
// animation can scale it without resampling a bitmap.
//
// Pure C, no allocation, 0x00RRGGBB pixels. Text (the "TsuchiOS" wordmark)
// is drawn by each caller with its own font engine at bootmark_layout()'s
// baseline.
#ifndef TSUCHI_BOOTMARK_H
#define TSUCHI_BOOTMARK_H

#include <math.h>
#include <stdint.h>

typedef struct {
	double glow;   // 0..1 soft accent halo around the tile
	double sheen;  // -1 = none, else 0..1 position of the diagonal light band
	double ring;   // -1 = none, else 0..1 progress of the expanding ripple
	double scale;  // 1 = boot-logo size
	double lift;   // pixels the tile is moved up (exit motion)
	double fade;   // 1 = fully drawn, 0 = only the ground
} BootMarkAnim;

typedef struct {
	double cx, cy, size;   // tile centre and edge length (pixels)
	int word_size;         // wordmark pixel size
	int word_baseline;     // wordmark baseline y
	int ring_reach;        // how far the ripple/halo extends past the tile
} BootMarkLayout;

#define BOOTMARK_INK      0xFFF3E6u   // the bars and the wordmark
#define BOOTMARK_ACCENT   0xE58A5Cu   // "OS" in the wordmark, halo, ripple
#define BOOTMARK_DIM      0x8C7E73u   // secondary text

static inline BootMarkAnim bootmark_static(void) {
	BootMarkAnim a = {0.0, -1.0, -1.0, 1.0, 0.0, 1.0};
	return a;
}

static inline BootMarkLayout bootmark_layout(int W, int H) {
	BootMarkLayout l;
	int m = W < H ? W : H;
	l.size = m * 0.21;
	l.cx = W * 0.5;
	l.cy = H * 0.415;
	l.word_size = (int)(m * 0.072 + 0.5);
	l.word_baseline = (int)(l.cy + l.size * 0.5 + m * 0.125);
	l.ring_reach = (int)(l.size * 0.95);
	return l;
}

static inline double bm_clamp01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static inline uint32_t bm_mix(uint32_t a, uint32_t b, double t) {
	if (t <= 0) return a;
	if (t >= 1) return b;
	int ar = (a >> 16) & 255, ag = (a >> 8) & 255, ab = a & 255;
	int br = (b >> 16) & 255, bg = (b >> 8) & 255, bb = b & 255;
	int r = ar + (int)((br - ar) * t + (br > ar ? 0.5 : -0.5));
	int g = ag + (int)((bg - ag) * t + (bg > ag ? 0.5 : -0.5));
	int bl = ab + (int)((bb - ab) * t + (bb > ab ? 0.5 : -0.5));
	return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)bl;
}

// Warm charcoal ground: a radial falloff centred on the mark.
static inline uint32_t bootmark_ground(int x, int y, int W, int H) {
	double cx = W * 0.5, cy = H * 0.40;
	double dx = (x + 0.5 - cx) / W, dy = (y + 0.5 - cy) / H;
	double d = sqrt(dx * dx + dy * dy) / 0.75;
	double t = bm_clamp01(d);
	t = t * t * (3 - 2 * t);
	// Fine ordered dither keeps the 8-bit gradient free of bands.
	static const int8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
	double n = (bayer[y & 3][x & 3] - 7.5) / 16.0;
	double r = 0x24 + (0x0B - 0x24) * t + n;
	double g = 0x1D + (0x09 - 0x1D) * t + n;
	double b = 0x19 + (0x08 - 0x19) * t + n;
	return ((uint32_t)(r < 0 ? 0 : r > 255 ? 255 : r) << 16) |
	       ((uint32_t)(g < 0 ? 0 : g > 255 ? 255 : g) << 8) |
	       (uint32_t)(b < 0 ? 0 : b > 255 ? 255 : b);
}

// Signed distance to a rounded box (centre 0,0, half extents hx,hy).
static inline double bm_sd_box(double px, double py, double hx, double hy, double r) {
	double qx = fabs(px) - hx + r, qy = fabs(py) - hy + r;
	double ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
	double inside = qx > qy ? qx : qy;
	if (inside > 0) inside = 0;
	return sqrt(ox * ox + oy * oy) + inside - r;
}

// Distance (in tile units, tile = 1.0 wide) to the T glyph: a crossbar and a
// stem of one stroke weight, rounded ends. The glyph's box (v -0.258..0.264)
// is centred on the tile, so the letter does not float high or low.
static inline double bm_sd_glyph(double u, double v) {
	const double t = 0.058;                                  // half stroke
	double bar = bm_sd_box(u, v + 0.200, 0.255, t, t);       // crossbar
	double stem = bm_sd_box(u, v - 0.032, t, 0.232, t);      // stem, v -0.200..0.264
	return bar < stem ? bar : stem;
}

// Shade one pixel of the mark over `under`. Returns the composited colour.
static inline uint32_t bootmark_pixel(int x, int y, const BootMarkLayout *L,
                                      const BootMarkAnim *A, uint32_t under) {
	double s = L->size * (A->scale > 0 ? A->scale : 1);
	double cx = L->cx, cy = L->cy - A->lift;
	double px = x + 0.5 - cx, py = y + 0.5 - cy;
	double half = s * 0.5, rad = s * 0.25;
	double d = bm_sd_box(px, py, half, half, rad);           // pixels
	double fade = bm_clamp01(A->fade);
	uint32_t c = under;

	// Far from everything this pixel can change: leave it (keeps the
	// launcher's per-frame cost to the area around the tile).
	double reach = s * (A->glow > 0 ? 0.6 : 0.36);
	if (A->ring >= 0 && A->ring <= 1 && A->ring * L->ring_reach + 4 > reach)
		reach = A->ring * L->ring_reach + 4;
	if (d > reach)
		return c;

	// Ripple: a thin ring leaving the tile edge.
	if (A->ring >= 0 && A->ring <= 1) {
		double rr = A->ring * L->ring_reach;
		double w = 1.6 + 2.0 * (1 - A->ring);
		double k = 1 - fabs(d - rr) / w;
		if (k > 0) c = bm_mix(c, BOOTMARK_ACCENT, k * 0.55 * (1 - A->ring) * fade);
	}
	// Soft drop shadow, then the halo.
	if (d > -1) {
		double sd = bm_sd_box(px, py - s * 0.07, half, half, rad);
		double sh = 1 - bm_clamp01(sd / (s * 0.22));
		if (sh > 0) c = bm_mix(c, 0x000000u, sh * sh * 0.45 * fade);
		if (A->glow > 0) {
			double g = 1 - bm_clamp01(d / (s * 0.6));
			if (g > 0) c = bm_mix(c, BOOTMARK_ACCENT, g * g * 0.42 * A->glow * fade);
		}
	}
	double cover = bm_clamp01(0.5 - d);
	if (cover <= 0) return c;

	// Tile face: vertical terracotta gradient, lit a little from the top.
	double ty = bm_clamp01((py + half) / s);
	uint32_t face = bm_mix(0xE8915Fu, 0xB24E2Cu, ty);
	double rim = 1 - bm_clamp01((-d) / 2.2);                 // 2 px inner rim
	if (py < 0) face = bm_mix(face, 0xFFC9A3u, rim * 0.35 * (1 - ty * 2));
	if (A->sheen >= 0 && A->sheen <= 1) {
		double pos = (A->sheen * 2.4 - 1.2) * s;             // sweeps across
		double band = (px + py * 0.6) - pos;
		double k = 1 - fabs(band) / (s * 0.16);
		if (k > 0) face = bm_mix(face, 0xFFE2CCu, k * k * 0.45);
	}
	// The glyph: cream bars with a faint shadow cut into the tile.
	double u = px / s, v = py / s;
	double gd = bm_sd_glyph(u, v) * s;
	double gsh = bm_sd_glyph(u, v - 0.022) * s;
	double shadow = 1 - bm_clamp01(gsh / (s * 0.035));
	if (shadow > 0) face = bm_mix(face, 0x6E2A14u, shadow * 0.35);
	double ink = bm_clamp01(0.5 - gd);
	if (ink > 0) face = bm_mix(face, BOOTMARK_INK, ink);

	return bm_mix(c, face, cover * fade);
}

// Bounding box of everything bootmark_pixel can change (clipped to W x H).
static inline void bootmark_bounds(const BootMarkLayout *L, const BootMarkAnim *A,
                                   int W, int H, int *x0, int *y0, int *x1, int *y1) {
	double s = L->size * (A->scale > 1 ? A->scale : 1);
	double reach = s * 0.5 + L->ring_reach + 4;
	double cy = L->cy - A->lift;
	*x0 = (int)(L->cx - reach); *x1 = (int)(L->cx + reach) + 1;
	*y0 = (int)(cy - reach); *y1 = (int)(cy + reach + s * 0.3) + 1;
	if (*x0 < 0) *x0 = 0;
	if (*y0 < 0) *y0 = 0;
	if (*x1 > W) *x1 = W;
	if (*y1 > H) *y1 = H;
}

#endif

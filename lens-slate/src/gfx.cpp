#include "gfx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The font bitmaps are zlib-compressed. On the board we use the decompressor
// built into the ESP32's ROM; on a computer (previews) we use zlib.
#ifdef SLATE_HOST_PREVIEW
#include <zlib.h>
static bool inflateBitmap(uint8_t *dst, unsigned long dstLen, const uint8_t *src,
                          unsigned long srcLen) {
  return uncompress(dst, &dstLen, src, srcLen) == Z_OK;
}
#else
#if defined(CONFIG_IDF_TARGET_ESP32S3)
#include "esp32s3/rom/miniz.h"
#else
#include "esp32/rom/miniz.h"
#endif
// The decompressor's working state is about 11 KB: far too big for the task
// stack (tinfl_decompress_mem_to_mem() puts it there and overflows it), so it
// lives here, allocated once.
static tinfl_decompressor inflator;

static bool inflateBitmap(uint8_t *dst, unsigned long dstLen, const uint8_t *src,
                          unsigned long srcLen) {
  tinfl_init(&inflator);
  size_t inLen = srcLen;
  size_t outLen = dstLen;
  tinfl_status status = tinfl_decompress(
      &inflator, src, &inLen, dst, dst, &outLen,
      TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
  return status == TINFL_STATUS_DONE && outLen == dstLen;
}
#endif

namespace gfx {

static uint8_t *buf = nullptr;
static bool flipped = false;
static bool inverted = false;
static bool landscape = false;

static const int PHYS_W = FB_WIDTH;
static const int PHYS_H = FB_HEIGHT;

void begin(uint8_t *fb, bool flip, bool invert) {
  buf = fb;
  flipped = flip;
  inverted = invert;
  landscape = false;
}

void setLandscape(bool on) { landscape = on; }
int width() { return landscape ? LW : W; }
int height() { return landscape ? LH : H; }

void clear(uint8_t shade) {
  if (inverted) shade = 15 - shade;
  uint8_t v = (shade & 0x0F) | (shade << 4);
  memset(buf, v, PHYS_W * PHYS_H / 2);
}

// Logical portrait (x, y) -> physical landscape (px, py).
static inline bool toPhys(int x, int y, int &px, int &py) {
  if (landscape) {
    if (x < 0 || x >= LW || y < 0 || y >= LH) return false;
    px = flipped ? PHYS_W - 1 - x : x;
    py = flipped ? PHYS_H - 1 - y : y;
    return true;
  }
  if (x < 0 || x >= W || y < 0 || y >= H) return false;
  if (!flipped) {
    px = y;
    py = PHYS_H - 1 - x;
  } else {
    px = PHYS_W - 1 - y;
    py = x;
  }
  return true;
}

void pixel(int x, int y, uint8_t shade) {
  int px, py;
  if (!toPhys(x, y, px, py)) return;
  if (inverted) shade = 15 - shade;
  uint8_t *p = &buf[py * (PHYS_W / 2) + px / 2];
  if (px & 1) *p = (*p & 0x0F) | (shade << 4);
  else *p = (*p & 0xF0) | (shade & 0x0F);
}

uint8_t getPixel(int x, int y) {
  int px, py;
  if (!toPhys(x, y, px, py)) return WHITE;
  uint8_t v = buf[py * (PHYS_W / 2) + px / 2];
  uint8_t s = (px & 1) ? (v >> 4) : (v & 0x0F);
  return inverted ? 15 - s : s;
}

uint8_t screenPixel(int x, int y) {
  uint8_t s = getPixel(x, y);
  return inverted ? 15 - s : s;
}

void fillRect(int x, int y, int w, int h, uint8_t shade) {
  for (int yy = y; yy < y + h; yy++)
    for (int xx = x; xx < x + w; xx++) pixel(xx, yy, shade);
}

void hline(int x, int y, int w, int t, uint8_t shade) { fillRect(x, y, w, t, shade); }
void vline(int x, int y, int h, int t, uint8_t shade) { fillRect(x, y, t, h, shade); }

void frame(int x, int y, int w, int h, int t, uint8_t shade) {
  hline(x, y, w, t, shade);
  hline(x, y + h - t, w, t, shade);
  vline(x, y, h, t, shade);
  vline(x + w - t, y, h, t, shade);
}

// --- text -------------------------------------------------------------------

static uint32_t nextCodepoint(const char *&s) {
  const uint8_t *u = (const uint8_t *)s;
  if (!*u) return 0;
  uint32_t cp;
  int len;
  if (u[0] < 0x80) { cp = u[0]; len = 1; }
  else if ((u[0] & 0xE0) == 0xC0) { cp = u[0] & 0x1F; len = 2; }
  else if ((u[0] & 0xF0) == 0xE0) { cp = u[0] & 0x0F; len = 3; }
  else if ((u[0] & 0xF8) == 0xF0) { cp = u[0] & 0x07; len = 4; }
  else { s++; return '?'; }
  for (int i = 1; i < len; i++) {
    if ((u[i] & 0xC0) != 0x80) { s += i; return '?'; }
    cp = (cp << 6) | (u[i] & 0x3F);
  }
  s += len;
  return cp;
}

static const GFXglyph *findGlyph(const GFXfont *font, uint32_t cp) {
  for (uint32_t i = 0; i < font->interval_count; i++) {
    const UnicodeInterval &iv = font->intervals[i];
    if (cp >= iv.first && cp <= iv.last) return &font->glyph[iv.offset + (cp - iv.first)];
  }
  return nullptr;
}

static const GFXglyph *glyphOrFallback(const GFXfont *font, uint32_t cp) {
  const GFXglyph *g = findGlyph(font, cp);
  return g ? g : findGlyph(font, '?');
}

int textWidth(const GFXfont *font, const char *s) {
  if (!s) return 0;
  int w = 0;
  uint32_t cp;
  while ((cp = nextCodepoint(s))) {
    const GFXglyph *g = glyphOrFallback(font, cp);
    if (g) w += g->advance_x;
  }
  return w;
}

// Returns the glyph's 4-bit coverage bitmap (two pixels per byte); *owned is
// set when the caller must free() it.
static uint8_t *glyphBitmap(const GFXfont *font, const GFXglyph *g, bool *owned) {
  *owned = false;
  int bw = (g->width + 1) / 2;
  unsigned long size = (unsigned long)bw * g->height;
  if (size == 0) return nullptr;
  if (!font->compressed) return &font->bitmap[g->data_offset];
  uint8_t *bitmap = (uint8_t *)malloc(size);
  if (!bitmap) return nullptr;
  if (!inflateBitmap(bitmap, size, &font->bitmap[g->data_offset], g->compressed_size)) {
    free(bitmap);
    return nullptr;
  }
  *owned = true;
  return bitmap;
}

static inline void blend(int px, int py, uint8_t fg, int a) {
  int old = getPixel(px, py);
  int v = old + ((int)fg - old) * a / 15;  // blend onto what's there
  pixel(px, py, (uint8_t)v);
}

static void drawGlyph(const GFXfont *font, const GFXglyph *g, int x, int y, uint8_t fg) {
  bool owned;
  uint8_t *bitmap = glyphBitmap(font, g, &owned);
  if (!bitmap) return;
  int bw = (g->width + 1) / 2;
  for (int row = 0; row < g->height; row++) {
    for (int col = 0; col < g->width; col++) {
      uint8_t b = bitmap[row * bw + col / 2];
      uint8_t a = (col & 1) ? (b >> 4) : (b & 0x0F);  // coverage 0..15
      if (a) blend(x + g->left + col, y - g->top + row, fg, a);
    }
  }
  if (owned) free(bitmap);
}

// Same, enlarged num/den times with bilinear smoothing so edges stay soft
// instead of turning into steps.
static void drawGlyphScaled(const GFXfont *font, const GFXglyph *g, int x, int y, int num,
                            int den, uint8_t fg) {
  bool owned;
  uint8_t *bitmap = glyphBitmap(font, g, &owned);
  if (!bitmap) return;
  int bw = (g->width + 1) / 2;
  auto cov = [&](int col, int row) -> int {
    if (col < 0 || row < 0 || col >= g->width || row >= g->height) return 0;
    uint8_t b = bitmap[row * bw + col / 2];
    return (col & 1) ? (b >> 4) : (b & 0x0F);
  };
  int ox = x + g->left * num / den, oy = y - g->top * num / den;
  int outW = (g->width * num + den - 1) / den, outH = (g->height * num + den - 1) / den;
  for (int r = 0; r < outH; r++) {
    int sy = ((2 * r + 1) * 128 * den) / num - 128;  // source position, 1/256 px
    int r0 = sy >> 8, fy = sy & 255;                 // (arithmetic shift: floor)
    for (int c = 0; c < outW; c++) {
      int sx = ((2 * c + 1) * 128 * den) / num - 128;
      int c0 = sx >> 8, fx = sx & 255;
      int top = cov(c0, r0) * (256 - fx) + cov(c0 + 1, r0) * fx;
      int bot = cov(c0, r0 + 1) * (256 - fx) + cov(c0 + 1, r0 + 1) * fx;
      int a = (top * (256 - fy) + bot * fy + 32768) >> 16;
      if (a) blend(ox + c, oy + r, fg, a > 15 ? 15 : a);
    }
  }
  if (owned) free(bitmap);
}

void text(const GFXfont *font, const char *s, int x, int y, uint8_t fg) {
  if (!s) return;
  uint32_t cp;
  while ((cp = nextCodepoint(s))) {
    const GFXglyph *g = glyphOrFallback(font, cp);
    if (!g) continue;
    drawGlyph(font, g, x, y, fg);
    x += g->advance_x;
  }
}

void inkSpan(const GFXfont *font, const char *s, int &left, int &right) {
  left = right = 0;
  if (!s) return;
  int x = 0;
  bool first = true;
  uint32_t cp;
  while ((cp = nextCodepoint(s))) {
    const GFXglyph *g = glyphOrFallback(font, cp);
    if (!g) continue;
    if (g->width) {
      if (first) left = x + g->left;
      right = x + g->left + g->width;
      first = false;
    }
    x += g->advance_x;
  }
}

int textWidthScaled(const GFXfont *font, const char *s, int num, int den) {
  return textWidth(font, s) * num / den;
}

void textScaled(const GFXfont *font, const char *s, int x, int y, int num, int den,
                uint8_t fg) {
  if (!s) return;
  if (num == den) {
    text(font, s, x, y, fg);
    return;
  }
  int adv = 0;  // in font pixels, scaled when used so rounding doesn't add up
  uint32_t cp;
  while ((cp = nextCodepoint(s))) {
    const GFXglyph *g = glyphOrFallback(font, cp);
    if (!g) continue;
    drawGlyphScaled(font, g, x + adv * num / den, y, num, den, fg);
    adv += g->advance_x;
  }
}

void textRight(const GFXfont *font, const char *s, int rightX, int y, uint8_t fg) {
  text(font, s, rightX - textWidth(font, s), y, fg);
}

void textCentered(const GFXfont *font, const char *s, int centerX, int y, uint8_t fg) {
  text(font, s, centerX - textWidth(font, s) / 2, y, fg);
}

void fit(const GFXfont *font, const char *s, int maxW, char *out, size_t outSize) {
  if (!outSize) return;
  strncpy(out, s ? s : "", outSize - 1);
  out[outSize - 1] = 0;
  if (textWidth(font, out) <= maxW) return;
  size_t n = strlen(out);
  char tmp[256];
  while (n > 0) {
    n--;
    while (n > 0 && (((uint8_t)out[n]) & 0xC0) == 0x80) n--;  // keep UTF-8 whole
    snprintf(tmp, sizeof(tmp), "%.*s...", (int)n, out);
    if (textWidth(font, tmp) <= maxW) break;
  }
  snprintf(out, outSize, "%.*s...", (int)n, s);
}

int centredBaseline(const GFXfont *font, int top, int height) {
  // Digits and capitals are roughly 0.72 of the ascender tall.
  int capH = font->ascender * 72 / 100;
  return top + (height + capH) / 2;
}

}  // namespace gfx

// ============================================================================
//  Discreet Screen - photo frame maths (no Arduino code, so it can be checked on a PC)
//
//  - exif_orientation(): which way up a phone photo should be shown (the EXIF
//    "Orientation" tag: 1 normal, 3 upside down, 6 turn right, 8 turn left).
//  - photo_plan(): how big the photo is drawn so the whole of it fits the screen,
//    centred with black bars, and which decoder scale (1, 1/2, 1/4, 1/8) to use.
//  - photo_draw_block(): puts one decoded block of the photo (RGB888) onto the
//    screen-sized picture (RGB565), turned and scaled (nearest pixel).
// ============================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

struct PhotoPlan {
  uint8_t  orient;          // 1, 3, 6 or 8
  uint8_t  scale;           // decoder scale: 0 = full size, 1 = 1/2, 2 = 1/4, 3 = 1/8
  uint32_t srcW, srcH;      // the decoded photo (before turning)
  uint32_t turnW, turnH;    // after turning
  uint32_t fitW, fitH;      // its size on the screen
  uint32_t offX, offY;      // where it starts on the screen (the black bars)
};

// Mirrored orientations (2, 4, 5, 7: rare, some front cameras) are shown turned only.
static inline uint8_t photo_simple_orient(int o) {
  switch (o) {
    case 3: case 4: return 3;
    case 5: case 6: return 6;
    case 7: case 8: return 8;
    default:        return 1;
  }
}

static inline uint32_t photo_rd16(const uint8_t *p, bool le) { return le ? (p[0] | (p[1] << 8)) : ((p[0] << 8) | p[1]); }
static inline uint32_t photo_rd32(const uint8_t *p, bool le) {
  return le ? (p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24))
            : (((uint32_t)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]);
}

// b = the start of a JPEG file (n bytes of it). Returns 1..8, or 1 if not found.
static inline int exif_orientation(const uint8_t *b, size_t n) {
  if (n < 4 || b[0] != 0xFF || b[1] != 0xD8) return 1;
  size_t p = 2;
  while (p + 4 <= n) {
    if (b[p] != 0xFF) return 1;
    const uint8_t m = b[p + 1];
    if (m == 0xFF) { p++; continue; }              // padding
    if (m == 0xDA || m == 0xD9) return 1;           // the picture data starts: no EXIF
    const size_t len = (b[p + 2] << 8) | b[p + 3];
    if (len < 2) return 1;
    if (m == 0xE1 && len >= 16 && p + 10 <= n && memcmp(b + p + 4, "Exif\0\0", 6) == 0) {
      const uint8_t *t = b + p + 10;                // the TIFF header
      size_t tn = len - 8;
      if (tn > n - (p + 10)) tn = n - (p + 10);
      if (tn < 8) return 1;
      bool le;
      if (t[0] == 'I' && t[1] == 'I') le = true;
      else if (t[0] == 'M' && t[1] == 'M') le = false;
      else return 1;
      const uint32_t ifd = photo_rd32(t + 4, le);
      if (ifd > tn || tn - ifd < 2) return 1;
      const uint32_t count = photo_rd16(t + ifd, le);
      for (uint32_t i = 0; i < count; i++) {
        const size_t e = ifd + 2 + 12 * (size_t)i;
        if (e + 12 > tn) break;
        if (photo_rd16(t + e, le) == 0x0112) {
          const uint32_t v = photo_rd16(t + e + 8, le);
          return (v >= 1 && v <= 8) ? (int)v : 1;
        }
      }
      return 1;
    }
    p += 2 + len;
  }
  return 1;
}

// w, h: the photo's size in the file. False if it can't be drawn.
static inline bool photo_plan(uint32_t w, uint32_t h, int exifOrient, uint32_t scrW, uint32_t scrH, PhotoPlan &p) {
  if (!w || !h || !scrW || !scrH) return false;
  p.orient = photo_simple_orient(exifOrient);
  const bool turn = (p.orient == 6 || p.orient == 8);
  const uint32_t tw = turn ? h : w, th = turn ? w : h;
  if ((uint64_t)tw * scrH >= (uint64_t)th * scrW) {     // wider than the screen: bars top and bottom
    p.fitW = scrW;
    p.fitH = (uint32_t)(((uint64_t)th * scrW + tw / 2) / tw);
  } else {                                              // taller: bars at the sides
    p.fitH = scrH;
    p.fitW = (uint32_t)(((uint64_t)tw * scrH + th / 2) / th);
  }
  if (p.fitW < 1) p.fitW = 1;
  if (p.fitH < 1) p.fitH = 1;
  // The smallest decode that is still at least the size drawn (quicker, and sharper than shrinking a lot)
  p.scale = 0;
  while (p.scale < 3 && (tw >> (p.scale + 1)) >= p.fitW && (th >> (p.scale + 1)) >= p.fitH) p.scale++;
  p.srcW = w >> p.scale;
  p.srcH = h >> p.scale;
  if (!p.srcW || !p.srcH) return false;
  p.turnW = turn ? p.srcH : p.srcW;
  p.turnH = turn ? p.srcW : p.srcH;
  p.offX = (scrW - p.fitW) / 2;
  p.offY = (scrH - p.fitH) / 2;
  return true;
}

// One decoded block: rows of (r - l + 1) RGB888 pixels, covering l..r, t..b of the decoded photo.
// dst: the screen-sized RGB565 picture, scrW pixels wide.
static inline void photo_draw_block(const PhotoPlan &p, const uint8_t *rgb, uint32_t l, uint32_t t,
                                    uint32_t r, uint32_t b, uint16_t *dst, uint32_t scrW) {
  if (l >= p.srcW || t >= p.srcH || r < l || b < t) return;
  const uint32_t rowLen = r - l + 1;                // before clipping: the layout of rgb
  if (r >= p.srcW) r = p.srcW - 1;
  if (b >= p.srcH) b = p.srcH - 1;
  uint32_t x0, x1, y0, y1;                          // the block, turned
  switch (p.orient) {
    case 3:  x0 = p.srcW - 1 - r; x1 = p.srcW - 1 - l; y0 = p.srcH - 1 - b; y1 = p.srcH - 1 - t; break;
    case 6:  x0 = p.srcH - 1 - b; x1 = p.srcH - 1 - t; y0 = l; y1 = r; break;
    case 8:  x0 = t; x1 = b; y0 = p.srcW - 1 - r; y1 = p.srcW - 1 - l; break;
    default: x0 = l; x1 = r; y0 = t; y1 = b; break;
  }
  // The screen pixels d whose nearest photo pixel, d * turn / fit, falls in the block
  const uint32_t dx0 = (x0 * p.fitW + p.turnW - 1) / p.turnW;
  uint32_t dx1 = ((x1 + 1) * p.fitW + p.turnW - 1) / p.turnW;   // one past the end
  const uint32_t dy0 = (y0 * p.fitH + p.turnH - 1) / p.turnH;
  uint32_t dy1 = ((y1 + 1) * p.fitH + p.turnH - 1) / p.turnH;
  if (dx1 > p.fitW) dx1 = p.fitW;
  if (dy1 > p.fitH) dy1 = p.fitH;
  for (uint32_t dy = dy0; dy < dy1; dy++) {
    const uint32_t oy = dy * p.turnH / p.fitH;
    uint16_t *out = dst + (size_t)(p.offY + dy) * scrW + p.offX;
    for (uint32_t dx = dx0; dx < dx1; dx++) {
      const uint32_t ox = dx * p.turnW / p.fitW;
      uint32_t sx, sy;                              // back to the decoded photo
      switch (p.orient) {
        case 3:  sx = p.srcW - 1 - ox; sy = p.srcH - 1 - oy; break;
        case 6:  sx = oy;              sy = p.srcH - 1 - ox; break;
        case 8:  sx = p.srcW - 1 - oy; sy = ox;              break;
        default: sx = ox;              sy = oy;              break;
      }
      const uint8_t *px = rgb + 3 * ((size_t)(sy - t) * rowLen + (sx - l));
      out[dx] = (uint16_t)(((px[0] & 0xF8) << 8) | ((px[1] & 0xFC) << 3) | (px[2] >> 3));
    }
  }
}

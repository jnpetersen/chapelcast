#include "chapelcast/VideoConvert.h"

#include <algorithm>
#include <cstring>

namespace chapelcast {

FitRect fitRect(int srcW, int srcH, int dstW, int dstH) {
  if (srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0) return {0, 0, 0, 0};
  // Compare aspect ratios with integer cross-multiplication to avoid rounding surprises.
  int w, h;
  if (static_cast<int64_t>(srcW) * dstH >= static_cast<int64_t>(dstW) * srcH) {
    w = dstW;
    h = static_cast<int>(static_cast<int64_t>(srcH) * dstW / srcW);
  } else {
    h = dstH;
    w = static_cast<int>(static_cast<int64_t>(srcW) * dstH / srcH);
  }
  w = std::max(1, std::min(w, dstW));
  h = std::max(1, std::min(h, dstH));
  return {(dstW - w) / 2, (dstH - h) / 2, w, h};
}

void fillBgr24(uint8_t* dst, int w, int h, uint8_t b, uint8_t g, uint8_t r) {
  const size_t n = static_cast<size_t>(w) * h;
  if (b == g && g == r) {
    std::memset(dst, b, n * 3);
    return;
  }
  for (size_t i = 0; i < n; ++i) {
    dst[i * 3 + 0] = b;
    dst[i * 3 + 1] = g;
    dst[i * 3 + 2] = r;
  }
}

void blendBytes(const uint8_t* a, const uint8_t* b, uint8_t* out, size_t bytes, float t) {
  const int w = static_cast<int>(std::clamp(t, 0.0f, 1.0f) * 256.0f + 0.5f);  // 0..256
  if (w <= 0) {
    if (out != a) std::memcpy(out, a, bytes);
    return;
  }
  if (w >= 256) {
    if (out != b) std::memcpy(out, b, bytes);
    return;
  }
  const int iw = 256 - w;
  for (size_t i = 0; i < bytes; ++i) out[i] = static_cast<uint8_t>((a[i] * iw + b[i] * w) >> 8);
}

void bgraToBgr24Fit(const uint8_t* src, int srcW, int srcH, int srcStride,
                    uint8_t* dst, int dstW, int dstH) {
  const FitRect fr = fitRect(srcW, srcH, dstW, dstH);
  if (fr.w <= 0 || fr.h <= 0) {
    fillBgr24(dst, dstW, dstH, 0, 0, 0);
    return;
  }
  const bool full = fr.x == 0 && fr.y == 0 && fr.w == dstW && fr.h == dstH;
  if (!full) fillBgr24(dst, dstW, dstH, 0, 0, 0);

  const size_t dstStride = static_cast<size_t>(dstW) * 3;

  if (fr.w == srcW && fr.h == srcH) {
    // Same size (the common 1080p camera case): straight channel drop.
    for (int y = 0; y < srcH; ++y) {
      const uint8_t* s = src + static_cast<size_t>(y) * srcStride;
      uint8_t* d = dst + static_cast<size_t>(y + fr.y) * dstStride + static_cast<size_t>(fr.x) * 3;
      for (int x = 0; x < srcW; ++x) {
        d[0] = s[0];
        d[1] = s[1];
        d[2] = s[2];
        s += 4;
        d += 3;
      }
    }
    return;
  }

  // Scaled: nearest-neighbour sampling with a precomputed column map. Good enough for the
  // milestone-1 pipeline; the GPU compositor in milestone 2 replaces this for quality scaling.
  std::vector<int> xmap(static_cast<size_t>(fr.w));
  for (int x = 0; x < fr.w; ++x) {
    xmap[x] = std::min(srcW - 1, static_cast<int>((static_cast<int64_t>(x) * 2 + 1) * srcW / (2 * fr.w)));
  }
  for (int y = 0; y < fr.h; ++y) {
    const int sy = std::min(srcH - 1, static_cast<int>((static_cast<int64_t>(y) * 2 + 1) * srcH / (2 * fr.h)));
    const uint8_t* srow = src + static_cast<size_t>(sy) * srcStride;
    uint8_t* d = dst + static_cast<size_t>(y + fr.y) * dstStride + static_cast<size_t>(fr.x) * 3;
    for (int x = 0; x < fr.w; ++x) {
      const uint8_t* s = srow + static_cast<size_t>(xmap[x]) * 4;
      d[0] = s[0];
      d[1] = s[1];
      d[2] = s[2];
      d += 3;
    }
  }
}

}  // namespace chapelcast

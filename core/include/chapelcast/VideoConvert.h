#pragma once
// Pixel conversion helpers shared by the output engine. No platform or Qt dependencies.

#include <cstdint>
#include <vector>

namespace chapelcast {

// Size of the frames ChapelCast sends to the virtual camera.
constexpr int kOutputWidth = 1920;
constexpr int kOutputHeight = 1080;
constexpr int kOutputFps = 30;

// Converts a 32-bit BGRX/BGRA image (top-down, `srcStride` bytes per row) into a tightly packed,
// top-down 24-bit BGR image of dstW x dstH. The source is scaled to fit while keeping its aspect
// ratio, and the rest is filled with black (letterbox/pillarbox).
// `dst` must hold dstW * dstH * 3 bytes.
void bgraToBgr24Fit(const uint8_t* src, int srcW, int srcH, int srcStride,
                    uint8_t* dst, int dstW, int dstH);

// Fills a 24-bit BGR image with one color.
void fillBgr24(uint8_t* dst, int w, int h, uint8_t b, uint8_t g, uint8_t r);

// Fit rectangle of a srcW x srcH image inside dstW x dstH, centered, aspect preserved.
struct FitRect { int x, y, w, h; };
FitRect fitRect(int srcW, int srcH, int dstW, int dstH);

}  // namespace chapelcast

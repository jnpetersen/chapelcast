#pragma once
// Soft blur for drop shadows: three box blurs approximate a Gaussian. Works in place on an 8-bit
// single-channel (alpha) image.

#include <cstdint>

namespace chapelcast {

void blurAlpha(uint8_t* data, int width, int height, int stride, int radius);

}  // namespace chapelcast

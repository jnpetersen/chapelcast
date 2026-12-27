#include "chapelcast/Blur.h"

#include <algorithm>
#include <vector>

namespace chapelcast {
namespace {

// One box-blur pass over `count` samples spaced `step` bytes apart. Outside the image counts as 0.
void boxLine(uint8_t* p, int count, int step, int radius, std::vector<uint8_t>& tmp) {
  for (int i = 0; i < count; ++i) tmp[i] = p[static_cast<int64_t>(i) * step];
  const int window = radius * 2 + 1;
  int sum = 0;
  for (int i = 0; i <= std::min(radius, count - 1); ++i) sum += tmp[i];
  for (int i = 0; i < count; ++i) {
    p[static_cast<int64_t>(i) * step] = static_cast<uint8_t>((sum + window / 2) / window);
    if (i + radius + 1 < count) sum += tmp[i + radius + 1];
    if (i - radius >= 0) sum -= tmp[i - radius];
  }
}

}  // namespace

void blurAlpha(uint8_t* data, int width, int height, int stride, int radius) {
  if (!data || width <= 0 || height <= 0 || radius <= 0) return;
  const int r = std::max(1, radius / 2);  // three passes of r spread about as far as `radius`
  std::vector<uint8_t> tmp(static_cast<size_t>(std::max(width, height)));
  for (int pass = 0; pass < 3; ++pass) {
    for (int y = 0; y < height; ++y) boxLine(data + static_cast<int64_t>(y) * stride, width, 1, r, tmp);
    for (int x = 0; x < width; ++x) boxLine(data + x, height, stride, r, tmp);
  }
}

}  // namespace chapelcast

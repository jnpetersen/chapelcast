#pragma once
// Slideshow timing: which image is showing and how far into the crossfade to the next one we are.

#include <cstdint>

namespace chapelcast {

struct SlidePosition {
  int index = 0;      // image on screen
  int next = 0;       // image fading in (== index when not fading)
  float blend = 0.f;  // 0 = only `index`, 1 = only `next`
};

// `elapsedMs` since the slideshow started; each image is on screen for `holdMs` (including its
// crossfade into the next one, which takes the last `fadeMs` of the hold). Loops forever.
// With one image (or none) nothing fades.
constexpr SlidePosition slideAt(int64_t elapsedMs, int count, int holdMs, int fadeMs) {
  SlidePosition p;
  if (count <= 1 || holdMs <= 0) return p;
  if (elapsedMs < 0) elapsedMs = 0;
  if (fadeMs < 0) fadeMs = 0;
  if (fadeMs > holdMs) fadeMs = holdMs;
  const int64_t cycle = static_cast<int64_t>(holdMs) * count;
  const int64_t t = elapsedMs % cycle;
  p.index = static_cast<int>(t / holdMs);
  p.next = (p.index + 1) % count;
  const int64_t local = t - static_cast<int64_t>(p.index) * holdMs;
  const int64_t fadeStart = holdMs - fadeMs;
  if (fadeMs > 0 && local >= fadeStart) {
    p.blend = static_cast<float>(local - fadeStart) / static_cast<float>(fadeMs);
  } else {
    p.next = p.index;
  }
  return p;
}

}  // namespace chapelcast

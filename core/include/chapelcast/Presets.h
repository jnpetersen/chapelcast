#pragma once
// Maps the operator's preset buttons to the numbers sent to the camera over NDI.

namespace chapelcast {

constexpr int kPresetButtons = 9;

// Button `index` (0-based) with the first button set to `first` (e.g. 1 or 31).
// `cameraCountsFromZero`: some cameras number presets from 0 over NDI while their web page shows them
// from 1; when set, we send one less so the button matches the web page. Result is clamped to NDI's 0..99.
constexpr int presetNumberFor(int first, int index, bool cameraCountsFromZero) {
  const int n = first + index - (cameraCountsFromZero ? 1 : 0);
  return n < 0 ? 0 : (n > 99 ? 99 : n);
}

}  // namespace chapelcast

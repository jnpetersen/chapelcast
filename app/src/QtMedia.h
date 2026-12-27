#pragma once
// Turns Qt's video frames and sound buffers into ChapelCast's own formats.

#include "CameraFeed.h"

#include <vector>

class QAudioBuffer;
class QVideoFrame;

// Converts to BGRX. Leaves `out.seq` alone. False if the frame can't be read.
bool toBgrx(const QVideoFrame& frame, VideoFrame& out);

// Appends the buffer to `out` as 48 kHz stereo float.
void appendStereo48k(const QAudioBuffer& buffer, std::vector<float>& out);

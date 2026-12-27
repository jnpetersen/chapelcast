#include "QtMedia.h"

#include <chapelcast/Mixer.h>

#include <QAudioBuffer>
#include <QImage>
#include <QVideoFrame>

#include <cstring>

bool toBgrx(const QVideoFrame& frame, VideoFrame& out) {
  if (!frame.isValid()) return false;
  // RGB32 in memory is B,G,R,0xFF on little-endian Windows/x86, i.e. exactly BGRX.
  const QImage img = frame.toImage().convertToFormat(QImage::Format_RGB32);
  if (img.isNull()) return false;
  out.width = img.width();
  out.height = img.height();
  out.stride = static_cast<int>(img.bytesPerLine());
  const size_t bytes = static_cast<size_t>(img.bytesPerLine()) * img.height();
  out.data.resize(bytes);
  std::memcpy(out.data.data(), img.constBits(), bytes);
  return true;
}

void appendStereo48k(const QAudioBuffer& buffer, std::vector<float>& out) {
  if (!buffer.isValid()) return;
  const QAudioFormat fmt = buffer.format();
  const int channels = fmt.channelCount();
  const int frames = static_cast<int>(buffer.frameCount());
  if (channels <= 0 || frames <= 0) return;
  if (fmt.sampleFormat() == QAudioFormat::Float) {
    chapelcast::interleavedToStereo48k(buffer.constData<float>(), channels, frames, fmt.sampleRate(), out);
    return;
  }
  std::vector<float> samples(static_cast<size_t>(frames) * channels);
  const char* raw = buffer.constData<char>();
  for (size_t i = 0; i < samples.size(); ++i)
    samples[i] = fmt.normalizedSampleValue(raw + i * fmt.bytesPerSample());
  chapelcast::interleavedToStereo48k(samples.data(), channels, frames, fmt.sampleRate(), out);
}

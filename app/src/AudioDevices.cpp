#include "AudioDevices.h"

#include <QMediaDevices>

#if defined(_WIN32)
#include <QtMultimedia/private/qplatformaudiodevices_p.h>
QList<QAudioDevice> currentAudioOutputs() { return QPlatformAudioDevices::create()->audioOutputs(); }
QList<QAudioDevice> currentAudioInputs() { return QPlatformAudioDevices::create()->audioInputs(); }
#else
QList<QAudioDevice> currentAudioOutputs() { return QMediaDevices::audioOutputs(); }
QList<QAudioDevice> currentAudioInputs() { return QMediaDevices::audioInputs(); }
#endif

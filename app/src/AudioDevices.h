#pragma once
#include <QAudioDevice>
#include <QList>

// The sound devices Windows has right now. QMediaDevices keeps a cached list: when a device is
// added, Windows announces it before it can be listed, so Qt can cache a list without it.
QList<QAudioDevice> currentAudioOutputs();
QList<QAudioDevice> currentAudioInputs();

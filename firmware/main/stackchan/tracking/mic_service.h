#pragma once
#include <cstddef>
#include <cstdint>

namespace stackchan::tracking {

// Fed from the audio input task with every block read from the codec (interleaved).
void micTapFeed(const int16_t* interleaved, size_t frames, int channels, int sampleRate);

// Bearing of the voice heard in the last ~1.5 s, in robot-yaw degrees (positive: turn
// to the robot's left). False when no clear two-mic voice was heard.
bool voiceBearing(float& yawDegrees);

// Turn the head to the voice. Returns true when it moved.
bool turnToVoice();

}  // namespace stackchan::tracking

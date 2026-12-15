/*
 * SPDX-FileCopyrightText: 2026 StackChan Upgrades contributors
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <cstdint>
#include <string_view>
#include <vector>

namespace stackchan::motion {

// Angles are in 0.1 degree, like the servos. Yaw: negative is the robot's left.
// Pitch: larger is up. Rest pose is the head slightly raised, facing the user.
constexpr int kRestYaw   = 0;
constexpr int kRestPitch = 200;

enum class Gesture { Nod, Shake, Think, Surprise, Meh };

struct GestureStep {
    int yaw;
    int pitch;
    int speed;       // servo speed, 100..1000
    uint32_t holdMs; // time to wait before the next step
};

/** The ordered head poses of a gesture. Pure data, so it tests on the host. */
std::vector<GestureStep> gestureSteps(Gesture gesture);

/** Sum of all hold times. */
uint32_t gestureDurationMs(Gesture gesture);

/** Parse a name ("nod", "thinking", "SHAKE"...). False if unknown. */
bool parseGesture(std::string_view name, Gesture& out);

/** Gesture that goes with a xiaozhi emotion name. False if none. */
bool gestureForEmotion(std::string_view emotion, Gesture& out);

/**
 * Gesture for the opening words of a spoken reply: "Yes, ..." nods, "No, ..." shakes,
 * "Maybe ..." shrugs. "No problem" is not a no. False if the reply opens with none.
 */
bool gestureForReply(std::string_view text, Gesture& out);

}  // namespace stackchan::motion

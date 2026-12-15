/*
 * SPDX-FileCopyrightText: 2026 StackChan Upgrades contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "gesture_steps.h"
#include <cctype>
#include <string>

namespace stackchan::motion {

std::vector<GestureStep> gestureSteps(Gesture gesture)
{
    constexpr int dip = kRestPitch - 55;
    switch (gesture) {
        case Gesture::Nod:
            return {
                {kRestYaw, dip, 250, 350},       {kRestYaw, kRestPitch, 250, 350},
                {kRestYaw, dip, 250, 350},       {kRestYaw, kRestPitch, 200, 300},
            };
        case Gesture::Shake:
            return {
                {-130, kRestPitch, 280, 350},    {130, kRestPitch, 280, 420},
                {-130, kRestPitch, 280, 420},    {kRestYaw, kRestPitch, 220, 300},
            };
        case Gesture::Think:
            // Look up and to the robot's left, and stay there. The modifier goes home.
            return {{-180, 330, 140, 1800}};
        case Gesture::Surprise:
            // Quick lift, then hold wide and still.
            return {{kRestYaw, 360, 350, 1400}};
        case Gesture::Meh:
            // Slow half-shake with a small droop: "so-so".
            return {
                {-70, kRestPitch - 30, 120, 500}, {70, kRestPitch - 30, 120, 500},
                {kRestYaw, kRestPitch, 140, 300},
            };
    }
    return {};
}

uint32_t gestureDurationMs(Gesture gesture)
{
    uint32_t total = 0;
    for (auto& step : gestureSteps(gesture)) total += step.holdMs;
    return total;
}

static std::string lower(std::string_view s)
{
    std::string out(s);
    for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

bool parseGesture(std::string_view name, Gesture& out)
{
    auto n = lower(name);
    if (n == "nod" || n == "yes") {
        out = Gesture::Nod;
    } else if (n == "shake" || n == "no") {
        out = Gesture::Shake;
    } else if (n == "think" || n == "thinking") {
        out = Gesture::Think;
    } else if (n == "surprise" || n == "surprised") {
        out = Gesture::Surprise;
    } else if (n == "meh" || n == "shrug" || n == "maybe") {
        out = Gesture::Meh;
    } else {
        return false;
    }
    return true;
}

bool gestureForEmotion(std::string_view emotion, Gesture& out)
{
    auto e = lower(emotion);
    if (e == "thinking") {
        out = Gesture::Think;
    } else if (e == "surprised" || e == "shocked") {
        out = Gesture::Surprise;
    } else if (e == "happy" || e == "laughing") {
        out = Gesture::Nod;
    } else if (e == "angry") {
        out = Gesture::Shake;
    } else {
        return false;
    }
    return true;
}

}  // namespace stackchan::motion

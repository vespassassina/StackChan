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
    constexpr int dip = kRestPitch - 130;
    switch (gesture) {
        case Gesture::Nod:
            return {
                {kRestYaw, dip, 600, 280},       {kRestYaw, kRestPitch, 600, 280},
                {kRestYaw, dip, 600, 280},       {kRestYaw, kRestPitch, 400, 250},
            };
        case Gesture::Shake:
            return {
                {-250, kRestPitch, 700, 260},    {250, kRestPitch, 700, 320},
                {-250, kRestPitch, 700, 320},    {kRestYaw, kRestPitch, 500, 250},
            };
        case Gesture::Think:
            // Look up and to the robot's left, and stay there. The modifier goes home.
            return {{-320, 450, 250, 1800}};
        case Gesture::Surprise:
            // Quick lift, then hold wide and still.
            return {{kRestYaw, 500, 900, 1400}};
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

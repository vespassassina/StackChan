/*
 * SPDX-FileCopyrightText: 2026 StackChan Upgrades contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "gesture_steps.h"
#include <cctype>
#include <cstring>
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

bool gestureForReply(std::string_view text, Gesture& out)
{
    auto t = lower(text);
    size_t i = 0;
    while (i < t.size() && !std::isalpha(static_cast<unsigned char>(t[i])) && (unsigned char)t[i] < 0x80) i++;
    t = t.substr(i);
    auto starts = [&](const char* w) {
        const size_t n = std::strlen(w);
        if (t.compare(0, n, w) != 0) return false;
        return t.size() == n || !std::isalpha(static_cast<unsigned char>(t[n]));
    };
    auto after = [&](const char* w) {  // the text following word w
        return t.substr(std::strlen(w));
    };
    if (starts("no") || starts("nope")) {
        auto rest = after(starts("nope") ? "nope" : "no");
        for (const char* ok : {"problem", "worries", "worry", "doubt", "idea", "matter", "need"}) {
            if (rest.find(ok) != std::string::npos && rest.find(ok) < 12) return false;
        }
        out = Gesture::Shake;
        return true;
    }
    for (const char* w : {"yes", "yeah", "yep", "yup", "sure", "absolutely", "definitely", "correct", "certo", "esatto"}) {
        if (starts(w)) { out = Gesture::Nod; return true; }
    }
    if (t.compare(0, 3, "s\xC3\xAC") == 0) { out = Gesture::Nod; return true; }
    for (const char* w : {"maybe", "perhaps", "possibly", "forse", "kind of", "sort of", "not sure", "i'm not sure", "i am not sure"}) {
        if (starts(w)) { out = Gesture::Meh; return true; }
    }
    return false;
}

}  // namespace stackchan::motion

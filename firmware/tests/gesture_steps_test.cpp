/*
 * SPDX-FileCopyrightText: 2026 StackChan Upgrades contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include <cstdlib>
#include <iostream>
#include <string_view>
#include <stackchan/motion/gesture_steps.h>

namespace {

using namespace stackchan::motion;

void fail(const char* label)
{
    std::cerr << "FAIL: " << label << '\n';
    std::exit(1);
}

void expect(bool ok, const char* label)
{
    if (!ok) fail(label);
}

// Servo limits from hal_servo.cpp (angle units are 0.1 degree).
constexpr int kYawMin = -1280, kYawMax = 1280, kPitchMin = 30, kPitchMax = 870;

void testAllGesturesStayInServoLimits()
{
    for (auto g : {Gesture::Nod, Gesture::Shake, Gesture::Think, Gesture::Surprise, Gesture::Meh}) {
        auto steps = gestureSteps(g);
        expect(!steps.empty(), "gesture has steps");
        for (auto& s : steps) {
            expect(s.yaw >= kYawMin && s.yaw <= kYawMax, "yaw in limits");
            expect(s.pitch >= kPitchMin && s.pitch <= kPitchMax, "pitch in limits");
            expect(s.speed >= 60 && s.speed <= 400, "speed is gentle (<= 400)");
            expect(s.holdMs > 0 && s.holdMs <= 3000, "hold sane");
            expect(std::abs(s.yaw - kRestYaw) <= 200 && std::abs(s.pitch - kRestPitch) <= 180, "movement is small");
        }
    }
}

void testNodMovesPitchOnly()
{
    auto steps = gestureSteps(Gesture::Nod);
    expect(steps.size() >= 4, "nod has at least two dips");
    int pitchMin = steps[0].pitch, pitchMax = steps[0].pitch;
    for (auto& s : steps) {
        expect(s.yaw == steps[0].yaw, "nod keeps yaw");
        if (s.pitch < pitchMin) pitchMin = s.pitch;
        if (s.pitch > pitchMax) pitchMax = s.pitch;
    }
    expect(pitchMax - pitchMin >= 40, "nod is visible (>= 4 degrees)");
}

void testShakeMovesYawBothWaysAroundCentre()
{
    auto steps = gestureSteps(Gesture::Shake);
    bool left = false, right = false;
    for (auto& s : steps) {
        expect(s.pitch == steps[0].pitch, "shake keeps pitch");
        if (s.yaw < -80) left = true;
        if (s.yaw > 80) right = true;
    }
    expect(left && right, "shake goes both ways");
}

void testThinkLooksUpAndLeft()
{
    auto steps = gestureSteps(Gesture::Think);
    // Robot's left is negative yaw, up is higher pitch (see set_head_angles tool).
    expect(steps.front().yaw < -80, "think looks left");
    expect(steps.front().pitch > kRestPitch + 80, "think looks up");
}

void testEveryGestureEndsAtRest()
{
    for (auto g : {Gesture::Nod, Gesture::Shake, Gesture::Think, Gesture::Surprise}) {
        auto steps = gestureSteps(g);
        // Think and Surprise hold their pose; the modifier returns home. Others return themselves.
        if (g == Gesture::Nod || g == Gesture::Shake) {
            expect(steps.back().yaw == kRestYaw && steps.back().pitch == kRestPitch, "ends at rest");
        }
    }
}

void testTotalDuration()
{
    expect(gestureDurationMs(Gesture::Nod) > 0, "duration positive");
    expect(gestureDurationMs(Gesture::Nod) < 4000, "nod is short");
}

void testParseName()
{
    Gesture g;
    expect(parseGesture("nod", g) && g == Gesture::Nod, "parse nod");
    expect(parseGesture("SHAKE", g) && g == Gesture::Shake, "parse is case-insensitive");
    expect(parseGesture("thinking", g) && g == Gesture::Think, "thinking alias");
    expect(parseGesture("Meh", g) && g == Gesture::Meh, "parse meh");
    expect(parseGesture("shrug", g) && g == Gesture::Meh, "shrug alias");
    expect(parseGesture("surprised", g) && g == Gesture::Surprise, "surprised alias");
    expect(!parseGesture("dance", g), "unknown refused");
    expect(!parseGesture("", g), "empty refused");
}

void testEmotionMapping()
{
    Gesture g;
    expect(gestureForEmotion("thinking", g) && g == Gesture::Think, "thinking emotion");
    expect(gestureForEmotion("surprised", g) && g == Gesture::Surprise, "surprised emotion");
    expect(gestureForEmotion("happy", g) && g == Gesture::Nod, "happy nods");
    expect(gestureForEmotion("angry", g) && g == Gesture::Shake, "angry shakes");
    expect(!gestureForEmotion("neutral", g), "neutral has no gesture");
    expect(!gestureForEmotion("sleepy", g), "sleepy has no gesture");
}

void testReplyMapping()
{
    Gesture g;
    expect(gestureForReply("Yes, it is.", g) && g == Gesture::Nod, "yes nods");
    expect(gestureForReply("  \"Yeah sure", g) && g == Gesture::Nod, "yeah after quote nods");
    expect(gestureForReply("No, it is not.", g) && g == Gesture::Shake, "no shakes");
    expect(gestureForReply("Nope.", g) && g == Gesture::Shake, "nope shakes");
    expect(!gestureForReply("No problem, happy to help", g), "no problem is not no");
    expect(!gestureForReply("Nobody knows", g), "nobody is not no");
    expect(!gestureForReply("Yesterday it rained", g), "yesterday is not yes");
    expect(gestureForReply("Maybe tomorrow.", g) && g == Gesture::Meh, "maybe shrugs");
    expect(gestureForReply("I'm not sure about that", g) && g == Gesture::Meh, "not sure shrugs");
    expect(gestureForReply("S\xC3\xAC, certo", g) && g == Gesture::Nod, "si nods");
    expect(!gestureForReply("The weather is fine", g), "plain text has no gesture");
    expect(!gestureForReply("", g), "empty has no gesture");
}

}  // namespace

int main()
{
    testAllGesturesStayInServoLimits();
    testNodMovesPitchOnly();
    testShakeMovesYawBothWaysAroundCentre();
    testThinkLooksUpAndLeft();
    testEveryGestureEndsAtRest();
    testTotalDuration();
    testParseName();
    testEmotionMapping();
    testReplyMapping();
    std::cout << "gesture_steps_test passed\n";
    return 0;
}

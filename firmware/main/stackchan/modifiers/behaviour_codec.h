// Saves the standby tuning, auto-dim, quiet and barge-in options as one short string in NVS. Pure, so the host tests cover it.
// Format: "1;<enabled>;<pace*100>;<look>;<drift>;<glance>;<home>;<lookAround>;<gesture>;<face>;<autoDim>
//          [;<nightDim>[;<quiet>[;<quietSecs>[;<bargeIn>[;<bargeGapMs>[;<faceTracking>[;<aec>;<micSpeakDb>;<micSilentDb>[;<faceHzTenths>[;<waveInteract>[;<idleSnapshot>[;<speed>;<accel> x5 modes: idle talk face object search]]]]]]]]]]]"
//          (later fields are optional: older strings load)
#pragma once
#include "idle_params.h"
#include <stackchan/motion/motion_modes.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace stackchan {

struct Behaviour {
    IdleParams idle;
    bool autoDim = true;
    bool nightDim = true;  // dim the screen between 21:00 and 07:00
    bool quiet = false;    // no-talking mode after a spell without interaction
    int quietSecs = 120;   // that spell: 10 s to 1 h
    bool bargeIn = false;  // the user may talk over the robot (needs a quiet room or headphones: no echo cancel)
    int bargeGapMs = 2000; // barge-in stays deaf this long after the robot starts to speak: 0 to 10 s
    bool faceTracking = true;  // camera + face tracking; off frees the camera, detector and RAM
    bool aec = true;       // device echo cancel; off = half duplex (auto stop)
    int micSpeakDb = 14;   // mic gain while the robot speaks (D-051; 14 by user choice, D-054)
    int micSilentDb = 33;  // mic gain otherwise (D-079)
    int faceHzTenths = 10; // target face analysis rate in 0.1 Hz (5..50 -> 0.5..5.0 Hz; default 1.0 Hz)
    bool waveInteract = false;  // hand wave triggers interaction/agent notify; off = motion/curiosity only
    bool idleSnapshot = false;  // every 30 s idle: photo to the brain, a remark within 10 s opens speech (D-087)
    bool glanceKeep = true;     // idle-snapshot talk keeps tracking on for 10 s (D-108)
    motion::ModeLimit limits[motion::kModeCount] = {motion::kDefaultLimits[0], motion::kDefaultLimits[1],
                                                    motion::kDefaultLimits[2], motion::kDefaultLimits[3],
                                                    motion::kDefaultLimits[4]};  // per-mode servo limits (D-105)
};

constexpr int kQuietSecsMin = 10, kQuietSecsMax = 3600, kBargeGapMax = 10000;
constexpr int kMicGainMax = 37;  // ES7210: 0 to 37.5 dB
constexpr int kFaceHzTenthsMin = 5, kFaceHzTenthsMax = 50, kFaceHzTenthsDefault = 10;  // 0.5 to 5.0 Hz, default 1.0 Hz

inline int clampInt(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

inline std::string encodeBehaviour(const Behaviour& b)
{
    char s[340];
    snprintf(s, sizeof s, "1;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d", b.idle.enabled ? 1 : 0,
             (int)(b.idle.pace * 100.0f + 0.5f), b.idle.look, b.idle.drift, b.idle.glance, b.idle.home,
             b.idle.lookAround, b.idle.gesture, b.idle.face, b.autoDim ? 1 : 0, b.nightDim ? 1 : 0, b.quiet ? 1 : 0,
             b.quietSecs, b.bargeIn ? 1 : 0, b.bargeGapMs, b.faceTracking ? 1 : 0, b.aec ? 1 : 0, b.micSpeakDb,
             b.micSilentDb, clampInt(b.faceHzTenths, kFaceHzTenthsMin, kFaceHzTenthsMax), b.waveInteract ? 1 : 0, b.idleSnapshot ? 1 : 0);
    std::string out = s;
    for (const auto& l : b.limits) out += ";" + std::to_string(l.speed) + ";" + std::to_string(l.accel);
    out += b.glanceKeep ? ";1" : ";0";
    return out;
}

// A bad or foreign string gives the defaults, never a half-read mix.
inline Behaviour decodeBehaviour(const std::string& s)
{
    std::vector<int> f;
    size_t pos = 0;
    while (pos <= s.size()) {
        size_t end = s.find(';', pos);
        if (end == std::string::npos) end = s.size();
        std::string t = s.substr(pos, end - pos);
        char* e       = nullptr;
        long v        = strtol(t.c_str(), &e, 10);
        if (t.empty() || *e != '\0') return Behaviour{};
        f.push_back((int)v);
        pos = end + 1;
    }
    if (f.size() < 11 || f.size() > 34 || (f.size() > 23 && f.size() < 33) || f[0] != 1) return Behaviour{};
    auto at = [&](size_t i, int dflt) { return i < f.size() ? f[i] : dflt; };
    Behaviour b;
    b.idle.enabled    = f[1] != 0;
    b.idle.pace       = clampPace(f[2] / 100.0f);
    b.idle.look       = clampWeight(f[3]);
    b.idle.drift      = clampWeight(f[4]);
    b.idle.glance     = clampWeight(f[5]);
    b.idle.home       = clampWeight(f[6]);
    b.idle.lookAround = clampWeight(f[7]);
    b.idle.gesture    = clampWeight(f[8]);
    b.idle.face       = clampWeight(f[9]);
    b.autoDim         = f[10] != 0;
    b.nightDim        = at(11, 1) != 0;
    b.quiet           = at(12, 0) != 0;
    b.quietSecs       = clampInt(at(13, 120), kQuietSecsMin, kQuietSecsMax);
    b.bargeIn         = at(14, 0) != 0;
    b.bargeGapMs      = clampInt(at(15, 2000), 0, kBargeGapMax);
    b.faceTracking    = at(16, 1) != 0;
    b.aec             = at(17, 1) != 0;
    b.micSpeakDb      = clampInt(at(18, 14), 0, kMicGainMax);
    b.micSilentDb     = clampInt(at(19, 33), 0, kMicGainMax);
    b.faceHzTenths    = clampInt(at(20, kFaceHzTenthsDefault), kFaceHzTenthsMin, kFaceHzTenthsMax);
    b.waveInteract    = at(21, 0) != 0;
    b.idleSnapshot    = at(22, 0) != 0;
    for (int i = 0; i < motion::kModeCount; ++i) {
        b.limits[i].speed = clampInt(at(23 + 2 * i, motion::kDefaultLimits[i].speed), motion::kSpeedMin, motion::kSpeedMax);
        b.limits[i].accel = clampInt(at(24 + 2 * i, motion::kDefaultLimits[i].accel), motion::kAccelMin, motion::kAccelMax);
    }
    b.glanceKeep = at(33, 1) != 0;
    return b;
}

}  // namespace stackchan

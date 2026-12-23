/*
 * Global servo limits (D-056). Units: 0.1 deg. Every write to a servo passes a RateLimiter
 * with these values, whatever asked for the move: spring, gesture, tracking, scan, M5 app.
 */
#pragma once
#include <cmath>

namespace stackchan::motion {

inline constexpr float kServoMaxSpeed = 350.f;  // 35 deg/s
inline constexpr float kServoMaxAccel = 350.f;  // 35 deg/s^2: one second to top speed

inline constexpr float kWallBrake = 6000.f;  // 600 deg/s^2: braking allowed to stay inside the angle limits

struct RateLimiter {
    float pos = 0, vel = 0;

    void reset(float p)
    {
        pos = p;
        vel = 0;
    }

    bool settled(float target) const { return vel == 0.f && std::fabs(target - pos) < 0.5f; }

    // Follow target; speed and speed change capped, brakes in time so it never overshoots.
    void step(float target, float dt, float vmax = kServoMaxSpeed, float amax = kServoMaxAccel)
    {
        float err = target - pos;
        if (std::fabs(err) < 0.5f && std::fabs(vel) <= amax * dt) {
            pos = target;
            vel = 0;
            return;
        }
        // distance left after this step's travel: brake one step early, discrete time
        float left = std::fmax(0.f, std::fabs(err) - std::fabs(vel) * dt);
        float want = std::fmin(vmax, std::sqrt(2.f * amax * left));
        want       = err < 0 ? -want : want;
        float dv = want - vel, lim = amax * dt;
        vel += dv > lim ? lim : (dv < -lim ? -lim : dv);
        float next = pos + vel * dt;
        // crossing the target: land on it if slow enough to stop there, else keep braking
        if ((target - pos) * (target - next) <= 0 && std::fabs(vel) <= lim) {
            pos = target;
            vel = 0;
            return;
        }
        pos = next;
    }

    // D-113: step, but never leave [lo, hi]. A mode change can cut the brake rate mid-move; near
    // a limit the speed is then capped to what kWallBrake can stop, and the position is clamped.
    void stepWithin(float target, float dt, float vmax, float amax, float lo, float hi)
    {
        step(target, dt, vmax, amax);
        if (vel != 0.f) {
            const float room = vel > 0 ? hi - pos : pos - lo;
            const float cap  = room > 0 ? std::sqrt(2.f * kWallBrake * room) : 0.f;
            if (std::fabs(vel) > cap) vel = vel > 0 ? cap : -cap;
        }
        if (pos > hi) { pos = hi; if (vel > 0) vel = 0; }
        if (pos < lo) { pos = lo; if (vel < 0) vel = 0; }
    }
};

}  // namespace stackchan::motion

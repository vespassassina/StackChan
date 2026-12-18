// Close-object curiosity (converging eyes + inspect tilt) and too-close micro-recoil on LTR-553.
// Pure logic, host-testable.
#pragma once
#include <cstdint>

namespace stackchan::sensors {

constexpr uint32_t kProxInspectMs        = 300;   // sustained near before converging eyes & inspecting (D-084)
constexpr uint32_t kProxReleaseMs        = 400;   // far this long before releasing inspect
constexpr int      kProxRecoilRaw        = 350;   // super close behind CoreS3 glass -> quick micro-recoil (D-084)
constexpr uint32_t kProxRecoilCooldownMs = 4000;

enum class ProxReaction : uint8_t { None, InspectStart, InspectEnd, Recoil };

class ProxCuriosity {
public:
    ProxReaction step(uint32_t nowMs, bool idle, bool near, int raw)
    {
        if (!idle) {
            _nearSince = 0;
            _farSince  = 0;
            if (_inspecting) { _inspecting = false; return ProxReaction::InspectEnd; }
            return ProxReaction::None;
        }
        if (raw >= kProxRecoilRaw && (_lastRecoilMs == 0 || nowMs - _lastRecoilMs >= kProxRecoilCooldownMs)) {
            _lastRecoilMs = nowMs;
            return ProxReaction::Recoil;
        }
        if (near) {
            _farSince = 0;
            if (!_inspecting) {
                if (_nearSince == 0) _nearSince = nowMs;
                if (nowMs - _nearSince >= kProxInspectMs) {
                    _inspecting = true;
                    return ProxReaction::InspectStart;
                }
            }
        } else {
            _nearSince = 0;
            if (_inspecting) {
                if (_farSince == 0) _farSince = nowMs;
                if (nowMs - _farSince >= kProxReleaseMs) {
                    _inspecting = false;
                    _farSince   = 0;
                    return ProxReaction::InspectEnd;
                }
            }
        }
        return ProxReaction::None;
    }

    bool inspecting() const { return _inspecting; }

private:
    bool     _inspecting   = false;
    uint32_t _nearSince    = 0;
    uint32_t _farSince     = 0;
    uint32_t _lastRecoilMs = 0;
};

}  // namespace stackchan::sensors

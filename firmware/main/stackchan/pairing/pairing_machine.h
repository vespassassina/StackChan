// Pairing state machine. Pure: time is passed in (seconds), I/O is done by the
// caller, who asks next() what to do and reports the result back.
#pragma once
#include <string>
#include "pairing_client.h"

namespace stackchan::pairing {

enum class Phase { Idle, Announcing, Waiting, Paired, Failed };
enum class Action { None, Announce, Poll };
enum class Failure { None, Expired, Busy, Unreachable };

class Machine {
public:
    Phase phase() const { return phase_; }
    Failure failure() const { return failure_; }
    const std::string& code() const { return code_; }
    const std::string& key() const { return key_; }
    const std::string& device() const { return device_; }
    const std::string& token() const { return token_; }

    void start(long now)
    {
        *this = Machine();
        phase_ = Phase::Announcing;
        nextAt_ = now;
    }
    void cancel() { *this = Machine(); }

    Action next(long now)
    {
        if (phase_ == Phase::Announcing) return now >= nextAt_ ? Action::Announce : Action::None;
        if (phase_ != Phase::Waiting) return Action::None;
        if (now >= deadline_) {  // our own copy of the brain's expiry
            restart(now);
            return phase_ == Phase::Announcing ? Action::Announce : Action::None;
        }
        return now >= nextAt_ ? Action::Poll : Action::None;
    }

    void onAnnounce(const Announce& a, long now)
    {
        if (phase_ != Phase::Announcing) return;
        switch (a.kind) {
            case AnnounceKind::Ok:
                code_ = a.code; key_ = a.key; pollEvery_ = a.pollEvery;
                deadline_ = now + a.expiresIn;
                nextAt_ = now + a.pollEvery;
                announceErrors_ = 0; busy_ = 0; pollErrors_ = 0;
                phase_ = Phase::Waiting;
                break;
            case AnnounceKind::Busy:
                if (++busy_ >= kMaxBusy) fail(Failure::Busy);
                else nextAt_ = now + 10;
                break;
            case AnnounceKind::Error:
                if (++announceErrors_ >= kMaxAnnounceErrors) fail(Failure::Unreachable);
                else nextAt_ = now + 3;
                break;
        }
    }

    void onPoll(const Poll& p, long now)
    {
        if (phase_ != Phase::Waiting) return;
        switch (p.kind) {
            case PollKind::Waiting:
                pollErrors_ = 0; nextAt_ = now + pollEvery_;
                break;
            case PollKind::Ready:
                device_ = p.device; token_ = p.token;
                phase_ = Phase::Paired;
                break;
            case PollKind::Gone:
                restart(now);
                break;
            case PollKind::Error:
                if (++pollErrors_ >= kMaxPollErrors) fail(Failure::Unreachable);
                else nextAt_ = now + pollEvery_;
                break;
        }
    }

private:
    static constexpr int kMaxRestarts = 3, kMaxBusy = 6, kMaxAnnounceErrors = 3, kMaxPollErrors = 10;

    void fail(Failure f) { phase_ = Phase::Failed; failure_ = f; }
    // The code went away (expired, collected, wrong key): ask for a new one.
    void restart(long now)
    {
        if (++restarts_ > kMaxRestarts) { fail(Failure::Expired); return; }
        code_.clear(); key_.clear();
        phase_ = Phase::Announcing;
        nextAt_ = now;
    }

    Phase phase_ = Phase::Idle;
    Failure failure_ = Failure::None;
    std::string code_, key_, device_, token_;
    long nextAt_ = 0, deadline_ = 0;
    int pollEvery_ = 3, restarts_ = 0, busy_ = 0, announceErrors_ = 0, pollErrors_ = 0;
};

}  // namespace stackchan::pairing

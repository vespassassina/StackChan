#include <cstdlib>
#include <iostream>
#include <stackchan/pairing/pairing_machine.h>

using namespace stackchan::pairing;
static void expect(bool ok, const char* l) { if (!ok) { std::cerr << "FAIL: " << l << '\n'; std::exit(1); } }
static Announce okA(int exp = 600, int ev = 3) { Announce a; a.kind = AnnounceKind::Ok; a.code = "123456"; a.key = "k"; a.expiresIn = exp; a.pollEvery = ev; return a; }
static Poll pk(PollKind k) { Poll p; p.kind = k; return p; }

int main()
{
    Machine m;
    expect(m.phase() == Phase::Idle && m.next(0) == Action::None, "idle does nothing");
    m.start(100);
    expect(m.phase() == Phase::Announcing && m.next(100) == Action::Announce, "start asks to announce");
    m.onAnnounce(okA(), 100);
    expect(m.phase() == Phase::Waiting && m.code() == "123456" && m.key() == "k", "waiting with code");
    expect(m.next(101) == Action::None && m.next(103) == Action::Poll, "poll after poll_every");
    m.onPoll(pk(PollKind::Waiting), 103);
    expect(m.next(104) == Action::None && m.next(106) == Action::Poll, "next poll later");
    Poll ready = pk(PollKind::Ready); ready.device = "kitchen"; ready.token = "tok";
    m.onPoll(ready, 106);
    expect(m.phase() == Phase::Paired && m.device() == "kitchen" && m.token() == "tok" && m.next(200) == Action::None, "paired");
    m.start(300);
    expect(m.phase() == Phase::Announcing && m.token().empty(), "start again clears");

    // gone: back to announce, then fail after the cap
    for (int round = 0; round < 3; ++round) {
        m.start(0); m.onAnnounce(okA(), 0);
        for (int i = 0; i < 3; ++i) {
            expect(m.phase() == Phase::Waiting, "waiting before gone");
            m.onPoll(pk(PollKind::Gone), 3);
            expect(m.phase() == Phase::Announcing && m.next(3) == Action::Announce, "gone restarts announce");
            m.onAnnounce(okA(), 3);
        }
        m.onPoll(pk(PollKind::Gone), 3);
        expect(m.phase() == Phase::Failed && m.failure() == Failure::Expired, "gives up after repeated gone");
    }

    // local expiry acts like gone
    m.start(0); m.onAnnounce(okA(10, 3), 0);
    expect(m.next(10) == Action::Announce && m.phase() == Phase::Announcing, "local deadline restarts");

    // busy: retry later, then fail
    m.start(0);
    for (int i = 0; i < 6; ++i) { Announce b; b.kind = AnnounceKind::Busy; m.onAnnounce(b, 0); }
    expect(m.phase() == Phase::Failed && m.failure() == Failure::Busy, "busy fails");
    m.start(0);
    Announce b; b.kind = AnnounceKind::Busy; m.onAnnounce(b, 0);
    expect(m.phase() == Phase::Announcing && m.next(5) == Action::None && m.next(10) == Action::Announce, "busy waits 10 s");

    // unreachable
    m.start(0);
    Announce e; e.kind = AnnounceKind::Error;
    m.onAnnounce(e, 0); m.onAnnounce(e, 3);
    expect(m.phase() == Phase::Announcing, "two errors still trying");
    m.onAnnounce(e, 6);
    expect(m.phase() == Phase::Failed && m.failure() == Failure::Unreachable, "three errors fail");
    m.start(0); m.onAnnounce(okA(), 0);
    for (int i = 0; i < 9; ++i) m.onPoll(pk(PollKind::Error), 3 * (i + 1));
    expect(m.phase() == Phase::Waiting, "nine poll errors tolerated");
    m.onPoll(pk(PollKind::Waiting), 40);
    for (int i = 0; i < 9; ++i) m.onPoll(pk(PollKind::Error), 50 + i);
    expect(m.phase() == Phase::Waiting, "a good poll resets the error count");
    m.onPoll(pk(PollKind::Error), 60);
    expect(m.phase() == Phase::Failed && m.failure() == Failure::Unreachable, "ten in a row fail");

    // cancel and misuse
    m.start(0); m.onAnnounce(okA(), 0); m.cancel();
    expect(m.phase() == Phase::Idle && m.code().empty() && m.next(100) == Action::None, "cancel clears");
    m.onPoll(ready, 1);
    expect(m.phase() == Phase::Idle, "late reply after cancel is ignored");
    std::cout << "ok\n";
}

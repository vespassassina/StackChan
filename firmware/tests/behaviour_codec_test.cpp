#include <cstdlib>
#include <iostream>
#include <stackchan/modifiers/behaviour_codec.h>

using namespace stackchan;
static void expect(bool ok, const char* l) { if (!ok) { std::cerr << "FAIL: " << l << '\n'; std::exit(1); } }

int main()
{
    Behaviour b;
    b.idle.enabled = false;
    b.idle.pace    = 2.5f;
    b.idle.look    = 7;
    b.idle.face    = 0;
    b.autoDim      = false;
    b.nightDim     = false;
    auto r = decodeBehaviour(encodeBehaviour(b));
    expect(!r.idle.enabled && r.idle.pace == 2.5f && r.idle.look == 7 && r.idle.face == 0 && !r.autoDim && !r.nightDim, "round trip");
    expect(r.idle.drift == b.idle.drift && r.idle.lookAround == b.idle.lookAround, "untouched weights survive");

    for (const char* bad : {"", "garbage", "2;1;100;1;1;1;1;1;1;1;1", "1;1;100;1;1;1", "1;1;100;1;1;1;1;1;1;1;1;extra"}) {
        auto d = decodeBehaviour(bad);
        expect(d.idle.enabled && d.idle.pace == 1.0f && d.autoDim && d.idle.look == 34, "bad string gives defaults");
    }
    auto c = decodeBehaviour("1;1;99999;500;-4;1;1;1;1;1;1");
    expect(c.idle.pace == kPaceMax && c.idle.look == 100 && c.idle.drift == 0, "out-of-range values clamp");
    // A string saved before the night option existed still loads, night dim on.
    auto o = decodeBehaviour("1;1;100;34;34;34;34;34;34;34;0");
    expect(!o.autoDim && o.nightDim, "old 11-field string keeps night dim on");
    expect(decodeBehaviour(encodeBehaviour(Behaviour{})).nightDim, "default night dim on");
    // The quiet option round-trips; strings from before it existed load with it off.
    b.quiet = true;
    expect(decodeBehaviour(encodeBehaviour(b)).quiet, "quiet round trip");
    expect(!decodeBehaviour(encodeBehaviour(Behaviour{})).quiet, "quiet off by default");
    auto q12 = decodeBehaviour("1;1;100;34;34;34;34;34;34;34;1;0");
    expect(!q12.quiet && !q12.nightDim, "12-field string: quiet off");
    // Quiet timeout and barge-in round-trip, clamp, and default for older strings.
    b.quietSecs = 300; b.bargeIn = true; b.bargeGapMs = 3500;
    auto rb = decodeBehaviour(encodeBehaviour(b));
    expect(rb.quietSecs == 300 && rb.bargeIn && rb.bargeGapMs == 3500, "barge-in and quiet timeout round trip");
    auto old13 = decodeBehaviour("1;1;100;34;34;34;34;34;34;34;1;1;1");
    expect(old13.quiet && old13.quietSecs == 120 && !old13.bargeIn && old13.bargeGapMs == 2000, "13-field string: defaults for new");
    auto big = decodeBehaviour("1;1;100;34;34;34;34;34;34;34;1;1;1;99999;1;99999");
    expect(big.quietSecs == 3600 && big.bargeGapMs == 10000, "timeouts clamp high");
    auto low = decodeBehaviour("1;1;100;34;34;34;34;34;34;34;1;1;1;1;1;-5");
    expect(low.quietSecs == 10 && low.bargeGapMs == 0, "timeouts clamp low");
    expect(decodeBehaviour("1;1;100;34;34;34;34;34;34;34;1;1;1;120;1;2000;0").faceTracking == false, "17th field: face tracking off");
    expect(decodeBehaviour("1;1;100;34;34;34;34;34;34;34;1;1;1;120;1;2000").faceTracking, "16 fields: face tracking defaults on");
    // Audio: AEC and the two mic gains round-trip, clamp to the ES7210 range, default for older strings.
    auto a17 = decodeBehaviour("1;1;100;34;34;34;34;34;34;34;1;1;1;120;1;2000;1");
    expect(a17.aec && a17.micSpeakDb == 14 && a17.micSilentDb == 33 && a17.faceHzTenths == kFaceHzTenthsDefault, "17 fields: audio and face rate defaults");
    b.aec = false; b.micSpeakDb = 9; b.micSilentDb = 30; b.faceHzTenths = 25;
    auto ra = decodeBehaviour(encodeBehaviour(b));
    expect(!ra.aec && ra.micSpeakDb == 9 && ra.micSilentDb == 30 && ra.faceHzTenths == 25, "audio and face rate round trip");
    auto ca = decodeBehaviour("1;1;100;34;34;34;34;34;34;34;1;1;1;120;1;2000;1;1;99;-3;999");
    expect(ca.micSpeakDb == kMicGainMax && ca.micSilentDb == 0 && ca.faceHzTenths == kFaceHzTenthsMax, "mic gains and face rate clamp high");
    auto cf = decodeBehaviour("1;1;100;34;34;34;34;34;34;34;1;1;1;120;1;2000;1;1;12;25;1");
    expect(cf.faceHzTenths == kFaceHzTenthsMin, "face rate clamps low to 0.5 Hz");
    auto old20 = decodeBehaviour("1;1;100;34;34;34;34;34;34;34;1;1;1;120;1;2000;1;1;12;25");
    expect(old20.faceHzTenths == kFaceHzTenthsDefault && !old20.waveInteract, "20 fields: face rate 1.0 Hz, wave interact off");
    b.waveInteract = true;
    expect(decodeBehaviour(encodeBehaviour(b)).waveInteract, "waveInteract round trip");
    expect(decodeBehaviour(encodeBehaviour(b)).glanceKeep, "glanceKeep defaults on");
    { Behaviour g; g.glanceKeep = false; expect(!decodeBehaviour(encodeBehaviour(g)).glanceKeep, "glanceKeep off round trip"); }
    { std::string old = encodeBehaviour(b); old = old.substr(0, old.rfind(';')); expect(decodeBehaviour(old).glanceKeep, "33 fields (pre D-108): glanceKeep on"); }
    expect(!decodeBehaviour(encodeBehaviour(b)).idleSnapshot, "idleSnapshot defaults off");
    b.idleSnapshot = true;
    expect(decodeBehaviour(encodeBehaviour(b)).idleSnapshot, "idleSnapshot round trip");
    {
        Behaviour old = b;
        old.idleSnapshot = false;
        std::string s22 = encodeBehaviour(old);
        size_t cut = 0;
        for (int k = 0; k < 22; ++k) cut = s22.find(';', cut) + 1;
        s22 = s22.substr(0, cut - 1);  // first 22 fields: no idleSnapshot, no limits
        expect(!decodeBehaviour(s22).idleSnapshot && decodeBehaviour(s22).waveInteract, "22 fields: idle snapshot off, rest kept");
    }
    expect(decodeBehaviour("1;1;100;34;34;34;34;34;34;34;1;1;1;120;1;2000;1;1;12;25;10;1;0;7").bargeGapMs == 2000 && !decodeBehaviour("1;1;100;34;34;34;34;34;34;34;1;1;1;120;1;2000;1;1;12;25;10;1;0;7").bargeIn, "24 fields = foreign, defaults");
    b.faceTracking = false;
    expect(!decodeBehaviour(encodeBehaviour(b)).faceTracking, "face tracking round trip");
    // Per-mode motion limits (D-105): priority, defaults, round trip, clamp, old strings.
    using namespace stackchan::motion;
    expect(deriveMode(true, true, true, true) == Mode::Object, "object beats all");
    expect(deriveMode(false, true, true, true) == Mode::Face, "face beats talk");
    expect(deriveMode(false, false, true, true) == Mode::Talk, "talk beats search");
    expect(deriveMode(false, false, false, true) == Mode::Search, "search beats idle");
    expect(deriveMode(false, false, false, false) == Mode::Idle, "idle");
    Behaviour ml;
    ml.limits[2] = {90, 400};
    ml.limits[3] = {99999, 1};
    auto rl = decodeBehaviour(encodeBehaviour(ml));
    expect(rl.limits[2].speed == 90 && rl.limits[2].accel == 400, "limits round trip");
    expect(rl.limits[3].speed == kSpeedMax && rl.limits[3].accel == kAccelMin, "limits clamp");
    auto ol = decodeBehaviour("1;1;100;34;34;34;34;34;34;34;1;1;1;120;1;2000");
    expect(ol.limits[2].speed == kDefaultLimits[2].speed && ol.limits[3].accel == kDefaultLimits[3].accel, "old string: default limits");
    std::cout << "ok\n";
}

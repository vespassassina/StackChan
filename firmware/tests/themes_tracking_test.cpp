#include <stackchan/cards/themes.h>
#include <stackchan/tracking/doa.h>
#include <stackchan/tracking/face_pid.h>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace stackchan;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL: %s (line %d)\n", #c, __LINE__); return 1; } } while (0)

int main()
{
    // --- themes (U5)
    CHECK(cards::themeCount() >= 4);
    CHECK(cards::themeByName("default") != nullptr);
    CHECK(cards::themeByName("MIDNIGHT") != nullptr);  // case-insensitive
    CHECK(cards::themeByName("nope") == nullptr);
    CHECK(std::strcmp(cards::nextThemeName("default"), cards::themeAt(1)->name) == 0);
    CHECK(std::strcmp(cards::nextThemeName(cards::themeAt(cards::themeCount() - 1)->name), "default") == 0);
    CHECK(std::strcmp(cards::nextThemeName("garbage"), "default") == 0);
    for (size_t i = 0; i < cards::themeCount(); ++i)  // eyes must contrast with the background
        CHECK(cards::themeAt(i)->primary != cards::themeAt(i)->secondary);

    // --- direction of arrival (U6): two mics 0.06 m apart
    const float d = 0.06f;
    CHECK(std::fabs(tracking::doaDegrees(0.0f, d)) < 0.01f);
    float delay = d / 343.0f * std::sin(30.0f * 3.14159265f / 180.0f);
    CHECK(std::fabs(tracking::doaDegrees(delay, d) - 30.0f) < 0.5f);
    CHECK(std::fabs(tracking::doaDegrees(-delay, d) + 30.0f) < 0.5f);
    CHECK(std::fabs(tracking::doaDegrees(1.0f, d) - 90.0f) < 0.01f);   // impossible delay clamps
    CHECK(std::fabs(tracking::doaDegrees(-1.0f, d) + 90.0f) < 0.01f);
    CHECK(tracking::doaDegrees(0.001f, 0.0f) == 0.0f);                 // bad spacing: no turn

    // delay from two signals
    float a[64] = {}, b[64] = {};
    a[20] = 1.0f; b[23] = 1.0f;  // b lags a by 3 samples
    CHECK(tracking::bestLagSamples(a, b, 64, 8) == 3);
    CHECK(tracking::bestLagSamples(b, a, 64, 8) == -3);

    // --- face tracker (U7): errors in -1..1 image coordinates
    tracking::FaceTracker t;
    auto o = t.update(0.0f, 0.0f, true, 20);
    CHECK(std::fabs(o.yawDelta) < 1e-6f && std::fabs(o.pitchDelta) < 1e-6f);   // centred: hold
    o = t.update(0.5f, 0.0f, true, 20);
    CHECK(o.yawDelta != 0.0f);
    CHECK(std::fabs(o.yawDelta) <= tracking::kMaxStepUnits);                  // bounded step
    tracking::FaceTracker tb;
    auto ob = tb.update(0.8f, 0.0f, true, 20);
    CHECK(std::fabs(ob.yawDelta) > 120.0f && std::fabs(ob.yawDelta) <= tracking::kMaxStepUnits);  // stronger turn near border
    tracking::FaceTracker t2;
    auto o1 = t2.update(0.5f, 0.0f, true, 20);
    auto o2 = t.update(-0.5f, 0.0f, true, 20);
    CHECK(o1.yawDelta * o2.yawDelta < 0);                                      // opposite sides turn opposite
    tracking::FaceTracker t3;
    o = t3.update(0.03f, 0.03f, true, 20);
    CHECK(o.yawDelta == 0.0f && o.pitchDelta == 0.0f);                         // dead zone, no jitter
    tracking::FaceTracker t4;
    for (int i = 0; i < 100; ++i) o = t4.update(0.8f, 0.0f, false, 20);        // lost face
    CHECK(o.yawDelta == 0.0f && o.lost);
    t4.update(0.8f, 0.0f, true, 20);
    CHECK(!t4.update(0.8f, 0.0f, true, 20).lost);

    std::puts("themes_tracking_test ok");
    return 0;
}

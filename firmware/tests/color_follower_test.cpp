#include "stackchan/tracking/color_follower.h"
#include <cstdio>
#include <cstring>

using namespace stackchan::tracking;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static void fill(uint8_t g[kCgN * 3], uint8_t r, uint8_t gr, uint8_t b)
{
    for (int i = 0; i < kCgN; i++) { g[i * 3] = r; g[i * 3 + 1] = gr; g[i * 3 + 2] = b; }
}
// Red blob (side cells, default 8) with top-left cell (cx, cy).
static void blob(uint8_t g[kCgN * 3], int cx, int cy, int side = 8)
{
    for (int y = cy; y < cy + side; y++)
        for (int x = cx; x < cx + side; x++) {
            if (x < 0 || x >= kCgW || y < 0 || y >= kCgH) continue;
            uint8_t* p = g + (y * kCgW + x) * 3;
            p[0] = 200; p[1] = 50; p[2] = 50;
        }
}
static float cellToNorm(int c, int n) { return ((c + 0.5f) / n) * 2.0f - 1.0f; }

constexpr int64_t kMs = 1000;

static void testTracksMovingBlob()
{
    ColorFollower f;
    uint8_t g[kCgN * 3];
    fill(g, 100, 100, 100); blob(g, 28, 20);  // centre ~ (15.5, 11.5)
    CHECK(f.seed(g, 0.0f, 0.0f, 0, false));
    CHECK(f.locked());
    int64_t t = 0;
    const int xs[] = {28, 16, 6, 28, 44, 52};
    const int ys[] = {20, 20, 12, 4, 24, 36};
    for (int i = 0; i < 6; i++) {
        // blob moves a few cells per tick (hand moving, head moving)
        for (int s = 1; s <= 3; s++) {
            int px = i == 0 ? xs[0] : xs[i - 1] + (xs[i] - xs[i - 1]) * s / 3;
            int py = i == 0 ? ys[0] : ys[i - 1] + (ys[i] - ys[i - 1]) * s / 3;
            fill(g, 100, 100, 100); blob(g, px, py);
            t += 125 * kMs;
            auto r = f.update(g, t);
            CHECK(r.active);
            if (s == 3) {
                CHECK(std::fabs(r.x - cellToNorm(xs[i] + 4, kCgW) - 0.0f) < 0.35f);
                CHECK(std::fabs(r.y - cellToNorm(ys[i] + 4, kCgH)) < 0.35f);
            }
        }
    }
    CHECK(f.locked());
}

static void testStationaryStaysLocked()
{
    ColorFollower f;
    uint8_t g[kCgN * 3];
    fill(g, 100, 100, 100); blob(g, 28, 20);
    CHECK(f.seed(g, 0.0f, 0.0f, 0, false));
    for (int i = 1; i <= 60; i++) {  // 7.5 s
        auto r = f.update(g, i * 125 * kMs);
        CHECK(r.active && !r.returnToFace);
    }
    CHECK(f.locked());
}

static void testRefusesUniformBackground()
{
    ColorFollower f;
    uint8_t g[kCgN * 3];
    fill(g, 100, 100, 100);
    CHECK(!f.seed(g, 0.0f, 0.0f, 0, false));
    CHECK(!f.locked());
}

static void testRefusesDark()
{
    ColorFollower f;
    uint8_t g[kCgN * 3];
    fill(g, 10, 10, 10);
    CHECK(!f.seed(g, 0.0f, 0.0f, 0, false));
}

static void testLeavesFrameReleases()
{
    ColorFollower f;
    uint8_t g[kCgN * 3];
    fill(g, 100, 100, 100); blob(g, 28, 20);
    CHECK(f.seed(g, 0.0f, 0.0f, 0, true));
    fill(g, 100, 100, 100);  // blob gone
    int64_t t = 0;
    bool released = false, ret = false;
    int64_t relAt = 0;
    for (int i = 1; i <= 20; i++) {
        t = i * 125 * kMs;
        auto r = f.update(g, t);
        if (!released && !f.locked()) { released = true; ret = r.returnToFace; relAt = t; }
    }
    CHECK(released);
    CHECK(ret);
    CHECK(relAt >= 1200 * kMs && relAt <= 1500 * kMs);
}

static void testNoReturnWhenNotStolen()
{
    ColorFollower f;
    uint8_t g[kCgN * 3];
    fill(g, 100, 100, 100); blob(g, 28, 20);
    CHECK(f.seed(g, 0.0f, 0.0f, 0, false));
    fill(g, 100, 100, 100);
    bool ret = false;
    for (int i = 1; i <= 20; i++) ret |= f.update(g, i * 125 * kMs).returnToFace;
    CHECK(!ret);
}

static void testMaxFollowAndCooldown()
{
    ColorFollower f;
    uint8_t g[kCgN * 3];
    fill(g, 100, 100, 100); blob(g, 28, 20);
    CHECK(f.seed(g, 0.0f, 0.0f, 0, true));
    int64_t t = 0; bool ret = false;
    while (f.locked() && t < 20000 * kMs) { t += 125 * kMs; ret |= f.update(g, t).returnToFace; }
    CHECK(!f.locked());
    CHECK(t >= kColorMaxFollowUs / 1 - 200 * kMs && t <= kColorMaxFollowUs + 300 * kMs);
    CHECK(ret);
    CHECK(!f.seed(g, 0.0f, 0.0f, t + 1000 * kMs, false));              // cooldown
    CHECK(f.seed(g, 0.0f, 0.0f, t + kColorCooldownUs + 10 * kMs, false));
}

static void testFloodReleases()
{
    ColorFollower f;
    uint8_t g[kCgN * 3];
    fill(g, 100, 100, 100); blob(g, 28, 20);
    CHECK(f.seed(g, 0.0f, 0.0f, 0, false));
    fill(g, 200, 50, 50);  // whole frame turns hand-coloured (hand covers lens)
    int64_t t = 0;
    for (int i = 1; i <= 12; i++) { t = i * 125 * kMs; f.update(g, t); }
    CHECK(!f.locked());
}

// A far-away object covers only a few cells: it must still lock and follow (field report: worked only at ~3 cm).
static void testSmallDistantBlobLocksAndTracks()
{
    ColorFollower f;
    uint8_t g[kCgN * 3];
    fill(g, 100, 100, 100); blob(g, 31, 23, 4);  // 4x4 cells = 20x20 px of 320x240
    CHECK(f.seed(g, 0.0f, 0.0f, 0, false));
    int64_t t = 0;
    for (int i = 0; i < 20; i++) {
        fill(g, 100, 100, 100); blob(g, 31 + i, 23, 4);
        t += 60 * kMs;
        auto r = f.update(g, t);
        CHECK(r.active);
        CHECK(std::fabs(r.x - cellToNorm(31 + i + 2, kCgW)) < 0.2f);
    }
}

// Averaged samples: a blob edge blending 50/50 with the background must not break the lock.
static void testSlowColourDriftKeepsLock()
{
    ColorFollower f;
    uint8_t g[kCgN * 3];
    fill(g, 100, 100, 100); blob(g, 28, 20);
    CHECK(f.seed(g, 0.0f, 0.0f, 0, false));
    for (int i = 1; i <= 160; i++) {  // white balance drifts: red gets slightly less saturated
        fill(g, 100, 100, 100);
        for (int y = 20; y < 28; y++) for (int x = 28; x < 36; x++) {
            uint8_t* p = g + (y * kCgW + x) * 3;
            p[0] = 200 - i / 4; p[1] = 50 + i / 8; p[2] = 50 + i / 8;
        }
        CHECK(f.update(g, i * 60 * kMs).active);
    }
}

static void testSeedOffEdgeFindsBlob()
{
    ColorFollower f;
    uint8_t g[kCgN * 3];
    fill(g, 100, 100, 100); blob(g, 35, 20);  // seed point (32,24) is background, blob starts 3 cells right
    CHECK(f.seed(g, 0.0f, 0.0f, 0, false));
    CHECK(f.locked());
}

int main()
{
    testSmallDistantBlobLocksAndTracks();
    testSlowColourDriftKeepsLock();
    testTracksMovingBlob();
    testStationaryStaysLocked();
    testRefusesUniformBackground();
    testRefusesDark();
    testLeavesFrameReleases();
    testNoReturnWhenNotStolen();
    testMaxFollowAndCooldown();
    testFloodReleases();
    testSeedOffEdgeFindsBlob();
    if (fails) { printf("%d failures\n", fails); return 1; }
    printf("color_follower_test ok\n");
    return 0;
}

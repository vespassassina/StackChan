#include <stackchan/tracking/frame_convert.h>
#include <stackchan/tracking/scan_plan.h>
#include <stackchan/sensors/dark_room.h>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
using namespace stackchan::tracking;

int main()
{
    // RGB565 pure red / green / blue, 2x1 -> 2x1
    {
        const uint16_t px[2] = {0xF800, 0x07E0};
        uint8_t out[6];
        downscaleToRgb888((const uint8_t*)px, 2, 1, SrcFormat::Rgb565, out, 2, 1);
        assert(out[0] == 255 && out[1] == 0 && out[2] == 0);
        assert(out[3] == 0 && out[4] == 255 && out[5] == 0);
    }
    // YUYV grey (U=V=128) keeps luma
    {
        const uint8_t px[4] = {200, 128, 50, 128};
        uint8_t out[6];
        downscaleToRgb888(px, 2, 1, SrcFormat::Yuyv, out, 2, 1);
        assert(out[0] == 200 && out[1] == 200 && out[2] == 200);
        assert(out[3] == 50 && out[4] == 50 && out[5] == 50);
    }
    // UYVY: bytes U Y0 V Y1
    {
        const uint8_t px[4] = {128, 200, 128, 50};
        uint8_t out[6];
        downscaleToRgb888(px, 2, 1, SrcFormat::Uyvy, out, 2, 1);
        assert(out[0] == 200 && out[1] == 200 && out[2] == 200);
        assert(out[3] == 50 && out[4] == 50 && out[5] == 50);
    }
    // downscale picks nearest: 4x4 -> 2x2 samples (0,0) (2,0) (0,2) (2,2)
    {
        std::vector<uint16_t> px(16, 0);
        px[0] = 0xF800;           // (0,0) red
        px[2] = 0x07E0;           // (2,0) green
        px[8] = 0x001F;           // (0,2) blue
        uint8_t out[12];
        downscaleToRgb888((const uint8_t*)px.data(), 4, 4, SrcFormat::Rgb565, out, 2, 2);
        assert(out[0] == 255 && out[4] == 255 && out[8] == 255);
    }
    // bad input is a no-op
    downscaleToRgb888(nullptr, 2, 2, SrcFormat::Rgb565, nullptr, 2, 2);
    // box offsets
    {
        auto c = boxOffset(70, 50, 90, 70, 160, 120);   // centred
        
        assert(c.x > -0.01f && c.x < 0.01f && c.y > -0.01f && c.y < 0.01f);
        auto r = boxOffset(120, 50, 160, 70, 160, 120);  // right edge
        assert(r.x > 0.7f && r.x <= 1.0f);
        auto l = boxOffset(0, 0, 20, 20, 160, 120);      // top-left
        assert(l.x < -0.7f && l.y < -0.6f);
        auto z = boxOffset(0, 0, 10, 10, 0, 0);
        assert(z.x == 0 && z.y == 0);
    }
    // contrast stretch: dark frame 10..50 spreads to the full range
    {
        std::vector<uint8_t> px(100 * 3);
        for (int i = 0; i < 100; i++) for (int c = 0; c < 3; c++) px[i * 3 + c] = 10 + i * 40 / 99;
        stretchContrast(px.data(), 10, 10);
        assert(px[1] <= 10 && px[99 * 3 + 1] >= 245);
        // shadows lifted: a mid-dark value comes out brighter than linear
        std::vector<uint8_t> w(100 * 3);
        for (int i = 0; i < 100; i++) for (int c = 0; c < 3; c++) w[i * 3 + c] = i * 80 / 99;
        stretchContrast(w.data(), 10, 10);
        assert(w[25 * 3 + 1] > 64 + 40);
        stretchContrast(nullptr, 10, 10);
    }
    // frame stats: what the camera hands the detector
    {
        std::vector<uint8_t> flat(16 * 16 * 3, 100);
        auto f = frameStats(flat.data(), 16, 16);
        assert(f.mean > 99.f && f.mean < 101.f && f.sharpness < 0.01f && f.clippedLow == 0.f && f.clippedHigh == 0.f);
        std::vector<uint8_t> chk(16 * 16 * 3);
        for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++)
            for (int c = 0; c < 3; c++) chk[(y * 16 + x) * 3 + c] = ((x + y) & 1) ? 255 : 0;
        auto g = frameStats(chk.data(), 16, 16);
        assert(g.sharpness > 1000.f && g.clippedLow > 0.4f && g.clippedHigh > 0.4f);
        std::vector<uint8_t> dark(16 * 16 * 3, 20);
        auto d = frameStats(dark.data(), 16, 16);
        assert(d.p98 == 20 && d.p2 == 20 && d.mean < 21.f);
        auto z = frameStats(nullptr, 0, 0);
        assert(z.mean == 0.f);
        // unusable: black, white; usable: a normal grey and a high-contrast scene
        std::vector<uint8_t> black(16 * 16 * 3, 0), white(16 * 16 * 3, 255), mid(16 * 16 * 3, 100);
        assert(frameUnusable(frameStats(black.data(), 16, 16)));
        assert(frameUnusable(frameStats(white.data(), 16, 16)));
        assert(frameUnusable(frameStats(mid.data(), 16, 16)));   // one flat colour
        assert(frameUnusable(frameStats(dark.data(), 16, 16)));
        std::vector<uint8_t> scene(16 * 16 * 3);
        for (int i = 0; i < 16 * 16; i++) for (int c = 0; c < 3; c++) scene[i * 3 + c] = 60 + (i % 16) * 8;
        assert(!frameUnusable(frameStats(scene.data(), 16, 16)));
        assert(!frameUnusable(g));
    }
    // scan smoother: speed ramps, never jumps
    {
        ScanSmoother sm;
        sm.reset(0);
        float prevV = 0, maxDv = 0;
        for (int i = 0; i < 200; i++) {
            sm.step(-600, 0.05f);
            float dv = sm.vel - prevV; if (dv < 0) dv = -dv; if (dv > maxDv) maxDv = dv;
            prevV = sm.vel;
        }
        assert(maxDv <= ScanSmoother::kMaxAcc * 0.05f + 0.01f);
        assert(sm.pos < -595 && sm.pos > -605);
    }
    // scan smoother: gentle head (D-055): top 35 deg/s, half a second or more to reach it,
    // and the swing to the left stop still lands within the repositioning time
    {
        ScanSmoother sm;
        sm.reset(0);
        float maxV = 0;
        int msToTop = -1;
        for (int ms = 50; ms <= kScanStopMs - kScanLookMs; ms += 50) {
            sm.step((float)kScanStops[0].yaw, 0.05f);
            float v = sm.vel < 0 ? -sm.vel : sm.vel;
            if (v > maxV) maxV = v;
            if (msToTop < 0 && v >= ScanSmoother::kMaxVel * 0.97f) msToTop = ms;
        }
        assert(maxV <= stackchan::motion::kServoMaxSpeed + 0.01f);
        assert(msToTop >= 900);
        assert(sm.pos < kScanStops[0].yaw + 30);
    }
    // scan plan (D-109): left 45 deg, then right 45 deg, both 30 deg up; faces count only at the end of a stop
    {
        ScanPose p;
        bool sw = true;
        assert(scanPoseAt(0, p, &sw) && p.yaw == -450 && p.pitch == 450 && !sw);
        assert(scanPoseAt(kScanStopMs - 1, p, &sw) && p.yaw == -450 && sw);
        assert(scanPoseAt(kScanStopMs, p, &sw) && p.yaw == 450 && p.pitch == 450 && !sw);
        assert(scanPoseAt(2 * kScanStopMs - 1, p, &sw) && p.yaw == 450 && sw);
        assert(!scanPoseAt(2 * kScanStopMs, p, &sw));
        assert(!scanPoseAt(-1, p));
    }
    // Partial faces: a box cut by the frame edge is pushed outward to where the face centre really is.
    {
        auto full = boxOffset(0, 80, 40, 160, 320, 240);              // clipped at left, 40 wide, 80 tall
        auto fix  = boxOffsetPartial(0, 80, 40, 160, 320, 240);
        assert(fix.x < full.x - 0.05f);                              // pushed left
        assert(std::fabs(fix.y - full.y) < 1e-4f);                   // y untouched
        auto r = boxOffsetPartial(280, 80, 320, 160, 320, 240);
        assert(r.x > boxOffset(280, 80, 320, 160, 320, 240).x + 0.05f);
        auto t = boxOffsetPartial(100, 0, 180, 40, 320, 240);        // cut at top
        assert(t.y < boxOffset(100, 0, 180, 40, 320, 240).y - 0.05f);
        auto in = boxOffsetPartial(100, 80, 180, 160, 320, 240);     // whole face: same as boxOffset
        assert(std::fabs(in.x - boxOffset(100, 80, 180, 160, 320, 240).x) < 1e-4f);
        assert(!boxTouchesEdge(100, 80, 180, 160, 320, 240));
        assert(boxTouchesEdge(0, 80, 40, 160, 320, 240));
        assert(boxTouchesEdge(100, 0, 180, 40, 320, 240));
        assert(boxTouchesEdge(-5, 80, 40, 160, 320, 240));           // detector may report outside
    }
    std::puts("frame_convert_test ok");
    // A frame that is already bright is stretched, not lifted again: the middle stays in the middle.
    {
        std::vector<uint8_t> px(100 * 3);
        for (int i = 0; i < 100; i++) px[i * 3] = px[i * 3 + 1] = px[i * 3 + 2] = (uint8_t)(20 + i * 160 / 99);
        const int mid = 50;
        stretchContrast(px.data(), 10, 10);
        assert(px[mid * 3 + 1] > 110 && px[mid * 3 + 1] < 150);
    }
    {
        // dark room: needs 5 s below 1 lux, leaves above 3 lux, flicker does not toggle
        stackchan::sensors::DarkRoom d;
        assert(!d.update(0.0f, 1000));
        assert(!d.update(0.0f, 5000));      // 4 s: not yet
        assert(d.update(0.0f, 6100));       // 5.1 s: dark
        assert(d.update(2.0f, 7000));       // between 1 and 3: stays dark
        assert(!d.update(3.5f, 8000));      // light again
        assert(!d.update(0.5f, 9000));      // timer restarts
        assert(!d.update(2.0f, 12000));     // brief dim above 1 resets it
        assert(!d.update(0.5f, 13000));
        assert(d.update(0.5f, 18100));
    }
    return 0;
}

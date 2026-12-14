#include <stackchan/tracking/frame_convert.h>
#include <cassert>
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
    std::puts("frame_convert_test ok");
    return 0;
}

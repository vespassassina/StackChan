#include "debug_overlay.h"
#include "color_follower.h"
#include <hal/hal.h>
#include <lvgl.h>
#include <atomic>
#include <cmath>

namespace stackchan::tracking::debug_overlay {

namespace {
std::atomic<bool> g_on{true};  // debug build: on at boot
lv_obj_t*         g_canvas = nullptr;
alignas(4) uint16_t g_buf[kCgW * kCgH];  // RGB565, 6 KB
constexpr int kScale = 5;                // 64x48 -> 320x240, the whole screen

inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) { return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }
}  // namespace

void setEnabled(bool on) { g_on.store(on); }
bool enabled() { return g_on.load(); }

void draw(const uint8_t* rgb, bool locked, float x, float y, int hits)
{
    (void)hits;
    const bool on = g_on.load();
    if (!on && !g_canvas) return;
    LvglLockGuard lock;
    if (!on) {
        lv_obj_add_flag(g_canvas, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if (!g_canvas) {
        g_canvas = lv_canvas_create(lv_layer_top());
        lv_canvas_set_buffer(g_canvas, g_buf, kCgW, kCgH, LV_COLOR_FORMAT_RGB565);
        lv_obj_set_size(g_canvas, kCgW, kCgH);
        lv_obj_set_style_transform_pivot_x(g_canvas, 0, 0);
        lv_obj_set_style_transform_pivot_y(g_canvas, 0, 0);
        lv_obj_set_style_transform_scale(g_canvas, 256 * kScale, 0);
        lv_obj_set_pos(g_canvas, 0, 0);
        lv_obj_add_flag(g_canvas, LV_OBJ_FLAG_FLOATING);
    }
    lv_obj_clear_flag(g_canvas, LV_OBJ_FLAG_HIDDEN);
    for (int i = 0; i < kCgN; ++i) g_buf[i] = rgb565(rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2]);
    // Lock frame: green when locked, red when not.
    const uint16_t fc = locked ? rgb565(0, 255, 0) : rgb565(255, 0, 0);
    for (int i = 0; i < kCgW; ++i) { g_buf[i] = fc; g_buf[(kCgH - 1) * kCgW + i] = fc; }
    for (int j = 0; j < kCgH; ++j) { g_buf[j * kCgW] = fc; g_buf[j * kCgW + kCgW - 1] = fc; }
    if (locked) {  // blob cross at the offset (-1..1 from the centre)
        const int cx = (int)std::lround((x * 0.5f + 0.5f) * (kCgW - 1));
        const int cy = (int)std::lround((y * 0.5f + 0.5f) * (kCgH - 1));
        const uint16_t bc = rgb565(255, 255, 0);
        for (int d = -4; d <= 4; ++d) {
            const int px = cx + d, py = cy + d;
            if (px >= 0 && px < kCgW && cy >= 0 && cy < kCgH) g_buf[cy * kCgW + px] = bc;
            if (py >= 0 && py < kCgH && cx >= 0 && cx < kCgW) g_buf[py * kCgW + cx] = bc;
        }
    }
    lv_obj_invalidate(g_canvas);
}

}  // namespace stackchan::tracking::debug_overlay

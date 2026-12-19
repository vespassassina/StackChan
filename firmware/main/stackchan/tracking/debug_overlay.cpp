#include <stackchan/sensors/light_state.h>
#include "debug_overlay.h"
#include "color_follower.h"
#include <hal/hal.h>
#include <lvgl.h>
#include <atomic>
#include <cmath>
#include <cstring>
#include <esp_heap_caps.h>

namespace stackchan::tracking::debug_overlay {

namespace {
std::atomic<bool> g_on{false};  // D-109: off at boot; the web setup Options switch turns it on for troubleshooting
lv_obj_t*         g_canvas = nullptr;
lv_obj_t*         g_label  = nullptr;
uint16_t* g_buf = nullptr;  // 320x240 RGB565 in PSRAM (150 KB); LVGL scaling was too slow
constexpr int kScale = 5;                // 64x48 -> 320x240, the whole screen
constexpr int kW = kCgW * kScale, kH = kCgH * kScale;

inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) { return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }
}  // namespace

void setEnabled(bool on) { g_on.store(on); }
bool enabled() { return g_on.load(); }

void draw(const uint8_t* rgb, bool colour, bool face, float x, float y, bool prox, int loopMs)
{
    const bool locked = colour || face;
    const bool on = g_on.load();
    if (!on && !g_canvas) return;
    LvglLockGuard lock;
    if (!on) {
        lv_obj_add_flag(g_canvas, LV_OBJ_FLAG_HIDDEN);
        if (g_label) lv_obj_add_flag(g_label, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if (!g_canvas) {
        g_buf = (uint16_t*)heap_caps_malloc(kW * kH * 2, MALLOC_CAP_SPIRAM);
        if (!g_buf) return;
        g_canvas = lv_canvas_create(lv_layer_top());
        lv_canvas_set_buffer(g_canvas, g_buf, kW, kH, LV_COLOR_FORMAT_RGB565);
        lv_obj_set_pos(g_canvas, 0, 0);
        lv_obj_add_flag(g_canvas, LV_OBJ_FLAG_FLOATING);
        g_label = lv_label_create(lv_layer_top());
        lv_obj_set_style_text_font(g_label, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(g_label, lv_color_hex(0xFFFF00), 0);
        lv_obj_set_style_bg_color(g_label, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(g_label, LV_OPA_70, 0);
        lv_obj_align(g_label, LV_ALIGN_BOTTOM_LEFT, 2, -2);
    }
    lv_obj_clear_flag(g_canvas, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(g_label, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text_fmt(g_label, "P%d ps%d F%d C%d %dms", (int)prox, stackchan::sensors::proxRaw.load(), (int)face, (int)colour, loopMs);
    for (int gy = 0; gy < kCgH; ++gy) {
        uint16_t row[kW];
        for (int gx = 0; gx < kCgW; ++gx) {
            const uint8_t* p = rgb + (gy * kCgW + (kCgW - 1 - gx)) * 3  /* mirrored */;
            const uint16_t c = rgb565(p[0], p[1], p[2]);
            for (int k = 0; k < kScale; ++k) row[gx * kScale + k] = c;
        }
        for (int k = 0; k < kScale; ++k) memcpy(g_buf + (gy * kScale + k) * kW, row, sizeof row);
    }
    const uint16_t fc = locked ? rgb565(0, 255, 0) : rgb565(255, 0, 0);
    for (int t = 0; t < 4; ++t)
        for (int i = 0; i < kW; ++i) { g_buf[t * kW + i] = fc; g_buf[(kH - 1 - t) * kW + i] = fc; }
    for (int t = 0; t < 4; ++t)
        for (int j = 0; j < kH; ++j) { g_buf[j * kW + t] = fc; g_buf[j * kW + kW - 1 - t] = fc; }
    if (locked) {  // cross at the offset (-1..1 from the centre)
        const int cx = (int)std::lround((-x * 0.5f + 0.5f) * (kW - 1));
        const int cy = (int)std::lround((y * 0.5f + 0.5f) * (kH - 1));
        const uint16_t bc = rgb565(255, 255, 0);
        for (int d = -14; d <= 14; ++d)
            for (int w = -1; w <= 1; ++w) {
                const int px = cx + d, py = cy + d;
                if (px >= 0 && px < kW && cy + w >= 0 && cy + w < kH) g_buf[(cy + w) * kW + px] = bc;
                if (py >= 0 && py < kH && cx + w >= 0 && cx + w < kW) g_buf[py * kW + cx + w] = bc;
            }
    }
    lv_obj_invalidate(g_canvas);
}

}  // namespace stackchan::tracking::debug_overlay

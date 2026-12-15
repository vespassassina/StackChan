/*
 * Setup > Local API: switch for the LAN MCP endpoint, with its token and address shown in clear text.
 */
#include "workers.h"
#include "toggle_row.h"
#include <hal/local_api/local_api.h>
#include <esp_timer.h>

using namespace setup_workers;
using namespace uitk::lvgl_cpp;

LocalApiWorker::LocalApiWorker()
{
    _panel = std::make_unique<Container>(lv_screen_active());
    _panel->setAlign(LV_ALIGN_CENTER);
    _panel->setSize(320, 240);
    _panel->setBgColor(lv_color_hex(0xEDF4FF));
    _panel->setRadius(0);
    _panel->setBorderWidth(0);
    _panel->setFlexFlow(LV_FLEX_FLOW_COLUMN);
    _panel->setFlexAlign(LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    _panel->setPadding(16, 16, 16, 16);
    _panel->setPadRow(8);
    _panel->setScrollDir(LV_DIR_VER);

    _title = std::make_unique<Label>(_panel->get());
    _title->setText("Local API");
    _title->setTextFont(&lv_font_montserrat_20);
    _title->setTextColor(lv_color_hex(0x26206A));

    _row = std::make_unique<ToggleRow>(_panel->get(), "Enabled");
    _row->set_state(local_api::enabled());

    _token = std::make_unique<Label>(_panel->get());
    _token->setTextFont(&lv_font_montserrat_24);
    _token->setTextColor(lv_color_hex(0x26206A));

    _addr = std::make_unique<Label>(_panel->get());
    _addr->setWidth(280);
    _addr->setTextFont(&lv_font_montserrat_14);
    _addr->setTextColor(lv_color_hex(0x26206A));
    _addr->setTextAlign(LV_TEXT_ALIGN_CENTER);

    _back = std::make_unique<Button>(_panel->get());
    _back->setSize(280, 44);
    apply_button_common_style(*_back);
    _back->label().setText("Back");
    _back->onClick().connect([this]() { _is_done = true; });

    refresh();
}

void LocalApiWorker::refresh()
{
    bool on = local_api::enabled();
    _token->setText(on ? local_api::token().c_str() : "----");
    auto a = local_api::address();
    int locked = on ? local_api::lockedSeconds() : 0;
    std::string t = !on ? "Off" : a.empty() ? "Waiting for Wi-Fi" : "POST http://" + a + "/mcp";
    if (locked > 0) t = "Locked " + std::to_string(locked) + " s";  // too many wrong tokens
    _addr->setText(t.c_str());
}

void LocalApiWorker::update()
{
    bool want = _row->get_state();
    if (want != local_api::enabled()) local_api::setEnabled(want);
    // The address appears once Wi-Fi is up; poll twice a second.
    uint32_t now = (uint32_t)(esp_timer_get_time() / 1000);
    if (want != _shown_on || now - _last_tick > 500) {
        _shown_on  = want;
        _last_tick = now;
        refresh();
    }
}

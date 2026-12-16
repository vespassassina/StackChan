/*
 * Setup > Wi-Fi > Web setup: a QR with the one-visit key for the phone page. The server runs only
 * while this screen is open; Back stops it and the key is gone.
 */
#include "workers.h"
#include <hal/web_setup/web_setup.h>
#include <esp_timer.h>

using namespace setup_workers;
using namespace uitk::lvgl_cpp;

WebSetupWorker::WebSetupWorker()
{
    _panel = std::make_unique<Container>(lv_screen_active());
    _panel->setAlign(LV_ALIGN_CENTER);
    _panel->setSize(320, 240);
    _panel->setBgColor(lv_color_hex(0xEDF4FF));
    _panel->setRadius(0);
    _panel->setBorderWidth(0);
    _panel->setFlexFlow(LV_FLEX_FLOW_COLUMN);
    _panel->setFlexAlign(LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    _panel->setPadding(8, 8, 8, 8);
    _panel->setPadRow(6);

    _title = std::make_unique<Label>(_panel->get());
    _title->setText("Web setup");
    _title->setTextFont(&lv_font_montserrat_20);
    _title->setTextColor(lv_color_hex(0x26206A));

    _qr = std::make_unique<Qrcode>(_panel->get());
    _qr->setSize(112);
    _qr->setDarkColor(lv_color_hex(0x221C5B));
    _qr->setLightColor(lv_color_hex(0xEDF4FF));
    _qr->update("http://stackchan");

    _info = std::make_unique<Label>(_panel->get());
    _info->setWidth(300);
    _info->setTextFont(&lv_font_montserrat_14);
    _info->setTextColor(lv_color_hex(0x26206A));
    _info->setTextAlign(LV_TEXT_ALIGN_CENTER);

    _back = std::make_unique<Button>(_panel->get());
    _back->setSize(280, 36);
    apply_button_common_style(*_back);
    _back->label().setText("Back");
    _back->onClick().connect([this]() { _is_done = true; });

    _started = web_setup::start();
    refresh();
}

WebSetupWorker::~WebSetupWorker()
{
    web_setup::stop();  // off the LVGL thread: it only queues a task
}

void WebSetupWorker::refresh()
{
    std::string info;
    std::string url = web_setup::url();
    if (web_setup::locked()) {
        info = "Locked: 3 wrong keys.\nOpen Web setup again.";
    } else if (url.empty()) {
        info = "No Wi-Fi";
    } else {
        info = web_setup::ip();
    }
    if (url != _shown_url && !url.empty()) {
        _shown_url = url;
        _qr->update(url);
    }
    if (info != _shown_info) {
        _shown_info = info;
        _info->setText(info.c_str());
    }
}

void WebSetupWorker::update()
{
    uint32_t now = (uint32_t)(esp_timer_get_time() / 1000);
    if (now - _last_tick < 500) return;
    _last_tick = now;
    if (!_started) _started = web_setup::start();  // Wi-Fi may come up after the screen opens
    refresh();
}

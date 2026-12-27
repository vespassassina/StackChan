/*
 * Wi-Fi setup over the robot's own hotspot, no M5 App or account. The page and the web server come
 * from esp-wifi-connect; it saves the network, then asks to leave, and we reboot into normal Wi-Fi.
 */
#include "workers.h"
#include <hal/hal.h>
#include <settings.h>
#include <ssid_manager.h>
#include <wifi_manager.h>
#include <esp_system.h>

using namespace setup_workers;
using namespace uitk::lvgl_cpp;

HotspotSetupWorker::HotspotSetupWorker()
{
    auto& wifi = WifiManager::GetInstance();
    WifiManagerConfig config;
    config.ssid_prefix     = "StackChan";
    config.language        = "en-US";
    config.show_ota_config = true;  // the page also takes the brain's OTA address
    _started               = wifi.Initialize(config);
    if (_started) {
        wifi.StartConfigAp();
    }

    _panel = std::make_unique<Container>(lv_screen_active());
    _panel->setAlign(LV_ALIGN_CENTER);
    _panel->setSize(320, 240);
    _panel->setBgColor(lv_color_hex(0xEDF4FF));
    _panel->setRadius(0);
    _panel->setBorderWidth(0);
    _panel->setFlexFlow(LV_FLEX_FLOW_COLUMN);
    _panel->setFlexAlign(LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    _panel->setPadding(8, 8, 8, 8);
    _panel->setPadRow(4);

    _title = std::make_unique<Label>(_panel->get());
    _title->setText(LV_SYMBOL_WIFI " Phone setup");
    _title->setTextFont(&lv_font_montserrat_20);
    _title->setTextColor(lv_color_hex(0x26206A));

    std::string info = "Hotspot failed to start.\nPress Back.";
    if (_started) {
        const std::string ssid = wifi.GetApSsid();
        _qr                    = std::make_unique<Qrcode>(_panel->get());
        _qr->setSize(104);
        _qr->setDarkColor(lv_color_hex(0x221C5B));
        _qr->setLightColor(lv_color_hex(0xEDF4FF));
        _qr->update("WIFI:T:nopass;S:" + ssid + ";;");  // phone camera joins the hotspot
        info = "Join " + ssid + "\nthen open " + wifi.GetApWebUrl();
    }

    _info = std::make_unique<Label>(_panel->get());
    _info->setWidth(300);
    _info->setTextFont(&lv_font_montserrat_14);
    _info->setTextColor(lv_color_hex(0x26206A));
    _info->setTextAlign(LV_TEXT_ALIGN_CENTER);
    _info->setText(info.c_str());

    _back = std::make_unique<Button>(_panel->get());
    _back->setSize(280, 36);
    apply_button_common_style(*_back);
    _back->label().setText("Back");
    _back->onClick().connect([this]() { _back_clicked = true; });
}

void HotspotSetupWorker::update()
{
    // Config mode ends when the phone page is done.
    if (_back_clicked || (_started && !WifiManager::GetInstance().IsConfigMode())) {
        finish();
    }
}

void HotspotSetupWorker::finish()
{
    if (!SsidManager::GetInstance().GetSsidList().empty()) {
        // Same flag the App path sets, so the welcome screens do not come back.
        Settings settings("app_config", true);
        settings.SetBool("is_configed", true);
    }
    GetHAL().clearWarmRebootRequest();
    esp_restart();
}

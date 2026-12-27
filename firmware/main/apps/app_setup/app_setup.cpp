/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_setup.h"
#include "workers/feature_toggle.h"
#include <hal/hal.h>
#include <mooncake.h>
#include <mooncake_log.h>
#include <assets/assets.h>
#include <stackchan/stackchan.h>
#include <apps/common/common.h>
#include <stackchan/sensors/light_state.h>

using namespace mooncake;
using namespace view;
using namespace setup_workers;

AppSetup::AppSetup()
{
    // 配置 App 名
    setAppInfo().name = "SETUP";
    // 配置 App 图标
    static auto icon  = assets::get_image("icon_setup.bin");
    setAppInfo().icon = (void*)&icon;
    // 配置 App 主题颜色
    static uint32_t theme_color = 0xB3B3B3;
    setAppInfo().userData       = (void*)&theme_color;
}

void AppSetup::onCreate()
{
    mclog::tagInfo(getAppInfo().name, "on create");
    // open();
}

void AppSetup::onOpen()
{
    mclog::tagInfo(getAppInfo().name, "on open");
    stackchan::sensors::inSettings.store(true);  // the user is setting brightness; auto dim must not fight

    // Reset state
    _destroy_menu    = false;
    _need_warm_reset = false;
    _magic_count     = 0;

    _menu_sections = {
        {
            "Wi-Fi",
            {{"Change Wi-Fi",
              [&]() {
                  _destroy_menu    = true;
                  _need_warm_reset = true;
                  _worker          = std::make_unique<WifiSetupWorker>();
              }},
             {"Phone hotspot", [&]() { GetHAL().requestHotspotSetup(); }},
             {"Web setup",
              [&]() {
                  _destroy_menu = true;
                  _worker       = std::make_unique<WebSetupWorker>();
              }},
             {"Fixed IP",
              [&]() {
                  _destroy_menu = true;
                  _worker       = std::make_unique<NetworkWorker>();
              }},
             {"Testing service",
              [&]() {
                  _destroy_menu = true;
                  _worker       = std::make_unique<NetworkTestWorker>();
              }}},
        },
        {
            "Device",
            {{"Brightness",
              [&]() {
                  _destroy_menu = true;
                  _worker       = std::make_unique<BrightnessSetupWorker>();
              }},
             {"Volume",
              [&]() {
                  _destroy_menu = true;
                  _worker       = std::make_unique<VolumeSetupWorker>();
              }},
             {"Timezone",
              [&]() {
                  _destroy_menu = true;
                  _worker       = std::make_unique<TimezoneWorker>();
              }}},
        },
        {
            "AI.Agent",
            {{"General",
              [&]() {
                  _destroy_menu    = true;
                  _need_warm_reset = true;
                  _worker          = std::make_unique<XiaozhiGeneralWorker>();
              }},
             {"Power Saving",
              [&]() {
                  _destroy_menu    = true;
                  _need_warm_reset = true;
                  _worker          = std::make_unique<XiaozhiPowerSavingWorker>();
              }}},
        },
        {
            "Hardware Test",
            {{"Servo",
              [&]() {
                  _destroy_menu = true;
                  _worker       = std::make_unique<ZeroCalibrationWorker>();
              }},
             {"Microphone",
              [&]() {
                  _destroy_menu = true;
                  _worker       = std::make_unique<MicTestWorker>();
              }},
             {"RGB Strip",
              [&]() {
                  _destroy_menu = true;
                  _worker       = std::make_unique<RgbTestWorker>();
              }}},
        },
        {
            "Account",
            {{"Unbind & Reset",
              [&]() {
                  _destroy_menu    = true;
                  _need_warm_reset = true;
                  _worker          = std::make_unique<AccountWorker>();
              }}},
        },
        {
            "Firmware",
            {
                {fmt::format("Version:  {}", common::FirmwareVersion),
                 [&]() {
                     _magic_count++;
                     if (_magic_count >= 10) {
                         _magic_count  = 0;
                         _destroy_menu = true;
                         _worker       = std::make_unique<FwVersionWorker>();
                     }
                 }},
                //  {"Factory Reset",
                //   [&]() {
                //       _destroy_menu = true;
                //       _worker       = std::make_unique<FactoryResetWorker>();
                //   }}
            },
        },
        {
            "Behaviour",
            {{"Standby & screen",
              [&]() {
                  _destroy_menu = true;
                  _worker       = std::make_unique<BehaviourWorker>();
              }}},
        },
        {
            "Network API",
            {{"Local API",
              [&]() {
                  _destroy_menu = true;
                  _worker       = std::make_unique<LocalApiWorker>();
              }}},
        },
        {
            "AgentChan",
            {{"Pairing",
              [&]() {
                  _destroy_menu = true;
                  _worker       = std::make_unique<AgentChanWorker>();
              }}},
        },
        {
            "Apps",
            {{"App visibility",
              [&]() {
                  _destroy_menu = true;
                  _worker       = std::make_unique<FeatureToggleWorker>();
              }}},
        },
    };

    LvglLockGuard lock;

    _menu_page = std::make_unique<view::SelectMenuPage>(_menu_sections);

    view::create_home_indicator([&]() { close(); });
    view::create_status_bar();

    // Top-right back arrow on the top layer: one tap leaves Setup from any screen.
    // Swipe up works too, but not reliably.
    _back_btn = lv_button_create(lv_layer_top());
    lv_obj_set_size(_back_btn, 40, 32);
    lv_obj_align(_back_btn, LV_ALIGN_TOP_RIGHT, -4, 4);
    lv_obj_set_style_radius(_back_btn, 16, 0);
    lv_obj_set_style_bg_color(_back_btn, lv_color_hex(0xB8D3FD), 0);
    lv_obj_set_style_bg_opa(_back_btn, LV_OPA_80, 0);
    lv_obj_set_style_shadow_width(_back_btn, 0, 0);
    lv_obj_t* arrow = lv_label_create(_back_btn);
    lv_label_set_text(arrow, LV_SYMBOL_LEFT);
    lv_obj_set_style_text_color(arrow, lv_color_hex(0x26206A), 0);
    lv_obj_center(arrow);
    lv_obj_add_event_cb(
        _back_btn, [](lv_event_t* e) { static_cast<AppSetup*>(lv_event_get_user_data(e))->close(); }, LV_EVENT_CLICKED,
        this);
}

void AppSetup::onRunning()
{
    LvglLockGuard lock;

    if (_menu_page) {
        _menu_page->update();
    }

    if (_destroy_menu) {
        _menu_page.reset();
        _destroy_menu = false;
    }

    if (_worker) {
        _worker->update();
        if (_worker->isDone()) {
            _worker.reset();
            _menu_page = std::make_unique<view::SelectMenuPage>(_menu_sections);
        }
    }

    GetStackChan().update();

    view::update_home_indicator();
    view::update_status_bar();
}

void AppSetup::onClose()
{
    mclog::tagInfo(getAppInfo().name, "on close");
    stackchan::sensors::inSettings.store(false);

    LvglLockGuard lock;

    _menu_sections.clear();
    _menu_page.reset();
    _worker.reset();

    if (_back_btn) {
        lv_obj_delete(_back_btn);
        _back_btn = nullptr;
    }
    view::destroy_home_indicator();
    view::destroy_status_bar();

    if (_need_warm_reset) {
        GetHAL().requestWarmReboot(6);
    }
}

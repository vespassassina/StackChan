/*
 * Setup > Behaviour: standby moves, lively pace, auto-dim, subtitles. Saved on every change.
 */
#include "workers.h"
#include "toggle_row.h"
#include <hal/behaviour_store.h>
#include <hal/board/hal_bridge.h>
#include <stackchan/modifiers/idle_params.h>
#include <stackchan/sensors/light_state.h>

using namespace setup_workers;
using namespace uitk::lvgl_cpp;

BehaviourWorker::BehaviourWorker()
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
    _title->setText("Behaviour");
    _title->setTextFont(&lv_font_montserrat_20);
    _title->setTextColor(lv_color_hex(0x26206A));

    auto p = stackchan::idleParams();
    _standby = std::make_unique<ToggleRow>(_panel->get(), "Standby moves");
    _standby->set_state(p.enabled);
    _lively = std::make_unique<ToggleRow>(_panel->get(), "Lively");
    _lively->set_state(p.pace > 1.5f);
    _dim = std::make_unique<ToggleRow>(_panel->get(), "Auto-dim");
    _dim->set_state(stackchan::sensors::autoDimEnabled.load());
    _night = std::make_unique<ToggleRow>(_panel->get(), "Night dim");
    _night->set_state(stackchan::sensors::nightDimEnabled.load());
    _subs = std::make_unique<ToggleRow>(_panel->get(), "Subtitles");
    _subs->set_state(hal_bridge::subtitles_enabled());

    _back = std::make_unique<Button>(_panel->get());
    _back->setSize(280, 44);
    apply_button_common_style(*_back);
    _back->label().setText("Back");
    _back->onClick().connect([this]() { _is_done = true; });
}

void BehaviourWorker::update()
{
    auto p       = stackchan::idleParams();
    bool changed = false;
    if (_standby->get_state() != p.enabled) { p.enabled = _standby->get_state(); changed = true; }
    // Lively is a switch over the pace: on = twice as often, off = normal. A pace set over MCP stays until toggled.
    if (_lively->get_state() != (p.pace > 1.5f)) { p.pace = _lively->get_state() ? 2.0f : 1.0f; changed = true; }
    if (changed) stackchan::setIdleParams(p);
    if (_dim->get_state() != stackchan::sensors::autoDimEnabled.load()) {
        stackchan::sensors::autoDimEnabled.store(_dim->get_state());
        changed = true;
    }
    if (_night->get_state() != stackchan::sensors::nightDimEnabled.load()) {
        stackchan::sensors::nightDimEnabled.store(_night->get_state());
        changed = true;
    }
    if (changed) behaviour_store::save();
    if (_subs->get_state() != hal_bridge::subtitles_enabled()) hal_bridge::set_subtitles(_subs->get_state());
}

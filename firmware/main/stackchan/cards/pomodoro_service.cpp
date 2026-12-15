#include "pomodoro_service.h"
#include "pomodoro.h"
#include <apps/common/reminder/reminder.h>
#include <hal/hal.h>
#include <lvgl.h>
#include <cstdint>
#include <cstdio>

namespace stackchan::cards {

static Pomodoro _pomodoro;
static lv_obj_t* _label = nullptr;
static uint32_t _lastShownSec = UINT32_MAX;

static void destroyLabel()
{
    if (_label) {
        lv_obj_delete(_label);
        _label = nullptr;
    }
}

static void createLabel()
{
    _label = lv_label_create(lv_layer_top());
    lv_obj_set_style_text_font(_label, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(_label, lv_color_hex(0x81DBBD), 0);
    lv_obj_set_style_bg_color(_label, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(_label, LV_OPA_70, 0);
    lv_obj_set_style_pad_all(_label, 4, 0);
    lv_obj_set_style_radius(_label, 8, 0);
    lv_obj_align(_label, LV_ALIGN_BOTTOM_MID, 0, -6);
    _lastShownSec = UINT32_MAX;
}

void pomodoroStart()
{
    _pomodoro.start(GetHAL().millis());
    destroyLabel();
    createLabel();
}

void pomodoroStop()
{
    _pomodoro.stop();
    destroyLabel();
}

bool pomodoroRunning()
{
    return _pomodoro.running();
}

void pomodoroTick()
{
    if (!_pomodoro.running()) return;
    const uint32_t now = GetHAL().millis();

    switch (_pomodoro.update(now)) {
        case PomodoroEvent::BreakStarted:
            // Reuse the reminder card and its sound as the phase alert.
            tools::create_reminder(1, _pomodoro.phase() == PomodoroPhase::LongBreak ? "Long break. 15 min." : "Break. 5 min.");
            break;
        case PomodoroEvent::WorkStarted:
            tools::create_reminder(1, "Back to focus. 25 min.");
            break;
        case PomodoroEvent::None:
            break;
    }

    const uint32_t sec = _pomodoro.remainingSeconds(now);
    if (_label && sec != _lastShownSec) {
        _lastShownSec = sec;
        char t[8];
        formatMinSec(sec, t, sizeof t);
        lv_label_set_text_fmt(_label, "%s  %s", phaseName(_pomodoro.phase()), t);
    }
}

PomodoroStatus pomodoroStatus()
{
    if (!_pomodoro.running()) return {"", 0, 0};
    return {phaseName(_pomodoro.phase()), _pomodoro.remainingSeconds(GetHAL().millis()), _pomodoro.completed()};
}

}  // namespace stackchan::cards

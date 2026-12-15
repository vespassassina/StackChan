/*
 * Setup > AgentChan: pair this robot with a local AgentChan brain.
 * Find the brain (mDNS, or a typed address), show a 6-digit code, wait for the
 * admin to claim it in the AgentChan web app. The M5 cloud stays the default;
 * this page does not touch the voice path (that is a separate, opt-in step).
 */
#include "workers.h"
#include <hal/agentchan_link.h>
#include <stackchan/pairing/pairing_store.h>
#include <string>
#include <vector>

using namespace setup_workers;
using namespace uitk::lvgl_cpp;
namespace al = agentchan_link;
namespace sp = stackchan::pairing;

namespace {
constexpr uint32_t kInk = 0x26206A;
}

AgentChanWorker::AgentChanWorker()
{
    _panel = std::make_unique<Container>(lv_screen_active());
    _panel->setAlign(LV_ALIGN_CENTER);
    _panel->setSize(320, 240);
    _panel->setBgColor(lv_color_hex(0xEDF4FF));
    _panel->setRadius(0);
    _panel->setBorderWidth(0);
    _panel->setFlexFlow(LV_FLEX_FLOW_ROW_WRAP);
    _panel->setFlexAlign(LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER);
    _panel->setPadding(8, 8, 8, 8);
    _panel->setPadRow(6);
    _panel->setPadColumn(6);
    _panel->removeFlag(LV_OBJ_FLAG_SCROLLABLE);

    // A saved pairing means we are already paired; otherwise start at home.
    auto s = al::status();
    if (s.step == al::Step::Idle && al::saved()) {
        _saved_label = al::saved()->label;
        build(View::Paired);
    } else {
        build(View::Home);
    }
}

std::string& AgentChanWorker::field()
{
    return _stage == Stage::Host ? _typed : _stage == Stage::BrainPort ? _bport : _stage == Stage::VoicePort ? _vport : _path;
}

void AgentChanWorker::addText(const std::string& text, const lv_font_t* font, int width)
{
    auto l = std::make_unique<Label>(_panel->get());
    l->setWidth(width);
    l->setText(text.c_str());
    l->setTextFont(font);
    l->setTextColor(lv_color_hex(kInk));
    l->setTextAlign(LV_TEXT_ALIGN_CENTER);
    _labels.push_back(std::move(l));
}

void AgentChanWorker::addButton(const std::string& text, int w, int h, std::function<void()> onClick)
{
    auto b = std::make_unique<Button>(_panel->get());
    b->setSize(w, h);
    apply_button_common_style(*b);
    b->label().setText(text.c_str());
    b->onClick().connect(std::move(onClick));
    _buttons.push_back(std::move(b));
}

void AgentChanWorker::build(View v)
{
    _buttons.clear();
    _labels.clear();
    _view = v;
    switch (v) {
        case View::Home:
            addText("AgentChan", &lv_font_montserrat_20, 280);
            addText("Pair with your local brain", &lv_font_montserrat_14, 280);
            addButton("Find brain", 280, 44, [this]() { _act = Act::Find; });
            addButton("Type address", 136, 44, [this]() { _edit = false; _act = Act::Type; });
            addButton("Back", 136, 44, [this]() { _act = Act::Back; });
            break;
        case View::Searching:
            addText("Searching...", &lv_font_montserrat_20, 280);
            addButton("Cancel", 280, 44, [this]() { _act = Act::Cancel; });
            break;
        case View::NotFound:
            addText("No brain found", &lv_font_montserrat_20, 280);
            addButton("Type address", 280, 44, [this]() { _edit = false; _act = Act::Type; });
            addButton("Retry", 136, 44, [this]() { _act = Act::Find; });
            addButton("Back", 136, 44, [this]() { _act = Act::Back; });
            break;
        case View::Entry: {
            const char* title = _stage == Stage::Host        ? "Server IP"
                                : _stage == Stage::BrainPort ? "Brain port"
                                : _stage == Stage::VoicePort ? "Voice port"
                                                             : "Voice path";
            bool path = _stage == Stage::Path;
            addText(title, &lv_font_montserrat_14, 300);
            addText(field().empty() ? "_" : field(), path ? &lv_font_montserrat_14 : &lv_font_montserrat_24, 300);
            // Digits and dot for the address and ports; letters, digits, / - _ for the path.
            std::vector<std::string> keys;
            if (path) {
                for (char c = 'a'; c <= 'z'; c++) keys.push_back(std::string(1, c));
                for (char c = '0'; c <= '9'; c++) keys.push_back(std::string(1, c));
                for (const char* k : {"/", "-", "_", "<"}) keys.push_back(k);
            } else {
                for (const char* k : {"1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "0", "<"}) keys.push_back(k);
            }
            for (const std::string& key : keys) {
                addButton(key, path ? 26 : 92, path ? 24 : 28, [this, key]() {
                    std::string& f = field();
                    size_t cap     = _stage == Stage::Host ? 15 : _stage == Stage::Path ? 40 : 5;
                    if (key == "<") { if (!f.empty()) f.pop_back(); }
                    else if (key == "." && (_stage == Stage::BrainPort || _stage == Stage::VoicePort)) {}
                    else if (f.size() < cap) f += key;
                    _act = Act::Redraw;
                });
            }
            addButton(_stage == Stage::Path ? "Go" : "Next", 142, 34, [this]() { _act = Act::Go; });
            addButton("Cancel", 142, 34, [this]() { _act = Act::Cancel; });
            break;
        }
        case View::Waiting: {
            std::string spaced;
            for (char c : _code) { spaced += c; spaced += ' '; }
            addText("Enter this code in", &lv_font_montserrat_14, 280);
            addText("the AgentChan app", &lv_font_montserrat_14, 280);
            addText(spaced, &lv_font_montserrat_24, 280);
            addButton("Cancel", 280, 44, [this]() { _act = Act::Cancel; });
            break;
        }
        case View::Paired:
            addText("Paired", &lv_font_montserrat_20, 280);
            addText(_saved_label.empty() ? "AgentChan" : _saved_label, &lv_font_montserrat_16, 280);
            if (auto sv = al::saved()) {
                addText(sv->host + ":" + std::to_string(sv->otaPort) + sv->otaPath, &lv_font_montserrat_14, 280);
            }
            addButton("Edit server", 136, 44, [this]() { _act = Act::Edit; });
            addButton("Back", 136, 44, [this]() { _act = Act::Back; });
            addButton("Use M5 cloud", 280, 44, [this]() { _act = Act::Forget; });
            break;
        case View::Failed:
            addText(_fail_text, &lv_font_montserrat_16, 280);
            addButton("Retry", 136, 44, [this]() { _act = Act::Find; });
            addButton("Back", 136, 44, [this]() { _act = Act::Back; });
            break;
    }
}

void AgentChanWorker::update()
{
    Act a = _act;
    _act  = Act::None;
    switch (a) {
        case Act::Find: al::start(""); break;
        case Act::Edit:
            if (auto sv = al::saved()) {
                _typed = sv->host;
                _bport = std::to_string(sv->port);
                _vport = std::to_string(sv->otaPort);
                _path  = sv->otaPath;
                _edit  = true;
                _stage = Stage::Host;
                build(View::Entry);
            }
            break;
        case Act::Type:
            if (_typed.empty()) _typed = "192.168.";
            _stage = Stage::Host;
            build(View::Entry);
            break;
        case Act::Redraw: build(View::Entry); break;
        case Act::Go:
            if (_stage == Stage::Host) {
                if (!_typed.empty()) { _stage = Stage::BrainPort; build(View::Entry); }
            } else if (_stage == Stage::BrainPort) {
                if (sp::parsePort(_bport, 8099) != 0) { _stage = Stage::VoicePort; build(View::Entry); }
            } else if (_stage == Stage::VoicePort) {
                if (sp::parsePort(_vport, sp::kSpeechOtaPort) != 0) { _stage = Stage::Path; build(View::Entry); }
            } else {
                int bp = sp::parsePort(_bport, sp::kDefaultBrainPort);
                int vp = sp::parsePort(_vport, sp::kSpeechOtaPort);
                std::string path = sp::normalizePath(_path);
                if (bp == 0 || vp == 0 || !sp::pathOk(path)) break;
                if (_edit) {
                    al::setServer(_typed, bp, vp, path);
                    _saved_label = al::saved() ? al::saved()->label : "";
                    build(View::Paired);
                } else {
                    al::start(_typed, bp, vp, path);
                    build(View::Searching);
                }
            }
            break;
        case Act::Cancel:
            al::cancel();
            if (_edit && al::saved()) build(View::Paired); else build(View::Home);
            return;
        case Act::Forget: al::forget(); build(View::Home); return;
        case Act::Back: al::cancel(); _is_done = true; return;
        case Act::None: break;
    }
    if (_view == View::Entry) return;  // the number pad owns the screen until Go or Cancel

    auto s = al::status();
    View want = _view;
    switch (s.step) {
        case al::Step::Searching: want = View::Searching; break;
        case al::Step::NotFound: want = View::NotFound; break;
        case al::Step::Waiting: want = View::Waiting; break;
        case al::Step::Paired:
            _saved_label = s.device;
            want = View::Paired;
            break;
        case al::Step::Failed:
            _fail_text = s.why == al::Why::Busy ? "Brain is busy" : s.why == al::Why::Expired ? "Code expired" : "Brain not reachable";
            want = View::Failed;
            break;
        case al::Step::Idle: break;  // keep the page we are on
    }
    if (want != _view || (want == View::Waiting && s.code != _code)) {
        _code = s.code;
        build(want);
    }
}

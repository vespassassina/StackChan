/*
 * Setup > Wi-Fi > Fixed IP. DHCP is the default; here the user can pin the
 * address. Fields start from what the router handed out, so a fixed IP is
 * one tap away from "keep what I have". Use DHCP undoes it, no network needed.
 */
#include "workers.h"
#include <hal/net_config.h>

using namespace setup_workers;
using namespace uitk::lvgl_cpp;
namespace sn = stackchan::net;

namespace {
constexpr uint32_t kInk = 0x26206A;
}

NetworkWorker::NetworkWorker()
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
    build(View::Home);
}

std::string& NetworkWorker::field()
{
    return _stage == 0 ? _ip : _stage == 1 ? _mask : _stage == 2 ? _gw : _dns;
}

void NetworkWorker::addText(const std::string& text, const lv_font_t* font, int width)
{
    auto l = std::make_unique<Label>(_panel->get());
    l->setWidth(width);
    l->setText(text.c_str());
    l->setTextFont(font);
    l->setTextColor(lv_color_hex(kInk));
    l->setTextAlign(LV_TEXT_ALIGN_CENTER);
    _labels.push_back(std::move(l));
}

void NetworkWorker::addButton(const std::string& text, int w, int h, std::function<void()> onClick)
{
    auto b = std::make_unique<Button>(_panel->get());
    b->setSize(w, h);
    apply_button_common_style(*b);
    b->label().setText(text.c_str());
    b->onClick().connect(std::move(onClick));
    _buttons.push_back(std::move(b));
}

void NetworkWorker::build(View v)
{
    _buttons.clear();
    _labels.clear();
    _view = v;
    if (v == View::Home) {
        auto saved = net_config::saved();
        auto cur   = net_config::current();
        addText(saved.enabled ? "Fixed IP" : "DHCP", &lv_font_montserrat_20, 280);
        addText(cur ? cur->ip : std::string("offline"), &lv_font_montserrat_16, 280);
        if (!_error.empty()) addText(_error, &lv_font_montserrat_14, 280);
        addButton("Fixed IP", 136, 44, [this]() { _act = Act::Edit; });
        addButton("Use DHCP", 136, 44, [this]() { _act = Act::Dhcp; });
        addButton("Back", 280, 44, [this]() { _act = Act::Back; });
        return;
    }
    static const char* titles[] = {"IP address", "Subnet mask", "Gateway", "DNS (empty: gateway)"};
    addText(titles[_stage], &lv_font_montserrat_14, 300);
    addText(field().empty() ? "_" : field(), &lv_font_montserrat_24, 300);
    for (const char* k : {"1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "0", "<"}) {
        std::string key = k;
        addButton(key, 92, 28, [this, key]() {
            std::string& f = field();
            if (key == "<") { if (!f.empty()) f.pop_back(); }
            else if (f.size() < 15) f += key;
            _act = Act::Redraw;
        });
    }
    addButton(_stage == 3 ? "Save" : "Next", 142, 34, [this]() { _act = Act::Go; });
    addButton("Cancel", 142, 34, [this]() { _act = Act::Cancel; });
}

void NetworkWorker::update()
{
    Act a = _act;
    _act  = Act::None;
    switch (a) {
        case Act::Edit: {
            // Start from the fixed config if there is one, else from the lease the router gave.
            auto s = net_config::saved();
            auto c = s.enabled ? std::optional<sn::StaticIp>(s) : net_config::current();
            if (c) { _ip = c->ip; _mask = c->mask; _gw = c->gw; _dns = c->dns; }
            else { _ip = "192.168."; _mask = "255.255.255.0"; _gw.clear(); _dns.clear(); }
            _stage = 0;
            _error.clear();
            build(View::Entry);
            break;
        }
        case Act::Redraw: build(View::Entry); break;
        case Act::Go:
            if (_stage < 3) {
                _stage++;
                build(View::Entry);
            } else {
                sn::StaticIp c{true, _ip, _mask, _gw, _dns};
                if (!sn::valid(c)) {
                    _error = "Not valid: check IP, mask, gateway";
                    _stage = 0;
                    build(View::Entry);
                    addText(_error, &lv_font_montserrat_14, 300);
                } else {
                    _error = net_config::setStatic(c) ? "" : "Not saved";
                    build(View::Home);
                }
            }
            break;
        case Act::Cancel: _error.clear(); build(View::Home); break;
        case Act::Dhcp: net_config::useDhcp(); _error.clear(); build(View::Home); break;
        case Act::Back: _is_done = true; break;
        case Act::None: break;
    }
}

/*
 * SPDX-License-Identifier: MIT
 */
#include "decorators.h"

using namespace uitk;
using namespace uitk::lvgl_cpp;
using namespace stackchan::avatar;

static const int _eye_x = 70;   // matches the eye centre in skins/default/eyes.cpp
static const int _eye_y = -16;

GlassesDecorator::GlassesDecorator(lv_obj_t* parent, bool shades)
{
    auto lens = [&](int x) {
        auto c = std::make_unique<Container>(parent);
        c->setAlign(LV_ALIGN_CENTER);
        c->removeFlag(LV_OBJ_FLAG_SCROLLABLE);
        c->setPadding(0, 0, 0, 0);
        if (shades) {
            c->setSize(78, 44);
            c->setRadius(14);
            c->setBgColor(lv_color_white());
            c->setBorderWidth(0);
        } else {
            c->setSize(72, 72);
            c->setRadius(LV_RADIUS_CIRCLE);
            c->setBgOpa(0);
            c->setBorderWidth(4);
            c->setBorderColor(lv_color_white());
        }
        c->setPos(x, _eye_y);
        return c;
    };
    _left   = lens(-_eye_x);
    _right  = lens(_eye_x);
    _bridge = std::make_unique<Container>(parent);
    _bridge->setAlign(LV_ALIGN_CENTER);
    _bridge->removeFlag(LV_OBJ_FLAG_SCROLLABLE);
    _bridge->setSize(shades ? 30 : 34, 4);
    _bridge->setRadius(2);
    _bridge->setBgColor(lv_color_white());
    _bridge->setBorderWidth(0);
    _bridge->setPos(0, _eye_y - (shades ? 4 : 0));
}

GlassesDecorator::~GlassesDecorator() = default;

void GlassesDecorator::_update()
{
}

void GlassesDecorator::setVisible(bool visible)
{
    for (auto* c : {_left.get(), _right.get(), _bridge.get()}) {
        if (c) c->setHidden(!visible);
    }
}

/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "default.h"
#include "../../decorators/decorators.h"

using namespace uitk::lvgl_cpp;
using namespace stackchan::avatar;

void DefaultAvatar::init(lv_obj_t* parent, const lv_font_t* font)
{
    _pannel = std::make_unique<Container>(parent);
    _pannel->align(LV_ALIGN_CENTER, 0, 0);
    _pannel->setSize(320, 240);
    _pannel->setRadius(0);
    _pannel->setBorderWidth(0);
    _pannel->setBgColor(secondaryColor);
    _pannel->removeFlag(LV_OBJ_FLAG_SCROLLABLE);

    _key_elements.leftEye  = std::make_unique<DefaultEyes>(_pannel->get(), primaryColor, secondaryColor, true);
    _key_elements.rightEye = std::make_unique<DefaultEyes>(_pannel->get(), primaryColor, secondaryColor, false);
    _key_elements.mouth    = std::make_unique<DefaultMouth>(_pannel->get(), primaryColor, secondaryColor);
    _key_elements.speechBubble =
        std::make_unique<DefaultSpeechBubble>(_pannel->get(), primaryColor, secondaryColor, font);
}

void DefaultAvatar::setPalette(uint32_t primaryHex, uint32_t secondaryHex)
{
    primaryColor   = lv_color_hex(primaryHex);
    secondaryColor = lv_color_hex(secondaryHex);
    if (_pannel) _pannel->setBgColor(secondaryColor);
    if (_key_elements.leftEye)
        static_cast<DefaultEyes*>(_key_elements.leftEye.get())->setColors(primaryColor, secondaryColor);
    if (_key_elements.rightEye)
        static_cast<DefaultEyes*>(_key_elements.rightEye.get())->setColors(primaryColor, secondaryColor);
    if (_key_elements.mouth)
        static_cast<DefaultMouth*>(_key_elements.mouth.get())->setColors(primaryColor, secondaryColor);
    if (_key_elements.speechBubble)
        static_cast<DefaultSpeechBubble*>(_key_elements.speechBubble.get())->setColors(primaryColor, secondaryColor);
}

Container* DefaultAvatar::getPanel() const
{
    if (_pannel) {
        return _pannel.get();
    }
    return NULL;
}

std::unique_ptr<Decorator> DefaultAvatar::makeExtras(const Emotion& emotion)
{
    switch (emotion) {
        case Emotion::Worried:
        case Emotion::Scared:
        case Emotion::Stressed:
            return std::make_unique<SweatDecorator>(lv_screen_active());
        case Emotion::Straining:
            return std::make_unique<ShyDecorator>(lv_screen_active(), 0);
        case Emotion::Nerdy:
            return std::make_unique<GlassesDecorator>(lv_screen_active(), false);
        case Emotion::Cool:
            return std::make_unique<GlassesDecorator>(lv_screen_active(), true);
        default:
            return nullptr;
    }
}

// Wake and alarm glue: what touch and hand-wave do. Implemented in hal/hal.cpp.
#pragma once
namespace stackchan::events {
void onTouch();     // head touched: stop alarm, else white blink + greeting
void onHandNear();  // hand over the sensor: stop alarm, else greeting
void onPet();       // stroked or held: dark-pink glow
void startAlarm();  // timer done
void stopAlarm();
}  // namespace stackchan::events

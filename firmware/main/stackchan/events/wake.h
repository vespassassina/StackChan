// Wake and alarm glue: what touch and hand-wave do. Implemented in hal/hal.cpp.
#pragma once
#include <string>
namespace stackchan::events {
// Event trace: what fired and why. Ring of the last 60, also logged on serial (tag EVT).
void trace(const char* src, const char* detail);
std::string traceJson();
// No-talking mode: after 2 minutes without interaction (when enabled) sensors stop starting conversations.
void setQuietEnabled(bool on);
bool quietEnabled();
bool quiet();
void setQuietSecs(int s);  // idle spell before quiet mode: 10 to 3600 s
int quietSecs();
// Barge-in: the user may talk over the robot. The gap keeps it deaf for the first ms of each reply.
void setBargeIn(bool on);
bool bargeIn();
void setBargeGapMs(int ms);  // 0 to 10000
int bargeGapMs();
// Audio (D-052): device echo cancel, and mic gain while the robot speaks and otherwise (0 to 37 dB).
void setAec(bool on);
bool aec();
void setMicGains(int speakingDb, int silentDb);
int micSpeakDb();
int micSilentDb();
void interaction();  // a real interaction happened: leaves quiet mode
void conversationTick();  // update loop: pokes on real talk, ends a silent listen once quiet (D-050)
void onTouch();     // head touched: stop alarm, else white blink + greeting
void onHandNear();  // hand over the sensor: stop alarm, else greeting (when waveInteract is on)
void setWaveInteract(bool on);
bool waveInteract();
void setIdleSnapshot(bool on);  // every 30 s idle: photo to the brain, a remark within 10 s opens speech (D-087)
bool idleSnapshot();
void setGlanceKeep(bool on);  // idle-snapshot talk keeps tracking on for 10 s (D-108)
bool glanceKeep();
bool glanceTrackingActive();  // true during that 10 s
void onPet();       // stroked or held: dark-pink glow
void onDoubleTap(); // two quick taps: open or close the chat; an opened one gets the 20 s touch timeout (D-113)
void startAlarm();  // timer done
void stopAlarm();
// Get the user's attention (agent has something to say, a notification arrived).
// Turns toward the user, flashes blue, chimes; urgent also jolts the head (surprise).
void requestAttention(bool urgent);
}  // namespace stackchan::events

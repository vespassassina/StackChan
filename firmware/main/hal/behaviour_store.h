#pragma once

namespace behaviour_store {
// Standby tuning and auto-dim survive a reboot. load() once at boot, save() after every change.
void load();
void save();
}  // namespace behaviour_store

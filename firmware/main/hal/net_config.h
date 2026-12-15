// Fixed IP for the Wi-Fi station, kept in NVS ("netcfg"). DHCP is the default.
#pragma once
#include <optional>
#include <stackchan/net/static_ip.h>

namespace net_config {

// Registers the boot hook: applies a saved fixed IP when the station starts. Call once, after NVS init.
void install();
// Saved config; disabled (DHCP) when nothing is saved.
stackchan::net::StaticIp saved();
// What the station holds now (DHCP lease or fixed): the pre-fill for the editor. Empty when offline.
std::optional<stackchan::net::StaticIp> current();
// Save and apply live. False when the config is not valid or NVS failed.
bool setStatic(const stackchan::net::StaticIp& c);
// Back to DHCP, live.
void useDhcp();

}  // namespace net_config

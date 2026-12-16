/*
 * Web setup: a small server on the robot (port 80) that a phone reaches by scanning the QR on the
 * Setup > Wi-Fi > Web setup screen. See docs/specs/web-setup.md. Runs only while that screen is open.
 */
#pragma once
#include <string>

namespace web_setup {

// New key, server up (off the caller's thread). False without Wi-Fi.
bool start();
// Server down and key forgotten (off the caller's thread).
void stop();

bool running();
bool locked();            // 3 wrong keys; the server is down until the screen is reopened
std::string url();        // "http://<ip>/?k=<key>", empty when not running
std::string ip();         // "192.168.x.y", empty without Wi-Fi

}  // namespace web_setup

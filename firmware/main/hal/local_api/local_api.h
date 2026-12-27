/*
 * Optional LAN endpoint for the robot's MCP tools: POST /mcp with JSON-RPC (tools/list, tools/call),
 * guarded by a 4-character bearer token. Off by default; enabled from Setup > Local API.
 */
#pragma once
#include <string>

namespace local_api {

bool enabled();
std::string token();         // empty while disabled
std::string address();       // "192.168.x.y:8080", empty without Wi-Fi
// True after 3 bad tokens switched it off, until Setup turns it on again.
bool tripped();
// Seconds left of the wrong-token lockout, 0 when not locked.
int lockedSeconds();

struct Reply {
    int status;  // HTTP status
    std::string body;
};
// Runs one JSON-RPC request with the LAN endpoint's rules (methods and blocked tools), without the token check.
// The caller has already authenticated: the LAN handler by token, Web setup by its key.
Reply runRpc(const std::string& body);

void setEnabled(bool on);    // on: new token, saved, server started. off: server stopped.
void startIfEnabled();       // call once at boot

}  // namespace local_api

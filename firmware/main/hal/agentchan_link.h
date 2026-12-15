// Pairing with a local AgentChan brain: find it (mDNS or typed address),
// announce, show the code, collect the token, keep it in NVS.
// Nothing here changes the voice path; the M5 cloud stays the default.
#pragma once
#include <optional>
#include <string>
#include <stackchan/pairing/pairing_store.h>

namespace agentchan_link {

enum class Step { Idle, Searching, NotFound, Waiting, Paired, Failed };
enum class Why { None, Expired, Busy, Unreachable };

struct Status {
    Step step = Step::Idle;
    Why why   = Why::None;
    std::string code;    // 6 digits while Waiting
    std::string device;  // name the admin gave, once Paired
    std::string host;    // brain address, once found
};

// Starts a pairing run in the background. Empty `typedHost`: look it up by mDNS.
void start(const std::string& typedHost);
void cancel();
Status status();

// The saved pairing, if any (NVS namespace "agentchan"). The token never leaves this module's callers' hands:
// it is not logged here and not shown on screen.
std::optional<stackchan::pairing::Pairing> saved();
// Erase the saved pairing (the "Use M5 cloud" path).
void forget();

// Token of the saved pairing, or "". The OTA reply must not overwrite it.
std::string pairedToken();

}  // namespace agentchan_link

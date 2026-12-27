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
    int port = 0;        // its HTTP port, once found
};

// Starts a pairing run in the background. Empty `typedHost`: look it up by mDNS.
// `brainPort` is the brain's HTTP port (pairing API), `otaPort` the voice server's (xiaozhi OTA).
// False when nothing started: a run is still going (also just after cancel()), or no memory.
bool start(const std::string& typedHost, int brainPort = stackchan::pairing::kDefaultBrainPort,
           int otaPort = stackchan::pairing::kSpeechOtaPort, const std::string& otaPath = stackchan::pairing::kDefaultOtaPath);
// Edit the server of an existing pairing without re-pairing: the token stays.
// False when there is no pairing or a field is not storable.
bool setServer(const std::string& host, int brainPort, int otaPort, const std::string& otaPath);
// Save a pairing typed by hand (the web setup page). Empty `token` keeps the saved one; there must be one
// either way. False when a field is not storable.
bool saveManual(const std::string& host, int brainPort, int otaPort, const std::string& otaPath, const std::string& token);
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

// announce/poll against the AgentChan brain (docs/PAIRING.md there).
// The transport is injected: on the robot it is esp_http_client, in tests a fake.
#pragma once
#include <functional>
#include <string>
#include "pairing_json.h"

namespace stackchan::pairing {

struct HttpResponse {
    int status = 0;  // 0 = no answer at all
    std::string body;
};
// POST `body` to `path` on the brain.
using Transport = std::function<HttpResponse(const std::string& path, const std::string& body)>;

enum class AnnounceKind { Ok, Busy, Error };
struct Announce {
    AnnounceKind kind = AnnounceKind::Error;
    std::string code, key;
    int expiresIn = 600;
    int pollEvery = 3;
};

enum class PollKind { Waiting, Ready, Gone, Error };
struct Poll {
    PollKind kind = PollKind::Error;
    std::string device, token;
};

class Client {
public:
    explicit Client(Transport t) : t_(std::move(t)) {}

    Announce announce(const std::string& label) const
    {
        Announce a;
        HttpResponse r = t_("/api/pair/announce", "{\"label\":\"" + jsonEscape(label) + "\"}");
        if (r.status == 429) { a.kind = AnnounceKind::Busy; return a; }
        if (r.status != 200) return a;
        a.code = jsonString(r.body, "code");
        a.key = jsonString(r.body, "key");
        if (a.code.size() != 6 || a.key.empty()) return a;
        for (char c : a.code)
            if (c < '0' || c > '9') return a;
        a.expiresIn = clamp(jsonInt(r.body, "expires_in", 600), 10, 900);
        a.pollEvery = clamp(jsonInt(r.body, "poll_every", 3), 1, 30);
        a.kind = AnnounceKind::Ok;
        return a;
    }

    Poll poll(const std::string& code, const std::string& key) const
    {
        Poll p;
        HttpResponse r = t_("/api/pair/poll",
                            "{\"code\":\"" + jsonEscape(code) + "\",\"key\":\"" + jsonEscape(key) + "\"}");
        if (r.status != 200) return p;
        std::string st = jsonString(r.body, "status");
        if (st == "waiting") p.kind = PollKind::Waiting;
        else if (st == "gone") p.kind = PollKind::Gone;
        else if (st == "ready") {
            p.device = jsonString(r.body, "device");
            p.token = jsonString(r.body, "token");
            if (!p.token.empty()) p.kind = PollKind::Ready;
        }
        return p;
    }

private:
    static int clamp(long v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : (int)v; }
    Transport t_;
};

}  // namespace stackchan::pairing

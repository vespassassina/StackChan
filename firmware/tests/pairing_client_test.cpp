#include <cstdlib>
#include <iostream>
#include <stackchan/pairing/pairing_client.h>

using namespace stackchan::pairing;
static void expect(bool ok, const char* l) { if (!ok) { std::cerr << "FAIL: " << l << '\n'; std::exit(1); } }

struct Fake {
    int status = 200; std::string body; std::string path, sent;
    Transport t() { return [this](const std::string& p, const std::string& b) { path = p; sent = b; return HttpResponse{status, body}; }; }
};

int main()
{
    Fake f; Client c(f.t());
    f.body = "{\"code\":\"123456\",\"key\":\"abcdef01\",\"expires_in\":600,\"poll_every\":3}";
    auto a = c.announce("stackchan-7");
    expect(a.kind == AnnounceKind::Ok && a.code == "123456" && a.key == "abcdef01" && a.expiresIn == 600 && a.pollEvery == 3, "announce ok");
    expect(f.path == "/api/pair/announce" && f.sent == "{\"label\":\"stackchan-7\"}", "announce request");
    c.announce("a\"b");
    expect(f.sent == "{\"label\":\"a\\\"b\"}", "label is escaped");

    f.status = 429; expect(c.announce("x").kind == AnnounceKind::Busy, "429 is busy");
    f.status = 0; expect(c.announce("x").kind == AnnounceKind::Error, "network error");
    f.status = 500; expect(c.announce("x").kind == AnnounceKind::Error, "500 is error");
    f.status = 200;
    for (const char* bad : {"", "nope", "{\"code\":\"12\",\"key\":\"k\"}", "{\"code\":\"123456\"}", "{\"code\":\"12345a\",\"key\":\"k\"}"}) {
        f.body = bad; expect(c.announce("x").kind == AnnounceKind::Error, bad);
    }
    f.body = "{\"code\":\"123456\",\"key\":\"k\",\"expires_in\":999999,\"poll_every\":0}";
    a = c.announce("x");
    expect(a.kind == AnnounceKind::Ok && a.expiresIn == 900 && a.pollEvery == 1, "numbers clamp");
    f.body = "{\"code\":\"123456\",\"key\":\"k\"}";
    a = c.announce("x");
    expect(a.expiresIn == 600 && a.pollEvery == 3, "defaults when absent");

    f.status = 200; f.body = "{\"status\":\"waiting\"}";
    expect(c.poll("123456", "k").kind == PollKind::Waiting, "waiting");
    expect(f.path == "/api/pair/poll" && f.sent == "{\"code\":\"123456\",\"key\":\"k\"}", "poll request");
    f.body = "{\"status\":\"gone\"}"; expect(c.poll("1", "k").kind == PollKind::Gone, "gone");
    f.body = "{\"status\":\"ready\",\"device\":\"kitchen\",\"token\":\"tok1\"}";
    auto p = c.poll("1", "k");
    expect(p.kind == PollKind::Ready && p.device == "kitchen" && p.token == "tok1", "ready");
    f.body = "{\"status\":\"ready\",\"device\":\"kitchen\"}"; expect(c.poll("1", "k").kind == PollKind::Error, "ready without token is error");
    f.body = "{\"status\":\"weird\"}"; expect(c.poll("1", "k").kind == PollKind::Error, "unknown status");
    f.status = 0; expect(c.poll("1", "k").kind == PollKind::Error, "network error on poll");
    f.status = 503; f.body = "{\"status\":\"waiting\"}"; expect(c.poll("1", "k").kind == PollKind::Error, "non-200 is error");
    std::cout << "ok\n";
}

#include <cstdlib>
#include <iostream>
#include <hal/local_api/local_api_token.h>

using namespace local_api;
static void expect(bool ok, const char* l) { if (!ok) { std::cerr << "FAIL: " << l << '\n'; std::exit(1); } }

int main()
{
    uint32_t n = 0;
    auto t     = generateToken([&] { return n++ * 2654435761u; });
    expect(t.size() == 4 && isValidToken(t), "generated token is valid");
    for (uint32_t i = 0; i < 2000; ++i) expect(isValidToken(generateToken([&] { return i * 7919u + n++; })), "always valid");
    expect(!isValidToken("AB1D") && !isValidToken("abcd") && !isValidToken("ABC") && !isValidToken("ABCDE"), "rejects bad tokens");

    expect(bearerMatches("Bearer K7QP", "K7QP"), "match");
    expect(!bearerMatches("Bearer K7QX", "K7QP"), "wrong token");
    expect(!bearerMatches("bearer K7QP", "K7QP"), "prefix case");
    expect(!bearerMatches("K7QP", "K7QP"), "no prefix");
    expect(!bearerMatches("Bearer K7QP ", "K7QP"), "trailing space");
    expect(!bearerMatches("Bearer ", "K7QP"), "empty");
    expect(!bearerMatches("Bearer K7QP", ""), "no token set never matches");

    Throttle th;
    for (int i = 0; i < 4; ++i) { th.recordFail(1000); expect(!th.locked(1000), "not locked under 5"); }
    th.recordFail(1000);
    expect(th.locked(1000) && th.locked(60999), "locked for 60 s");
    expect(!th.locked(61000), "unlocks after 60 s");
    th.recordFail(61000);
    expect(!th.locked(61000), "fresh count after lockout");
    th.recordOk();
    for (int i = 0; i < 4; ++i) th.recordFail(70000);
    expect(!th.locked(70000), "ok resets count");
    // remaining lockout, for the 429 body and the Setup page
    Throttle t2;
    expect(t2.remainingMs(5) == 0, "no lockout, nothing remaining");
    for (int i = 0; i < 5; ++i) t2.recordFail(1000);
    expect(t2.remainingMs(1000) == 60000 && t2.remainingMs(31000) == 30000 && t2.remainingMs(61000) == 0, "remaining counts down");

    // lifecycle decisions
    expect(nextAction(true, false, true) == ServerAction::Start, "start when wanted and online");
    expect(nextAction(true, false, false) == ServerAction::None, "wait for Wi-Fi");
    expect(nextAction(false, true, true) == ServerAction::Stop && nextAction(false, true, false) == ServerAction::Stop, "stop when unwanted");
    expect(nextAction(true, true, true) == ServerAction::None && nextAction(false, false, true) == ServerAction::None, "settled");
    std::cout << "ok\n";
}

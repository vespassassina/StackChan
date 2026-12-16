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
    expect(!th.recordFail(1000) && !th.recordFail(1000), "2 misses do not trip");
    expect(th.recordFail(1000), "3rd miss trips");
    th.recordOk();
    expect(!th.recordFail(2000) && !th.recordFail(2000), "ok resets count");
    expect(th.recordFail(2000), "3 in a row after reset trips");

    // lifecycle decisions
    expect(nextAction(true, false, true) == ServerAction::Start, "start when wanted and online");
    expect(nextAction(true, false, false) == ServerAction::None, "wait for Wi-Fi");
    expect(nextAction(false, true, true) == ServerAction::Stop && nextAction(false, true, false) == ServerAction::Stop, "stop when unwanted");
    expect(nextAction(true, true, true) == ServerAction::None && nextAction(false, false, true) == ServerAction::None, "settled");
    std::cout << "ok\n";
}

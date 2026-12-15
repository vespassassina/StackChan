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
    std::cout << "ok\n";
}

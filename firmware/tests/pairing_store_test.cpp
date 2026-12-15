#include <cstdlib>
#include <iostream>
#include <stackchan/pairing/pairing_json.h>
#include <stackchan/pairing/pairing_store.h>

using namespace stackchan::pairing;
static void expect(bool ok, const char* l) { if (!ok) { std::cerr << "FAIL: " << l << '\n'; std::exit(1); } }

int main()
{
    // A2: store codec
    Pairing p{"192.168.1.20", 8099, "stackchan-7", "tok_abc123"};
    auto r = decodePairing(encodePairing(p));
    expect(r && r->host == p.host && r->port == 8099 && r->label == p.label && r->token == p.token, "round trip");
    for (const char* bad : {"", "garbage", "2;h;1;l;t", "1;h;1;l", "1;h;0;l;t", "1;h;70000;l;t", "1;;80;l;t", "1;h;80;l;", "1;h;80;l;t;extra"})
        expect(!decodePairing(bad), bad);
    expect(!encodePairing(Pairing{"a;b", 80, "l", "t"}).size(), "field with separator is refused");
    expect(!encodePairing(Pairing{"h", 80, "l\n", "t"}).size(), "newline refused");
    expect(!encodePairing(Pairing{"h", 80, "l", ""}).size(), "empty token refused");
    expect(otaUrl(p) == "http://192.168.1.20:8003/xiaozhi/ota/", "ota url");
    expect(brainBase(Pairing{"h", 8080, "l", "t"}) == "http://h:8080", "brain base");

    expect(isPairedOtaUrl("http://192.168.1.20:8003/xiaozhi/ota/", p), "own ota url recognised");
    expect(!isPairedOtaUrl("http://other/ota/", p), "foreign ota url not ours");

    // json helpers
    expect(jsonString("{\"a\":\"x\",\"b\":\"y z\"}", "b") == "y z", "json string");
    expect(jsonString("{\"a\":\"x\"}", "b").empty(), "missing key");
    expect(jsonInt("{\"n\": 42,\"m\":-1}", "n", -9) == 42, "json int");
    expect(jsonInt("{\"n\":\"x\"}", "n", -9) == -9, "int default");
    expect(jsonEscape("a\"b\\c\n") == "a\\\"b\\\\c\\n", "escape");
    expect(jsonString("{\"a\":\"q\\\"r\"}", "a") == "q\"r", "unescape quote");
    std::cout << "ok\n";
}

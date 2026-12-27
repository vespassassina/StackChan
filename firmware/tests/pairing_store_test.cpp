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
    expect(otaUrl(p) == "http://192.168.1.20:8099/xiaozhi/ota/", "ota url");
    expect(brainBase(Pairing{"h", 8080, "l", "t"}) == "http://h:8080", "brain base");

    expect(kSpeechOtaPort == kDefaultBrainPort, "the brain serves OTA itself");
    expect(isPairedOtaUrl("http://192.168.1.20:8099/xiaozhi/ota/", p), "own ota url recognised");
    expect(!isPairedOtaUrl("http://other/ota/", p), "foreign ota url not ours");

    // v2: the voice (OTA) port is stored and editable; v1 strings still decode with the default
    Pairing q{"10.0.0.5", 8099, "r", "tok", 9003};
    auto r2 = decodePairing(encodePairing(q));
    expect(r2 && r2->otaPort == 9003 && r2->port == 8099 && r2->token == "tok", "v2 round trip");
    expect(otaUrl(q) == "http://10.0.0.5:9003/xiaozhi/ota/", "ota url uses ota port");
    auto old = decodePairing("1;h;8099;l;t");
    expect(old && old->otaPort == kSpeechOtaPort, "v1 defaults ota port");
    expect(!decodePairing("2;h;8099;0;l;t") && !decodePairing("2;h;8099;70000;l;t") && !decodePairing("2;h;8099;x;l;t"), "bad v2 port");
    expect(parsePort("", 8003) == 8003, "empty port -> default");
    expect(parsePort("9003", 8003) == 9003, "port parsed");
    expect(parsePort("0", 8003) == 0 && parsePort("65536", 8003) == 0 && parsePort("80a", 8003) == 0, "bad port -> 0");
    expect(isPairedOtaUrl("http://10.0.0.5:9003/xiaozhi/ota/", q), "own ota url with custom port");

    // v3: the OTA path is stored and editable; v1 and v2 strings keep the default path
    Pairing t{"10.0.0.5", 8099, "r", "tok", 9003, "/ota/v2/"};
    auto r3 = decodePairing(encodePairing(t));
    expect(r3 && r3->otaPath == "/ota/v2/" && r3->otaPort == 9003, "v3 round trip");
    expect(otaUrl(t) == "http://10.0.0.5:9003/ota/v2/", "ota url uses custom path");
    expect(decodePairing("2;h;8099;9003;l;t")->otaPath == kDefaultOtaPath, "v2 defaults path");
    expect(decodePairing("1;h;8099;l;t")->otaPath == kDefaultOtaPath, "v1 defaults path");
    expect(!encodePairing(Pairing{"h", 80, "l", "t", 80, "no-slash"}).size(), "path must start with /");
    expect(!encodePairing(Pairing{"h", 80, "l", "t", 80, "/a b"}).size(), "path with space refused");
    expect(!decodePairing("3;h;8099;9003;;l;t"), "empty path refused");
    expect(normalizePath("") == kDefaultOtaPath, "empty path -> default");
    expect(normalizePath("xiaozhi/ota/") == "/xiaozhi/ota/", "slash added");
    expect(normalizePath("/x/") == "/x/", "path kept");
    expect(otaUrl(p) == "http://192.168.1.20:8099/xiaozhi/ota/", "default url unchanged");

    // json helpers
    expect(jsonString("{\"a\":\"x\",\"b\":\"y z\"}", "b") == "y z", "json string");
    expect(jsonString("{\"a\":\"x\"}", "b").empty(), "missing key");
    expect(jsonInt("{\"n\": 42,\"m\":-1}", "n", -9) == 42, "json int");
    expect(jsonInt("{\"n\":\"x\"}", "n", -9) == -9, "int default");
    expect(jsonEscape("a\"b\\c\n") == "a\\\"b\\\\c\\n", "escape");
    expect(jsonString("{\"a\":\"q\\\"r\"}", "a") == "q\"r", "unescape quote");
    std::cout << "ok\n";
}

#include <cassert>
#include <cstdio>
#include <stackchan/websetup/web_setup_core.h>

using namespace stackchan::websetup;

int main()
{
    // key: 8 symbols from the Local API alphabet
    uint32_t n = 0;
    std::string k = generateKey([&] { return n += 7; });
    assert(k.size() == kKeyLen);
    for (char c : k) assert(local_api::kAlphabet.find(c) != std::string_view::npos);

    // session: right key passes, 3 wrong in a row lock, then even the right key is refused
    Session s("ABCD2345");
    assert(s.check("ABCD2345") == Auth::Ok);
    assert(s.check("nope") == Auth::Bad);
    assert(s.check("ABCD2345") == Auth::Ok);  // a pass resets the count
    assert(s.check("x") == Auth::Bad);
    assert(s.check("y") == Auth::Bad);
    assert(!s.locked());
    assert(s.check("z") == Auth::Locked);
    assert(s.locked());
    assert(s.check("ABCD2345") == Auth::Locked);
    // empty and different-length keys are bad, not a crash
    Session t("ABCD2345");
    assert(t.check("") == Auth::Bad);
    assert(t.check("ABCD234") == Auth::Bad);

    // ota url (D-084)
    assert(otaUrlOk("http://192.168.2.6:8003/xiaozhi/ota/"));
    assert(otaUrlOk("https://api.tenclass.net/xiaozhi/ota/"));
    assert(!otaUrlOk("ws://192.168.2.6:8000/"));
    assert(!otaUrlOk("http://"));
    assert(!otaUrlOk("https://"));
    assert(!otaUrlOk("http://a b/"));
    assert(!otaUrlOk("http://h;x/"));
    assert(!otaUrlOk(""));

    // voice url
    assert(voiceUrlOk("ws://192.168.2.6:8000/xiaozhi/v1/"));
    assert(voiceUrlOk("wss://api.tenclass.net/xiaozhi/v1/"));
    assert(!voiceUrlOk("http://x/"));
    assert(!voiceUrlOk("ws://"));
    assert(!voiceUrlOk("ws://a b/"));
    assert(!voiceUrlOk(""));
    assert(!voiceUrlOk(std::string("ws://h/") + std::string(300, 'a')));
    assert(!voiceUrlOk("ws://h;x/"));

    // token: empty ok for voice (server may have none), no spaces/control, <=128
    assert(voiceTokenOk(""));
    assert(voiceTokenOk("abc-DEF_123"));
    assert(!voiceTokenOk("a b"));
    assert(!voiceTokenOk(std::string(129, 'a')));
    assert(!voiceTokenOk("a;b"));

    // bearer prefix rule used by the websocket client
    assert(bearer("abc") == "Bearer abc");
    assert(bearer("Bearer abc") == "Bearer abc");
    assert(bearer("Basic abc") == "Basic abc");

    // host: letters, digits, dot, dash only
    assert(hostOk("192.168.2.6"));
    assert(hostOk("brain.local"));
    assert(!hostOk(""));
    assert(!hostOk("a/b"));
    assert(!hostOk("a b"));
    assert(!hostOk("a:80"));

    std::puts("ok");
    // D-059: the key is kept across visits. A saved key is reused; a missing or malformed one is replaced.
    uint32_t m = 0;
    auto gen = [&] { return m += 5; };
    assert(keyFor("ABCD2345", gen) == "ABCD2345");
    const std::string fresh = keyFor("", gen);
    assert(fresh.size() == kKeyLen && fresh != "ABCD2345");
    assert(keyFor("abc", gen).size() == kKeyLen);        // too short
    assert(keyFor("ABCD234O", gen) != "ABCD234O");       // O is not in the alphabet
    assert(keyFor("ABCD23456", gen) != "ABCD23456");     // too long
    return 0;
}

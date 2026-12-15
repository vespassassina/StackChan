#include <stackchan/net/static_ip.h>
#include <cassert>
#include <cstdio>
using namespace stackchan::net;

int main()
{
    uint32_t v = 0;
    assert(parseIpv4("192.168.2.188", &v) && v == 0xC0A802BCu);
    assert(!parseIpv4("", &v));
    assert(!parseIpv4("192.168.2", &v));
    assert(!parseIpv4("192.168.2.256", &v));
    assert(!parseIpv4("192.168.2.1.5", &v));
    assert(!parseIpv4("192..2.1", &v));
    assert(!parseIpv4("a.b.c.d", &v));
    assert(!parseIpv4("01.2.3.4x", &v));

    assert(maskOk(0xFFFFFF00u));
    assert(maskOk(0xFFFFFFFCu));
    assert(!maskOk(0xFF00FF00u));
    assert(!maskOk(0));
    assert(!maskOk(0xFFFFFFFFu));

    StaticIp c{true, "192.168.2.50", "255.255.255.0", "192.168.2.1", "192.168.2.1"};
    assert(valid(c));
    // round trip
    auto d = decode(encode(c));
    assert(d && d->enabled && d->ip == c.ip && d->mask == c.mask && d->gw == c.gw && d->dns == c.dns);
    // empty dns is allowed (falls back to the gateway)
    StaticIp e{true, "10.0.0.5", "255.0.0.0", "10.0.0.1", ""};
    assert(valid(e));
    assert(decode(encode(e)) && decode(encode(e))->dns.empty());
    // bad ones
    StaticIp bad = c; bad.ip = "192.168.2.999"; assert(!valid(bad));
    bad = c; bad.mask = "255.0.255.0"; assert(!valid(bad));
    bad = c; bad.gw = "192.168.3.1"; assert(!valid(bad));          // gateway off the subnet
    bad = c; bad.gw = c.ip; assert(!valid(bad));                    // gateway is the robot itself
    bad = c; bad.ip = "192.168.2.255"; assert(!valid(bad));         // broadcast
    bad = c; bad.ip = "192.168.2.0"; assert(!valid(bad));           // network address
    bad = c; bad.dns = "x"; assert(!valid(bad));
    assert(!encode(bad).size());
    assert(!decode(""));
    assert(!decode("junk"));
    assert(!decode("1;192.168.2.50;255.255.255.0;192.168.9.1;")); // invalid cfg not accepted
    // disabled config is always "valid" and means DHCP
    StaticIp off{};
    assert(!off.enabled && valid(off));
    auto o = decode(encode(off));
    assert(o && !o->enabled);

    puts("ok");
}

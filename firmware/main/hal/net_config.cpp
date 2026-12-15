#include "net_config.h"
#include <esp_event.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <lwip/ip4_addr.h>
#include <nvs.h>
#include <cstring>

namespace net_config {
using stackchan::net::StaticIp;
namespace {
constexpr const char* TAG = "net_config";
constexpr const char* NS  = "netcfg";

esp_netif_t* sta() { return esp_netif_get_handle_from_ifkey("WIFI_STA_DEF"); }

uint32_t be(uint32_t host) { return lwip_htonl(host); }

void applyStatic(const StaticIp& c)
{
    esp_netif_t* n = sta();
    if (!n) { ESP_LOGW(TAG, "no station netif; fixed IP not applied (DHCP stays)"); return; }
    uint32_t ip = 0, mask = 0, gw = 0, dns = 0;
    stackchan::net::parseIpv4(c.ip, &ip);
    stackchan::net::parseIpv4(c.mask, &mask);
    stackchan::net::parseIpv4(c.gw, &gw);
    if (!c.dns.empty()) stackchan::net::parseIpv4(c.dns, &dns); else dns = gw;
    esp_netif_dhcpc_stop(n);
    esp_netif_ip_info_t info{};
    info.ip.addr      = be(ip);
    info.netmask.addr = be(mask);
    info.gw.addr      = be(gw);
    if (esp_netif_set_ip_info(n, &info) != ESP_OK) { ESP_LOGW(TAG, "set_ip_info failed; DHCP stays"); esp_netif_dhcpc_start(n); return; }
    esp_netif_dns_info_t d{};
    d.ip.type      = ESP_IPADDR_TYPE_V4;
    d.ip.u_addr.ip4.addr = be(dns);
    esp_netif_set_dns_info(n, ESP_NETIF_DNS_MAIN, &d);
    ESP_LOGI(TAG, "fixed IP %s gw %s", c.ip.c_str(), c.gw.c_str());
}

void onStaStart(void*, esp_event_base_t, int32_t, void*)
{
    StaticIp c = saved();
    if (c.enabled) applyStatic(c);
}

std::string ip4str(uint32_t netorder)
{
    char b[16];
    esp_ip4_addr_t a{netorder};
    snprintf(b, sizeof b, IPSTR, IP2STR(&a));
    return b;
}
}  // namespace

void install()
{
    esp_event_loop_create_default();  // already there is fine
    esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_START, &onStaStart, nullptr);
}

StaticIp saved()
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return {};
    char buf[96] = {0};
    size_t len   = sizeof buf;
    StaticIp out;
    if (nvs_get_str(h, "c", buf, &len) == ESP_OK) {
        if (auto d = stackchan::net::decode(buf)) out = *d;
        else ESP_LOGW(TAG, "saved fixed IP is not valid; using DHCP");
    }
    nvs_close(h);
    return out;
}

std::optional<StaticIp> current()
{
    esp_netif_t* n = sta();
    esp_netif_ip_info_t info{};
    if (!n || esp_netif_get_ip_info(n, &info) != ESP_OK || info.ip.addr == 0) return std::nullopt;
    StaticIp c;
    c.enabled = true;
    c.ip      = ip4str(info.ip.addr);
    c.mask    = ip4str(info.netmask.addr);
    c.gw      = ip4str(info.gw.addr);
    esp_netif_dns_info_t d{};
    if (esp_netif_get_dns_info(n, ESP_NETIF_DNS_MAIN, &d) == ESP_OK && d.ip.u_addr.ip4.addr != 0) c.dns = ip4str(d.ip.u_addr.ip4.addr);
    return c;
}

static bool store(const std::string& enc)
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) { ESP_LOGW(TAG, "cannot open NVS; network setting not saved"); return false; }
    bool ok = nvs_set_str(h, "c", enc.c_str()) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

bool setStatic(const StaticIp& c)
{
    std::string enc = stackchan::net::encode(c);
    if (enc.empty() || !c.enabled || !store(enc)) return false;
    applyStatic(c);
    esp_wifi_disconnect();  // the station reconnects on its own and comes back with the new address
    return true;
}

void useDhcp()
{
    store("0");
    if (esp_netif_t* n = sta()) esp_netif_dhcpc_start(n);
    esp_wifi_disconnect();
    ESP_LOGI(TAG, "DHCP on");
}

}  // namespace net_config

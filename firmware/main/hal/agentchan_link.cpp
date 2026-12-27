#include "agentchan_link.h"
#include <stackchan/pairing/pairing_machine.h>
#include <esp_http_client.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <mdns.h>
#include <nvs.h>
#include <memory>
#include <mutex>
#include <settings.h>

namespace sp = stackchan::pairing;
static const char* TAG = "agentchan";
static const char* NS  = "agentchan";

namespace agentchan_link {
namespace {

std::mutex g_mtx;
Status g_status;
bool g_cancel  = false;
bool g_running = false;

long nowS() { return (long)(esp_timer_get_time() / 1000000); }

void setStatus(const Status& s)
{
    std::lock_guard<std::mutex> l(g_mtx);
    g_status = s;
}
bool cancelled()
{
    std::lock_guard<std::mutex> l(g_mtx);
    return g_cancel;
}

// First IPv4 answer for _agentchan._tcp, or nullopt after ~3 s.
std::optional<std::pair<std::string, int>> discover()
{
    esp_err_t e = mdns_init();
    if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) {
        ESP_LOGW(TAG, "mDNS init failed (%s)", esp_err_to_name(e));
        return std::nullopt;
    }
    mdns_result_t* res = nullptr;
    if (mdns_query_ptr("_agentchan", "_tcp", 3000, 4, &res) != ESP_OK || !res) return std::nullopt;
    std::optional<std::pair<std::string, int>> out;
    for (mdns_result_t* r = res; r && !out; r = r->next) {
        for (mdns_ip_addr_t* a = r->addr; a; a = a->next) {
            if (a->addr.type != ESP_IPADDR_TYPE_V4) continue;
            char ip[16];
            esp_ip4addr_ntoa(&a->addr.u_addr.ip4, ip, sizeof ip);
            out = std::make_pair(std::string(ip), (int)r->port);
            break;
        }
    }
    mdns_query_results_free(res);
    return out;
}

sp::HttpResponse post(const std::string& host, int port, const std::string& path, const std::string& body)
{
    sp::HttpResponse out;
    std::string url = "http://" + host + ":" + std::to_string(port) + path;
    esp_http_client_config_t cfg = {};
    cfg.url        = url.c_str();
    cfg.method     = HTTP_METHOD_POST;
    cfg.timeout_ms = 4000;
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return out;
    esp_http_client_set_header(c, "Content-Type", "application/json");
    if (esp_http_client_open(c, (int)body.size()) == ESP_OK) {
        if (esp_http_client_write(c, body.data(), (int)body.size()) >= 0) {
            esp_http_client_fetch_headers(c);
            out.status = esp_http_client_get_status_code(c);
            char buf[512];
            int n;
            while (out.body.size() < 2048 && (n = esp_http_client_read(c, buf, sizeof buf)) > 0) out.body.append(buf, n);
        }
        esp_http_client_close(c);
    }
    esp_http_client_cleanup(c);
    return out;
}

void save(const sp::Pairing& p)
{
    std::string enc = sp::encodePairing(p);
    if (enc.empty()) { ESP_LOGW(TAG, "pairing not saved: a field is not storable"); return; }
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) { ESP_LOGW(TAG, "cannot open NVS; pairing not saved"); return; }
    nvs_set_str(h, "p", enc.c_str());
    nvs_commit(h);
    nvs_close(h);
}

// Point the xiaozhi client at the paired brain. Saves a user-set OTA address
// first so "Use M5 cloud" can put it back. Writes nothing the M5 path needs.
// `hadPairing`: an earlier pairing already owns ota_url, so it is not the M5 address to restore.
void activate(const sp::Pairing& p, bool hadPairing)
{
    Settings wifi("wifi", true);
    std::string cur = wifi.GetString("ota_url");
    Settings mine(NS, true);
    if (!hadPairing && !cur.empty() && !sp::isPairedOtaUrl(cur, p)) mine.SetString("prev_ota", cur);
    wifi.SetString("ota_url", sp::otaUrl(p));
    Settings ws("websocket", true);
    ws.SetString("token", p.token);
}

struct Args {
    std::string host;
    int port, otaPort;
    std::string otaPath;
};

void task(void* arg)
{
    std::unique_ptr<Args> a(static_cast<Args*>(arg));
    std::string host = a->host;
    int port         = a->port;
    int otaPort      = a->otaPort;
    std::string otaPath = a->otaPath;

    Status s;
    s.step = Step::Searching;
    setStatus(s);
    if (host.empty()) {
        auto f = discover();
        if (f) { host = f->first; port = f->second; otaPort = sp::kSpeechOtaPort; otaPath = sp::kDefaultOtaPath; }
    }
    if (host.empty() || cancelled()) {
        s.step = cancelled() ? Step::Idle : Step::NotFound;
        setStatus(s);
        {
            std::lock_guard<std::mutex> l(g_mtx);
            g_running = false;
        }
        vTaskDelete(nullptr);
        return;
    }
    s.host = host;
    s.port = port;
    ESP_LOGI(TAG, "brain at %s:%d", host.c_str(), port);

    sp::Client client([&](const std::string& path, const std::string& body) { return post(host, port, path, body); });
    sp::Machine m;
    m.start(nowS());
    std::string label = "stackchan";
    while (!cancelled()) {
        long t = nowS();
        switch (m.next(t)) {
            case sp::Action::Announce: m.onAnnounce(client.announce(label), nowS()); break;
            case sp::Action::Poll: m.onPoll(client.poll(m.code(), m.key()), nowS()); break;
            case sp::Action::None: break;
        }
        s.code.clear();
        switch (m.phase()) {
            case sp::Phase::Waiting: s.step = Step::Waiting; s.code = m.code(); break;
            case sp::Phase::Paired:
                {
                    sp::Pairing np{host, port, m.device(), m.token(), otaPort, otaPath};
                    bool had = saved().has_value();
                    save(np);
                    activate(np, had);
                }
                s.step = Step::Paired; s.device = m.device();
                break;
            case sp::Phase::Failed:
                s.step = Step::Failed;
                s.why = m.failure() == sp::Failure::Busy ? Why::Busy
                      : m.failure() == sp::Failure::Expired ? Why::Expired : Why::Unreachable;
                break;
            default: s.step = Step::Searching; break;
        }
        setStatus(s);
        if (m.phase() == sp::Phase::Paired || m.phase() == sp::Phase::Failed) break;
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    if (cancelled()) { s = Status(); setStatus(s); }
    {
        std::lock_guard<std::mutex> l(g_mtx);
        g_running = false;
    }
    vTaskDelete(nullptr);
}

}  // namespace

bool start(const std::string& typedHost, int brainPort, int otaPort, const std::string& otaPath)
{
    {
        std::lock_guard<std::mutex> l(g_mtx);
        if (g_running) return false;
        g_running     = true;
        g_cancel      = false;
        g_status      = Status();
        g_status.step = Step::Searching;  // a status() read before the task runs must not see Idle
    }
    auto* arg = new Args{typedHost, brainPort, otaPort, otaPath};
    if (xTaskCreate(task, "agentchan_pair", 8192, arg, 4, nullptr) != pdPASS) {
        delete arg;
        std::lock_guard<std::mutex> l(g_mtx);
        g_running = false;
        g_status.step = Step::Failed;
        g_status.why  = Why::Unreachable;
        return false;
    }
    return true;
}

bool setServer(const std::string& host, int brainPort, int otaPort, const std::string& otaPath)
{
    auto cur = saved();
    if (!cur) return false;
    sp::Pairing np = *cur;
    np.host        = host;
    np.port        = brainPort;
    np.otaPort     = otaPort;
    np.otaPath     = sp::normalizePath(otaPath);
    if (sp::encodePairing(np).empty()) return false;
    save(np);
    activate(np, true);
    ESP_LOGI(TAG, "server edited: %s brain %d voice %d", host.c_str(), brainPort, otaPort);
    return true;
}

bool saveManual(const std::string& host, int brainPort, int otaPort, const std::string& otaPath, const std::string& token)
{
    auto cur = saved();
    sp::Pairing np = cur ? *cur : sp::Pairing{};
    np.host    = host;
    np.port    = brainPort;
    np.otaPort = otaPort;
    np.otaPath = sp::normalizePath(otaPath);
    if (!token.empty()) np.token = token;
    if (np.label.empty()) np.label = "web setup";
    if (np.token.empty() || sp::encodePairing(np).empty()) return false;
    save(np);
    activate(np, cur.has_value());
    ESP_LOGI(TAG, "pairing saved from web setup: %s", host.c_str());
    return true;
}

void cancel()
{
    std::lock_guard<std::mutex> l(g_mtx);
    g_cancel = true;
}

Status status()
{
    std::lock_guard<std::mutex> l(g_mtx);
    return g_status;
}

std::optional<sp::Pairing> saved()
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return std::nullopt;
    char buf[240];
    size_t len = sizeof buf;
    std::optional<sp::Pairing> out;
    if (nvs_get_str(h, "p", buf, &len) == ESP_OK) out = sp::decodePairing(buf);
    nvs_close(h);
    return out;
}

void forget()
{
    // Back to the M5 cloud: restore the previous OTA address (or the build
    // default), drop the token. The next OTA check re-fills websocket url/token.
    Settings mine(NS, true);
    std::string prev = mine.GetString("prev_ota");
    Settings wifi("wifi", true);
    if (prev.empty()) wifi.EraseKey("ota_url"); else wifi.SetString("ota_url", prev);
    Settings ws("websocket", true);
    ws.EraseKey("token");
    mine.EraseKey("prev_ota");
    mine.EraseKey("p");
}

std::string pairedToken()
{
    auto p = saved();
    return p ? p->token : std::string();
}

}  // namespace agentchan_link

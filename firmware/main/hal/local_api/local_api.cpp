/*
 * Optional LAN endpoint for the robot's MCP tools. See local_api.h.
 */
#include "local_api.h"
#include "local_api_token.h"
#include <esp_http_server.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <hal/board/hal_bridge.h>
#include <mcp_server.h>
#include <nvs.h>
#include <cJSON.h>
#include <atomic>
#include <memory>
#include <mutex>

namespace local_api {
namespace {
constexpr const char* TAG       = "LocalApi";
constexpr const char* NS        = "localapi";
constexpr int kPort             = 8080;
constexpr size_t kMaxBody       = 2048;
constexpr int kToolTimeoutMs    = 10000;

std::atomic<bool> s_enabled{false};
std::atomic<bool> s_tripped{false};  // switched off by 3 bad tokens; the server stays up to say so until Setup turns it on
std::mutex s_mutex;  // guards s_token and s_throttle: the HTTP task and the Setup page both touch them
std::string s_token;
Throttle s_throttle;
httpd_handle_t s_server = nullptr;  // only the lifecycle worker touches it
std::atomic<bool> s_worker{false};

uint32_t nowMs() { return (uint32_t)(esp_timer_get_time() / 1000); }

void load()
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return;
    uint8_t en = 0, trip = 0;
    nvs_get_u8(h, "en", &en);
    nvs_get_u8(h, "trip", &trip);
    char buf[8] = {};
    size_t len  = sizeof(buf);
    if (nvs_get_str(h, "tok", buf, &len) == ESP_OK && isValidToken(buf)) s_token = buf;
    nvs_close(h);
    s_enabled = en && !s_token.empty();
    s_tripped = trip && !s_enabled;
}

// The Setup page runs in the Launcher, where nothing calls startIfEnabled(). Load lazily, so the page
// shows the stored state and a toggle does not mint a new token over the saved one.
void ensureLoaded()
{
    static std::once_flag once;
    std::call_once(once, [] { load(); });
}

void save()
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) {
        ESP_LOGW(TAG, "cannot open NVS; setting not saved");
        return;
    }
    nvs_set_u8(h, "en", s_enabled ? 1 : 0);
    nvs_set_u8(h, "trip", s_tripped ? 1 : 0);
    nvs_set_str(h, "tok", s_token.c_str());
    nvs_commit(h);
    nvs_close(h);
}

esp_err_t fail(httpd_req_t* req, const char* status, const char* body)
{
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, body);
}

struct Pending {
    SemaphoreHandle_t done = xSemaphoreCreateBinary();
    std::string reply;
    ~Pending() { vSemaphoreDelete(done); }
};

void ensureWorker();

esp_err_t mcpHandler(httpd_req_t* req)
{
    char auth[32] = {};
    const bool haveAuth = httpd_req_get_hdr_value_str(req, "Authorization", auth, sizeof(auth)) == ESP_OK;
    bool tripped = false;
    if (s_tripped && !s_enabled)
        return fail(req, "403 Forbidden",
                    "{\"error\":\"local api disabled after 3 bad tokens\",\"fix\":\"turn it on again in Setup > Network API on the robot\"}");
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        const uint32_t now = nowMs();
        if (s_throttle.locked(now)) {
            const uint32_t secs = (s_throttle.remainingMs(now) + 999) / 1000;
            static char retry[12];  // header values must outlive the send; the server handles one request at a time
            snprintf(retry, sizeof retry, "%u", (unsigned)secs);
            httpd_resp_set_hdr(req, "Retry-After", retry);
            char body[64];
            snprintf(body, sizeof body, "{\"error\":\"locked\",\"retry_after_s\":%u}", (unsigned)secs);
            return fail(req, "429 Too Many Requests", body);
        }
        if (!haveAuth || !bearerMatches(auth, s_token)) {
            tripped = s_throttle.recordFail(now);
            ESP_LOGW(TAG, "rejected request: bad token");
            if (!tripped) return fail(req, "401 Unauthorized", "{\"error\":\"bad token\"}");
            // 3 wrong tokens: switch the API off. The owner turns it on again in Setup, which makes a new token.
            s_enabled = false;
            s_tripped = true;
            save();
            ESP_LOGW(TAG, "3 bad tokens: Local API disabled");
        }
        s_throttle.recordOk();
    }
    if (tripped) {
        return fail(req, "403 Forbidden",
                    "{\"error\":\"local api disabled after 3 bad tokens\",\"fix\":\"turn it on again in Setup > Network API on the robot\"}");
    }

    if (req->content_len == 0 || req->content_len > kMaxBody) return fail(req, "400 Bad Request", "{\"error\":\"body size\"}");
    std::string body(req->content_len, '\0');
    for (size_t got = 0; got < body.size();) {
        int n = httpd_req_recv(req, &body[got], body.size() - got);
        if (n <= 0) return fail(req, "400 Bad Request", "{\"error\":\"read\"}");
        got += n;
    }

    const Reply r = runRpc(body);
    if (r.status == 200) {
        httpd_resp_set_type(req, "application/json");
        return httpd_resp_sendstr(req, r.body.c_str());
    }
    const char* status = r.status == 403   ? "403 Forbidden"
                         : r.status == 405 ? "405 Method Not Allowed"
                         : r.status == 504 ? "504 Gateway Timeout"
                                           : "400 Bad Request";
    return fail(req, status, r.body.c_str());
}

bool haveIp()
{
    auto* netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t ip{};
    return netif && esp_netif_get_ip_info(netif, &ip) == ESP_OK && ip.ip.addr != 0;
}

void startServer()
{
    if (s_server) return;
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.server_port    = kPort;
    cfg.stack_size     = 12288;
    cfg.max_open_sockets = 3;
    cfg.lru_purge_enable = true;
    if (httpd_start(&s_server, &cfg) != ESP_OK) {
        s_server = nullptr;
        ESP_LOGW(TAG, "httpd_start failed");
        return;
    }
    httpd_uri_t uri{};
    uri.uri     = "/mcp";
    uri.method  = HTTP_POST;
    uri.handler = mcpHandler;
    httpd_register_uri_handler(s_server, &uri);
    ESP_LOGI(TAG, "listening on :%d /mcp", kPort);
}

void stopServer()
{
    if (s_server) {
        httpd_stop(s_server);
        s_server = nullptr;
        ESP_LOGI(TAG, "stopped");
    }
}

// One worker drives the server to the wanted state. It starts when the setting changes and ends once both the
// setting and the server are off, so a quick off/on cannot leave a stop racing a start.
void workerLoop(void*)
{
    for (;;) {
        switch (nextAction(s_enabled || s_tripped, s_server != nullptr, haveIp())) {
            case ServerAction::Start: startServer(); break;
            case ServerAction::Stop: stopServer(); break;
            case ServerAction::None:
                if (!s_enabled && !s_tripped && !s_server) {
                    s_worker = false;
                    // A toggle may have landed between the check and the flag: take the job back if so.
                    if ((!s_enabled && !s_tripped && !s_server) || s_worker.exchange(true)) {
                        vTaskDelete(nullptr);
                        return;
                    }
                }
        }
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

void ensureWorker()
{
    if (!s_worker.exchange(true)) xTaskCreate(workerLoop, "local_api", 4096, nullptr, 3, nullptr);
}
}  // namespace

Reply runRpc(const std::string& body)
{
    // Only tools/list and tools/call, with a numeric id. "initialize" would let a client repoint the camera's
    // vision URL, and the photo tool sends images to the cloud, so neither is reachable here.
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> json(cJSON_Parse(body.c_str()), cJSON_Delete);
    auto* method = json ? cJSON_GetObjectItem(json.get(), "method") : nullptr;
    auto* id     = json ? cJSON_GetObjectItem(json.get(), "id") : nullptr;
    if (!cJSON_IsString(method) || !cJSON_IsNumber(id)) return {400, "{\"error\":\"need jsonrpc method and numeric id\"}"};
    std::string m = method->valuestring;
    if (m != "tools/list" && m != "tools/call") return {405, "{\"error\":\"only tools/list and tools/call\"}"};
    if (m == "tools/call") {
        auto* params = cJSON_GetObjectItem(json.get(), "params");
        auto* name   = cJSON_IsObject(params) ? cJSON_GetObjectItem(params, "name") : nullptr;
        const std::string n = cJSON_IsString(name) ? name->valuestring : "";
        if (n == "self.camera.take_photo")
            return {403, "{\"error\":\"take_photo is not available locally\"}"};
        // A 4-symbol token must not be able to reboot the robot or point it at another firmware or asset URL.
        if (n == "self.reboot" || n == "self.upgrade_firmware" || n == "self.assets.set_download_url")
            return {403, "{\"error\":\"this tool is not available locally\"}"};
    }

    auto pending = std::make_shared<Pending>();
    // Run tools on this task, so the API answers in every app, not only while the voice app's main loop runs.
    McpServer::SetInlineCalls(true);
    McpServer::GetInstance().ParseMessage(body, [pending](const std::string& r) {
        pending->reply = r;
        xSemaphoreGive(pending->done);
    });
    if (xSemaphoreTake(pending->done, pdMS_TO_TICKS(kToolTimeoutMs)) != pdTRUE)
        return {504, "{\"error\":\"tool did not answer\"}"};
    return {200, pending->reply};
}

bool enabled()
{
    ensureLoaded();
    return s_enabled;
}

std::string token()
{
    ensureLoaded();
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_enabled ? s_token : std::string();
}

bool tripped()
{
    ensureLoaded();
    return s_tripped && !s_enabled;
}

int lockedSeconds()
{
    std::lock_guard<std::mutex> lock(s_mutex);
    return (int)((s_throttle.remainingMs(nowMs()) + 999) / 1000);
}

std::string address()
{
    auto* netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t ip{};
    if (!netif || esp_netif_get_ip_info(netif, &ip) != ESP_OK || ip.ip.addr == 0) return {};
    char b[32];
    snprintf(b, sizeof(b), IPSTR ":%d", IP2STR(&ip.ip), kPort);
    return b;
}

void setEnabled(bool on)
{
    ensureLoaded();
    if (on == s_enabled && !(s_tripped && !on)) return;
    s_tripped = false;
    if (on) {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_token = generateToken([] { return esp_random(); });
        s_throttle.recordOk();
        s_enabled = true;
        save();
    } else {
        s_enabled = false;
        std::lock_guard<std::mutex> lock(s_mutex);
        save();
    }
    ensureWorker();  // starts or stops the server off this thread; httpd_stop must not run under the LVGL lock
}

void startIfEnabled()
{
    ensureLoaded();
    if (s_enabled) ensureWorker();
}

}  // namespace local_api

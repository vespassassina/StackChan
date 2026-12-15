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
#include <mcp_server.h>
#include <nvs.h>
#include <cJSON.h>
#include <atomic>
#include <memory>

namespace local_api {
namespace {
constexpr const char* TAG       = "LocalApi";
constexpr const char* NS        = "localapi";
constexpr int kPort             = 8080;
constexpr size_t kMaxBody       = 2048;
constexpr int kToolTimeoutMs    = 10000;

std::atomic<bool> s_enabled{false};
std::string s_token;
httpd_handle_t s_server = nullptr;
std::atomic<bool> s_starting{false};
Throttle s_throttle;

uint32_t nowMs() { return (uint32_t)(esp_timer_get_time() / 1000); }

void load()
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return;
    uint8_t en = 0;
    nvs_get_u8(h, "en", &en);
    char buf[8] = {};
    size_t len  = sizeof(buf);
    if (nvs_get_str(h, "tok", buf, &len) == ESP_OK && isValidToken(buf)) s_token = buf;
    nvs_close(h);
    s_enabled = en && !s_token.empty();
}

void save()
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) {
        ESP_LOGW(TAG, "cannot open NVS; setting not saved");
        return;
    }
    nvs_set_u8(h, "en", s_enabled ? 1 : 0);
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

esp_err_t mcpHandler(httpd_req_t* req)
{
    if (s_throttle.locked(nowMs())) return fail(req, "429 Too Many Requests", "{\"error\":\"locked, retry in 60 s\"}");

    char auth[32] = {};
    if (httpd_req_get_hdr_value_str(req, "Authorization", auth, sizeof(auth)) != ESP_OK ||
        !bearerMatches(auth, s_token)) {
        s_throttle.recordFail(nowMs());
        ESP_LOGW(TAG, "rejected request: bad token");
        return fail(req, "401 Unauthorized", "{\"error\":\"bad token\"}");
    }
    s_throttle.recordOk();

    if (req->content_len == 0 || req->content_len > kMaxBody) return fail(req, "400 Bad Request", "{\"error\":\"body size\"}");
    std::string body(req->content_len, '\0');
    for (size_t got = 0; got < body.size();) {
        int n = httpd_req_recv(req, &body[got], body.size() - got);
        if (n <= 0) return fail(req, "400 Bad Request", "{\"error\":\"read\"}");
        got += n;
    }

    // Only tools/list and tools/call, with a numeric id. "initialize" would let a client repoint the camera's
    // vision URL, and the photo tool sends images to the cloud, so neither is reachable here.
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> json(cJSON_Parse(body.c_str()), cJSON_Delete);
    auto* method = json ? cJSON_GetObjectItem(json.get(), "method") : nullptr;
    auto* id     = json ? cJSON_GetObjectItem(json.get(), "id") : nullptr;
    if (!cJSON_IsString(method) || !cJSON_IsNumber(id)) return fail(req, "400 Bad Request", "{\"error\":\"need jsonrpc method and numeric id\"}");
    std::string m = method->valuestring;
    if (m != "tools/list" && m != "tools/call") return fail(req, "405 Method Not Allowed", "{\"error\":\"only tools/list and tools/call\"}");
    if (m == "tools/call") {
        auto* params = cJSON_GetObjectItem(json.get(), "params");
        auto* name   = cJSON_IsObject(params) ? cJSON_GetObjectItem(params, "name") : nullptr;
        if (cJSON_IsString(name) && std::string(name->valuestring) == "self.camera.take_photo")
            return fail(req, "403 Forbidden", "{\"error\":\"take_photo is not available locally\"}");
    }

    auto pending = std::make_shared<Pending>();
    McpServer::GetInstance().ParseMessage(body, [pending](const std::string& r) {
        pending->reply = r;
        xSemaphoreGive(pending->done);
    });
    if (xSemaphoreTake(pending->done, pdMS_TO_TICKS(kToolTimeoutMs)) != pdTRUE)
        return fail(req, "504 Gateway Timeout", "{\"error\":\"tool did not answer\"}");
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, pending->reply.c_str());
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
    cfg.stack_size     = 8192;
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

// Wi-Fi may not be up at boot (or after enabling): wait for an address, then listen.
void launchWhenOnline()
{
    if (s_starting.exchange(true)) return;
    xTaskCreate(
        [](void*) {
            while (s_enabled && !haveIp()) vTaskDelay(pdMS_TO_TICKS(2000));
            if (s_enabled) startServer();
            s_starting = false;
            vTaskDelete(nullptr);
        },
        "local_api", 4096, nullptr, 3, nullptr);
}
}  // namespace

bool enabled() { return s_enabled; }

std::string token() { return s_enabled ? s_token : std::string(); }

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
    if (on == s_enabled) return;
    if (on) {
        s_token   = generateToken([] { return esp_random(); });
        s_enabled = true;
        save();
        launchWhenOnline();
    } else {
        s_enabled = false;
        save();
        // httpd_stop waits for a running handler, and that handler may need the LVGL lock the caller holds.
        xTaskCreate([](void*) { stopServer(); vTaskDelete(nullptr); }, "local_api_stop", 3072, nullptr, 3, nullptr);
    }
}

void startIfEnabled()
{
    load();
    if (s_enabled) launchWhenOnline();
}

}  // namespace local_api

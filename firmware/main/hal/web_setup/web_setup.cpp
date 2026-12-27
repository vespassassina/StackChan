#include "web_setup.h"
#include <stackchan/events/wake.h>
#include <stackchan/motion/motion_modes.h>
#include <stackchan/modifiers/behaviour_codec.h>
#include "web_setup_page.h"
#include <cJSON.h>
#include <errno.h>
#include <esp_http_client.h>
#include <esp_http_server.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_random.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <hal/agentchan_link.h>
#include <hal/hal.h>
#include <stackchan/tracking/face_tracking_service.h>
#include <hal/local_api/local_api.h>
#include <hal/behaviour_store.h>
#include <hal/board/hal_bridge.h>
#include <hal/net_config.h>
#include <stackchan/modifiers/idle_params.h>
#include <stackchan/sensors/light_state.h>
#include <stackchan/timezones.h>
#include <nvs.h>
#include <settings.h>
#include <system_info.h>
#include <atomic>
#include <cmath>
#include <memory>
#include <mutex>
#include <stackchan/pairing/pairing_store.h>
#include <stackchan/websetup/web_setup_core.h>
#include <stackchan/tracking/debug_overlay.h>

namespace web_setup {
namespace {
constexpr const char* TAG = "WebSetup";
constexpr size_t kMaxBody = 1024;

namespace ws = stackchan::websetup;
namespace sp = stackchan::pairing;

std::mutex s_mutex;               // guards s_session and s_server transitions
std::unique_ptr<ws::Session> s_session;
httpd_handle_t s_server = nullptr;
std::atomic<bool> s_locked{false};

using Json = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;
Json parse(const char* s) { return Json(cJSON_Parse(s), cJSON_Delete); }

esp_err_t send(httpd_req_t* req, const char* status, cJSON* obj)
{
    char* txt = cJSON_PrintUnformatted(obj);
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t e = httpd_resp_sendstr(req, txt ? txt : "{}");
    cJSON_free(txt);
    cJSON_Delete(obj);
    return e;
}

esp_err_t err(httpd_req_t* req, const char* status, const std::string& why)
{
    cJSON* o = cJSON_CreateObject();
    cJSON_AddBoolToObject(o, "ok", false);
    cJSON_AddStringToObject(o, "error", why.c_str());
    return send(req, status, o);
}

esp_err_t okReply(httpd_req_t* req)
{
    cJSON* o = cJSON_CreateObject();
    cJSON_AddBoolToObject(o, "ok", true);
    return send(req, "200 OK", o);
}

std::string getStr(cJSON* o, const char* k)
{
    auto* v = cJSON_GetObjectItem(o, k);
    return cJSON_IsString(v) ? v->valuestring : "";
}
int getInt(cJSON* o, const char* k)
{
    auto* v = cJSON_GetObjectItem(o, k);
    return cJSON_IsNumber(v) ? v->valueint : 0;
}

std::string currentIp()
{
    auto* netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t ip{};
    if (!netif || esp_netif_get_ip_info(netif, &ip) != ESP_OK || ip.ip.addr == 0) return {};
    char b[16];
    snprintf(b, sizeof b, IPSTR, IP2STR(&ip.ip));
    return b;
}

// ---- reachability tests (nothing is saved) ----

std::string reason(esp_http_client_handle_t c, esp_err_t e)
{
    switch (esp_http_client_get_errno(c)) {
        case ECONNREFUSED: return "refused: nothing listens on that port";
        case EHOSTUNREACH:
        case ENETUNREACH: return "no route to that host";
        case ETIMEDOUT: return "timeout";
        default: break;
    }
    return std::string("no connection (") + esp_err_to_name(e) + ")";
}

// POST the xiaozhi OTA endpoint the way the robot does at boot. Pass: 200 and a "websocket" object.
std::string testOtaUrl(const std::string& url)
{
    esp_http_client_config_t cfg = {};
    cfg.url        = url.c_str();
    cfg.method     = HTTP_METHOD_POST;
    cfg.timeout_ms = 4000;
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return "out of memory";
    std::string mac = SystemInfo::GetMacAddress();
    esp_http_client_set_header(c, "Device-Id", mac.c_str());
    esp_http_client_set_header(c, "Client-Id", "stackchan-websetup");
    esp_http_client_set_header(c, "Content-Type", "application/json");
    std::string out;
    esp_err_t e = esp_http_client_open(c, 2);
    if (e != ESP_OK) {
        out = reason(c, e);
    } else {
        esp_http_client_write(c, "{}", 2);
        esp_http_client_fetch_headers(c);
        int st = esp_http_client_get_status_code(c);
        char buf[512];
        std::string body;
        int n;
        while (body.size() < 4096 && (n = esp_http_client_read(c, buf, sizeof buf)) > 0) body.append(buf, n);
        if (st != 200) out = "HTTP " + std::to_string(st);
        else if (body.find("\"websocket\"") == std::string::npos) out = "answered, but not a voice server";
        esp_http_client_close(c);
    }
    esp_http_client_cleanup(c);
    return out;  // empty = pass
}

// Websocket opening handshake with the saved-style headers. Pass: 101 Switching Protocols.
std::string testVoice(const std::string& wsUrl, const std::string& token)
{
    std::string url = wsUrl;
    url.replace(0, url.find("://"), url.compare(0, 6, "wss://") == 0 ? "https" : "http");
    esp_http_client_config_t cfg = {};
    cfg.url        = url.c_str();
    cfg.timeout_ms = 4000;
    cfg.crt_bundle_attach = nullptr;
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return "out of memory";
    std::string mac = SystemInfo::GetMacAddress();
    esp_http_client_set_header(c, "Upgrade", "websocket");
    esp_http_client_set_header(c, "Connection", "Upgrade");
    esp_http_client_set_header(c, "Sec-WebSocket-Version", "13");
    esp_http_client_set_header(c, "Sec-WebSocket-Key", "c3RhY2tjaGFudGVzdDEyMw==");
    esp_http_client_set_header(c, "Protocol-Version", "1");
    esp_http_client_set_header(c, "Device-Id", mac.c_str());
    esp_http_client_set_header(c, "Client-Id", "stackchan-websetup");
    std::string auth = token.empty() ? "" : ws::bearer(token);
    if (!auth.empty()) esp_http_client_set_header(c, "Authorization", auth.c_str());
    std::string out;
    esp_err_t e = esp_http_client_open(c, 0);
    if (e != ESP_OK) {
        out = reason(c, e);
    } else {
        esp_http_client_fetch_headers(c);
        int st = esp_http_client_get_status_code(c);
        if (st == 401 || st == 403) out = "server refused the token (HTTP " + std::to_string(st) + ")";
        else if (st != 101) out = "no websocket handshake (HTTP " + std::to_string(st) + ")";
        esp_http_client_close(c);
    }
    esp_http_client_cleanup(c);
    return out;
}

// ---- handlers ----

void stopLater();

// 0 = authorised. Otherwise the reply is sent and the handler must return it.
bool authorised(httpd_req_t* req, esp_err_t* sent)
{
    char key[24] = {};
    httpd_req_get_hdr_value_str(req, "X-Key", key, sizeof key);
    ws::Auth a;
    bool closed = false;
    {
        std::lock_guard<std::mutex> l(s_mutex);
        closed = !s_session;
        a      = closed ? ws::Auth::Locked : s_session->check(key);
    }
    if (a == ws::Auth::Ok) return true;
    if (closed) {  // closing, not a wrong key: keep the stored key
        *sent = err(req, "403 Forbidden", "web setup is closed; open it on the robot again");
        return false;
    }
    if (a == ws::Auth::Locked) {
        if (!s_locked.exchange(true)) {
            ESP_LOGW(TAG, "3 wrong keys: web setup locked, key dropped");
            Settings("websetup", true).EraseKey("key");  // D-059: the next visit makes a new key
            stopLater();
        }
        *sent = err(req, "403 Forbidden", "locked after 3 wrong keys; open Web setup on the robot again");
    } else {
        *sent = err(req, "401 Unauthorized", "wrong key");
    }
    return false;
}

esp_err_t pageHandler(httpd_req_t* req)
{
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, kPage, sizeof(kPage) - 1);
}

cJSON* apiObject()
{
    cJSON* a = cJSON_CreateObject();
    bool on = local_api::enabled();
    cJSON_AddBoolToObject(a, "on", on);
    cJSON_AddBoolToObject(a, "tripped", local_api::tripped());
    cJSON_AddStringToObject(a, "addr", local_api::address().c_str());
    cJSON_AddStringToObject(a, "token", local_api::token().c_str());
    return a;
}

esp_err_t stateHandler(httpd_req_t* req)
{
    esp_err_t sent;
    if (!authorised(req, &sent)) return sent;
    cJSON* o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "ip", currentIp().c_str());
    cJSON* b = cJSON_AddObjectToObject(o, "brain");
    auto p = agentchan_link::saved();
    std::string activeOta = Settings("wifi", false).GetString("ota_url");
    if (activeOta.empty()) activeOta = CONFIG_OTA_URL;
    cJSON_AddStringToObject(b, "ota_url", activeOta.c_str());
    cJSON_AddStringToObject(b, "host", p ? p->host.c_str() : "");
    cJSON_AddNumberToObject(b, "port", p ? p->port : sp::kDefaultBrainPort);
    cJSON_AddNumberToObject(b, "ota_port", p ? p->otaPort : sp::kSpeechOtaPort);
    cJSON_AddStringToObject(b, "ota_path", p ? p->otaPath.c_str() : sp::kDefaultOtaPath);
    cJSON_AddBoolToObject(b, "token_set", p && !p->token.empty());
    cJSON* v = cJSON_AddObjectToObject(o, "voice");
    Settings ovr("voice_ovr", false);
    std::string ovrUrl = ovr.GetString("url");
    std::string url = ovrUrl.empty() ? Settings("websocket", false).GetString("url") : ovrUrl;
    cJSON_AddStringToObject(v, "url", url.c_str());
    cJSON_AddBoolToObject(v, "override", !ovrUrl.empty());
    cJSON_AddBoolToObject(v, "token_set", !ovr.GetString("token").empty() || !Settings("websocket", false).GetString("token").empty());
    cJSON_AddItemToObject(o, "api", apiObject());
    cJSON* sc = cJSON_AddObjectToObject(o, "screen");
    cJSON_AddNumberToObject(sc, "brightness", GetHAL().getBackLightBrightness());
    // Fixed IP: the saved config, or what the station holds now as a pre-fill.
    cJSON* nt = cJSON_AddObjectToObject(o, "net");
    auto sip  = net_config::saved();
    if (!sip.enabled) {
        if (auto cur = net_config::current()) sip = *cur, sip.enabled = false;
    }
    cJSON_AddBoolToObject(nt, "fixed", net_config::saved().enabled);
    cJSON_AddStringToObject(nt, "ip", sip.ip.c_str());
    cJSON_AddStringToObject(nt, "mask", sip.mask.c_str());
    cJSON_AddStringToObject(nt, "gw", sip.gw.c_str());
    cJSON_AddStringToObject(nt, "dns", sip.dns.c_str());
    cJSON* dv = cJSON_AddObjectToObject(o, "device");
    cJSON_AddStringToObject(dv, "tz", GetHAL().getTimezone().c_str());
    auto xc = GetHAL().getXiaozhiConfig();
    cJSON_AddNumberToObject(dv, "idle_min", xc.idleShutdownTimeSeconds / 60);
    cJSON_AddBoolToObject(dv, "charge_off", xc.allowShutdownWhenCharging);
    cJSON* tzl = cJSON_AddArrayToObject(dv, "tz_list");
    for (const auto& t : stackchan::kTimezones) {
        cJSON* e = cJSON_CreateArray();
        cJSON_AddItemToArray(e, cJSON_CreateString(std::string(t.name).c_str()));
        cJSON_AddItemToArray(e, cJSON_CreateString(std::string(t.tz_posix).c_str()));
        cJSON_AddItemToArray(tzl, e);
    }
    cJSON* bh = cJSON_AddObjectToObject(o, "behaviour");
    auto ip   = stackchan::idleParams();
    cJSON_AddBoolToObject(bh, "standby", ip.enabled);
    cJSON_AddBoolToObject(bh, "lively", ip.pace > 1.5f);
    cJSON_AddBoolToObject(bh, "dim", stackchan::sensors::autoDimEnabled.load());
    cJSON_AddBoolToObject(bh, "night", stackchan::sensors::nightDimEnabled.load());
    cJSON_AddBoolToObject(bh, "quiet", stackchan::events::quietEnabled());
    cJSON_AddNumberToObject(bh, "quiet_secs", stackchan::events::quietSecs());
    cJSON_AddBoolToObject(bh, "subs", hal_bridge::subtitles_enabled());
    cJSON_AddBoolToObject(bh, "face", stackchan::tracking::faceTrackingEnabled());
    cJSON_AddNumberToObject(bh, "face_hz", stackchan::tracking::faceTrackingHzTenths() / 10.0);
    cJSON_AddBoolToObject(bh, "wave_interact", stackchan::events::waveInteract());
    cJSON_AddBoolToObject(bh, "idle_snapshot", stackchan::events::idleSnapshot());
    cJSON_AddBoolToObject(bh, "glance_keep", stackchan::events::glanceKeep());
    cJSON_AddBoolToObject(bh, "debug_view", stackchan::tracking::debug_overlay::enabled());
    cJSON* mo = cJSON_AddObjectToObject(o, "motion");  // D-105: per-mode servo limits
    static const char* const kModeKeys[] = {"idle", "talk", "face", "object", "search"};
    for (int i = 0; i < stackchan::motion::kModeCount; ++i) {
        auto l = stackchan::motion::limitOf(static_cast<stackchan::motion::Mode>(i));
        cJSON* e = cJSON_AddArrayToObject(mo, kModeKeys[i]);
        cJSON_AddItemToArray(e, cJSON_CreateNumber(l.speed));
        cJSON_AddItemToArray(e, cJSON_CreateNumber(l.accel));
    }
    cJSON* au = cJSON_AddObjectToObject(o, "audio");  // D-052
    cJSON_AddNumberToObject(au, "volume", GetHAL().getSpeakerVolume());
    cJSON_AddBoolToObject(au, "aec", stackchan::events::aec());
    cJSON_AddBoolToObject(au, "barge", stackchan::events::bargeIn());
    cJSON_AddNumberToObject(au, "barge_gap", stackchan::events::bargeGapMs());
    cJSON_AddNumberToObject(au, "mic_speak", stackchan::events::micSpeakDb());
    cJSON_AddNumberToObject(au, "mic_silent", stackchan::events::micSilentDb());
    return send(req, "200 OK", o);
}

Json readBody(httpd_req_t* req)
{
    if (req->content_len == 0 || req->content_len > kMaxBody) return Json(nullptr, cJSON_Delete);
    std::string body(req->content_len, '\0');
    for (size_t got = 0; got < body.size();) {
        int n = httpd_req_recv(req, &body[got], body.size() - got);
        if (n <= 0) return Json(nullptr, cJSON_Delete);
        got += n;
    }
    return parse(body.c_str());
}

// Shared validation of the brain card. Empty string = fine.
std::string brainFields(cJSON* j, std::string* host, int* port, int* ota, std::string* path)
{
    *host = getStr(j, "host");
    *port = getInt(j, "port");
    *ota  = getInt(j, "ota_port");
    *path = sp::normalizePath(getStr(j, "ota_path"));
    if (!ws::hostOk(*host)) return "host: letters, digits, dot, dash only";
    if (*port < 1 || *port > 65535 || *ota < 1 || *ota > 65535) return "port: 1 to 65535";
    if (!sp::pathOk(*path)) return "path: must start with /";
    return "";
}

// The pairing run, for the page to poll. The code is what the person types into AgentChan.
esp_err_t pairState(httpd_req_t* req)
{
    esp_err_t sent;
    if (!authorised(req, &sent)) return sent;
    static const char* const steps[] = {"idle", "searching", "notfound", "waiting", "paired", "failed"};
    static const char* const whys[]  = {"", "expired", "busy", "unreachable"};
    auto s   = agentchan_link::status();
    cJSON* o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "step", steps[static_cast<int>(s.step)]);
    cJSON_AddStringToObject(o, "why", whys[static_cast<int>(s.why)]);
    cJSON_AddStringToObject(o, "code", s.code.c_str());
    cJSON_AddStringToObject(o, "host", s.host.c_str());
    cJSON_AddNumberToObject(o, "port", s.port);
    cJSON_AddStringToObject(o, "device", s.device.c_str());
    return send(req, "200 OK", o);
}

esp_err_t postHandler(httpd_req_t* req)
{
    esp_err_t sent;
    if (!authorised(req, &sent)) return sent;
    std::string path = req->uri;
    Json j = readBody(req);
    if (!j) return err(req, "400 Bad Request", "bad request body");

    if (path == "/api/pair/start") {  // empty host: find the brain by mDNS
        std::string host = getStr(j.get(), "host"), opath;
        int port = sp::kDefaultBrainPort, ota = sp::kSpeechOtaPort;
        if (!host.empty()) {
            std::string why = brainFields(j.get(), &host, &port, &ota, &opath);
            if (!why.empty()) return err(req, "200 OK", why);
        } else {
            opath = sp::kDefaultOtaPath;
        }
        if (!agentchan_link::start(host, port, ota, opath)) return err(req, "200 OK", "still busy, try again");
        return okReply(req);
    }
    if (path == "/api/pair/cancel") {
        agentchan_link::cancel();
        return okReply(req);
    }
    if (path == "/api/brain/test" || path == "/api/brain/save") {
        std::string otaUrl = getStr(j.get(), "ota_url");
        std::string host   = getStr(j.get(), "host");
        std::string tok    = getStr(j.get(), "token");
        int port           = getInt(j.get(), "port");
        int ota            = getInt(j.get(), "ota_port");
        std::string opath  = sp::normalizePath(getStr(j.get(), "ota_path"));
        if (otaUrl.empty() && !host.empty()) {
            std::string why = brainFields(j.get(), &host, &port, &ota, &opath);
            if (!why.empty()) return err(req, "200 OK", why);
            otaUrl = "http://" + host + ":" + std::to_string(ota) + opath;
        }
        if (!otaUrl.empty() && !ws::otaUrlOk(otaUrl))
            return err(req, "200 OK", "OTA URL: http:// or https://, no spaces");
        if (path.back() == 't') {  // test
            if (otaUrl.empty()) return err(req, "200 OK", "OTA URL is empty");
            std::string why = testOtaUrl(otaUrl);
            return why.empty() ? okReply(req) : err(req, "200 OK", why);
        }
        // Save direct OTA URL (D-084); empty resets to firmware default CONFIG_OTA_URL.
        // With a brain host, leave the old address in place: saveManual() keeps it as
        // prev_ota so "Use M5 cloud" can put it back (D-114). It is written below.
        if (host.empty()) {
            Settings wifi("wifi", true);
            if (otaUrl.empty()) wifi.EraseKey("ota_url");
            else wifi.SetString("ota_url", otaUrl);
        }
        if (!tok.empty()) {
            if (!ws::voiceTokenOk(tok)) return err(req, "200 OK", "token: no spaces, at most 128");
            Settings wsSet("websocket", true);
            wsSet.SetString("token", tok);
        }
        if (!host.empty()) {
            std::string why = brainFields(j.get(), &host, &port, &ota, &opath);
            if (!why.empty()) return err(req, "200 OK", why);
            // Not paired yet: nothing to update, the OTA URL below is all there is to save.
            agentchan_link::saveManual(host, port, ota, opath, tok);
            // Re-apply explicit ota_url in case it differs from http://host:ota/path (e.g. https://).
            if (!otaUrl.empty()) {
                Settings wifi("wifi", true);
                wifi.SetString("ota_url", otaUrl);
            }
        }
        return okReply(req);
    }
    if (path == "/api/voice/test" || path == "/api/voice/save") {
        std::string url = getStr(j.get(), "url"), tok = getStr(j.get(), "token");
        bool test = path.back() == 't';
        Settings ovr("voice_ovr", true);
        if (tok.empty()) tok = ovr.GetString("token");  // empty field keeps the saved token
        if (!url.empty() && !ws::voiceUrlOk(url)) return err(req, "200 OK", "url: ws:// or wss://, no spaces");
        if (!ws::voiceTokenOk(tok)) return err(req, "200 OK", "token: no spaces, at most 128");
        if (test) {
            if (url.empty()) return err(req, "200 OK", "url is empty");
            std::string why = testVoice(url, tok);
            return why.empty() ? okReply(req) : err(req, "200 OK", why);
        }
        if (url.empty()) {  // empty url = no override: the OTA reply decides, as today
            ovr.EraseKey("url");
            ovr.EraseKey("token");
        } else {
            ovr.SetString("url", url);
            ovr.SetString("token", tok);
        }
        return okReply(req);
    }
    if (path == "/api/api/rpc") {  // the Test button: the same request the LAN endpoint takes
        std::unique_ptr<char, decltype(&cJSON_free)> text(cJSON_PrintUnformatted(j.get()), cJSON_free);
        if (!text) return err(req, "400 Bad Request", "bad request body");
        const local_api::Reply r = local_api::runRpc(text.get());
        httpd_resp_set_type(req, "application/json");
        return httpd_resp_sendstr(req, r.body.c_str());
    }
    if (path == "/api/api") {
        auto* on = cJSON_GetObjectItem(j.get(), "on");
        local_api::setEnabled(cJSON_IsTrue(on));
        return send(req, "200 OK", apiObject());
    }
    if (path == "/api/screen") {
        int b = getInt(j.get(), "brightness");
        if (b < 10 || b > 100) return err(req, "200 OK", "brightness: 10 to 100");
        GetHAL().setBackLightBrightness(b, true);
        return okReply(req);
    }
    if (path == "/api/net") {
        stackchan::net::StaticIp c;
        c.enabled = cJSON_IsTrue(cJSON_GetObjectItem(j.get(), "fixed"));
        if (!c.enabled) {
            net_config::useDhcp();
            return okReply(req);
        }
        c.ip = getStr(j.get(), "ip"); c.mask = getStr(j.get(), "mask");
        c.gw = getStr(j.get(), "gw"); c.dns = getStr(j.get(), "dns");
        if (!stackchan::net::valid(c)) return err(req, "200 OK", "check IP, mask, gateway: same network");
        if (!net_config::setStatic(c)) return err(req, "200 OK", "not saved");
        return okReply(req);  // the robot may change address now; reload on the new one
    }
    if (path == "/api/device") {
        std::string tz = getStr(j.get(), "tz");
        bool tzOk = false;
        for (const auto& t : stackchan::kTimezones) tzOk = tzOk || t.tz_posix == tz;
        if (!tzOk) return err(req, "200 OK", "unknown timezone");
        int idle = getInt(j.get(), "idle_min");
        if (idle < 0 || idle > 60 || idle % 5) return err(req, "200 OK", "power saving: 0 to 60 min, steps of 5");
        if (tz != GetHAL().getTimezone()) GetHAL().setTimezone(tz);
        auto xc = GetHAL().getXiaozhiConfig();
        xc.idleShutdownTimeSeconds    = idle * 60;
        xc.allowShutdownWhenCharging = cJSON_IsTrue(cJSON_GetObjectItem(j.get(), "charge_off"));
        GetHAL().setXiaozhiConfig(xc);
        return okReply(req);
    }
    if (path == "/api/behaviour") {
        auto on = [&](const char* k) { return cJSON_IsTrue(cJSON_GetObjectItem(j.get(), k)); };
        cJSON* fhz = cJSON_GetObjectItem(j.get(), "face_hz");
        int hzTenths = stackchan::tracking::faceTrackingHzTenths();
        if (cJSON_IsNumber(fhz)) {
            hzTenths = (int)std::lround(fhz->valuedouble * 10.0);
            if (hzTenths < stackchan::kFaceHzTenthsMin || hzTenths > stackchan::kFaceHzTenthsMax)
                return err(req, "200 OK", "face rate: 0.5 to 5 Hz");
        }
        auto ip = stackchan::idleParams();
        ip.enabled = on("standby");
        ip.pace    = on("lively") ? 2.0f : 1.0f;
        stackchan::setIdleParams(ip);
        stackchan::sensors::autoDimEnabled.store(on("dim"));
        stackchan::sensors::nightDimEnabled.store(on("night"));
        stackchan::events::setQuietEnabled(on("quiet"));
        if (cJSON_IsNumber(cJSON_GetObjectItem(j.get(), "quiet_secs")))
            stackchan::events::setQuietSecs(getInt(j.get(), "quiet_secs"));
        stackchan::tracking::setFaceTrackingEnabled(on("face"));
        stackchan::tracking::setFaceTrackingHzTenths(hzTenths);
        stackchan::events::setWaveInteract(on("wave_interact"));
        stackchan::events::setIdleSnapshot(on("idle_snapshot"));
        stackchan::events::setGlanceKeep(on("glance_keep"));
        stackchan::tracking::debug_overlay::setEnabled(on("debug_view"));  // D-106: runtime only, off at boot
        behaviour_store::save();
        hal_bridge::set_subtitles(on("subs"));
        return okReply(req);
    }
    if (path == "/api/motion") {  // D-105
        static const char* const keys[] = {"idle", "talk", "face", "object", "search"};
        stackchan::motion::ModeLimit in[stackchan::motion::kModeCount];
        for (int i = 0; i < stackchan::motion::kModeCount; ++i) {
            cJSON* a = cJSON_GetObjectItem(j.get(), keys[i]);
            if (!cJSON_IsArray(a) || cJSON_GetArraySize(a) != 2) return err(req, "200 OK", "motion: speed and accel per mode");
            cJSON* sp = cJSON_GetArrayItem(a, 0);
            cJSON* ac = cJSON_GetArrayItem(a, 1);
            if (!cJSON_IsNumber(sp) || !cJSON_IsNumber(ac)) return err(req, "200 OK", "motion: numbers only");
            in[i] = {(int)std::lround(sp->valuedouble), (int)std::lround(ac->valuedouble)};
            if (in[i].speed < stackchan::motion::kSpeedMin || in[i].speed > stackchan::motion::kSpeedMax)
                return err(req, "200 OK", "speed: 10 to 300 deg/s");
            if (in[i].accel < stackchan::motion::kAccelMin || in[i].accel > stackchan::motion::kAccelMax)
                return err(req, "200 OK", "acceleration: 10 to 2000 deg/s2");
        }
        for (int i = 0; i < stackchan::motion::kModeCount; ++i)
            stackchan::motion::setLimit(static_cast<stackchan::motion::Mode>(i), in[i]);
        behaviour_store::save();
        return okReply(req);
    }
    if (path == "/api/audio") {  // D-052
        int v = getInt(j.get(), "volume"), gap = getInt(j.get(), "barge_gap");
        int speak = getInt(j.get(), "mic_speak"), silent = getInt(j.get(), "mic_silent");
        if (v < 0 || v > 100) return err(req, "200 OK", "volume: 0 to 100");
        if (gap < 0 || gap > stackchan::kBargeGapMax) return err(req, "200 OK", "barge-in gap: 0 to 10000 ms");
        if (speak < 0 || speak > stackchan::kMicGainMax || silent < 0 || silent > stackchan::kMicGainMax)
            return err(req, "200 OK", "mic gain: 0 to 37 dB");
        auto on = [&](const char* k) { return cJSON_IsTrue(cJSON_GetObjectItem(j.get(), k)); };
        GetHAL().setSpeakerVolume(v, true);
        stackchan::events::setBargeGapMs(gap);
        stackchan::events::setBargeIn(on("barge"));
        stackchan::events::setMicGains(speak, silent);
        stackchan::events::setAec(on("aec"));
        behaviour_store::save();
        return okReply(req);
    }
    if (path == "/api/m5") {
        agentchan_link::forget();
        Settings ovr("voice_ovr", true);
        ovr.EraseKey("url");
        ovr.EraseKey("token");
        return okReply(req);
    }
    return err(req, "404 Not Found", "unknown endpoint");
}

esp_err_t stateOrPost(httpd_req_t* req)
{
    if (req->method != HTTP_GET) return postHandler(req);
    return std::string(req->uri) == "/api/pair" ? pairState(req) : stateHandler(req);
}

// ---- lifecycle: httpd_stop must not run in a handler or under the LVGL lock, so a short task does it ----

void startServer()
{
    std::lock_guard<std::mutex> l(s_mutex);
    if (s_server || !s_session) return;
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.server_port      = 80;
    cfg.ctrl_port        = 32770;  // the Local API's server uses the default 32768
    cfg.stack_size       = 12288;  // tools run on this task
    cfg.max_open_sockets = 3;
    cfg.lru_purge_enable = true;
    cfg.uri_match_fn     = httpd_uri_match_wildcard;
    if (httpd_start(&s_server, &cfg) != ESP_OK) {
        s_server = nullptr;
        ESP_LOGW(TAG, "httpd_start failed");
        return;
    }
    httpd_uri_t page{};
    page.uri = "/";
    page.method = HTTP_GET;
    page.handler = pageHandler;
    httpd_register_uri_handler(s_server, &page);
    httpd_uri_t g{};
    g.uri = "/api/*";
    g.method = HTTP_GET;
    g.handler = stateOrPost;
    httpd_register_uri_handler(s_server, &g);
    g.method = HTTP_POST;
    httpd_register_uri_handler(s_server, &g);
    ESP_LOGI(TAG, "listening on :80");
}

void stopServer()
{
    // httpd_stop waits for handlers, and handlers take s_mutex: never hold it across the stop.
    decltype(s_server) server = nullptr;
    {
        std::lock_guard<std::mutex> l(s_mutex);
        std::swap(server, s_server);
    }
    if (server) {
        httpd_stop(server);
        ESP_LOGI(TAG, "stopped");
    }
}

void startTask(void*) { startServer(); vTaskDelete(nullptr); }
void stopTask(void*)
{
    vTaskDelay(pdMS_TO_TICKS(300));
    // A new session may have been opened meanwhile (new key): then the server must stay up. Only a lockout stops it anyway.
    bool reopened;
    {
        std::lock_guard<std::mutex> l(s_mutex);
        reopened = s_session != nullptr && !s_locked;
    }
    if (!reopened) stopServer();
    vTaskDelete(nullptr);
}
void stopLater() { xTaskCreate(stopTask, "web_stop", 3072, nullptr, 3, nullptr); }

}  // namespace

bool start()
{
    if (currentIp().empty()) return false;
    {
        std::lock_guard<std::mutex> l(s_mutex);
        // D-059: the key is kept in NVS, so the page URL stays the same from visit to visit.
        Settings st("websetup", true);
        const std::string saved = st.GetString("key");
        const std::string key   = ws::keyFor(saved, [] { return esp_random(); });
        if (key != saved) st.SetString("key", key);
        s_session = std::make_unique<ws::Session>(key);
        s_locked  = false;
    }
    xTaskCreate(startTask, "web_start", 4096, nullptr, 3, nullptr);
    return true;
}

void stop()
{
    {
        std::lock_guard<std::mutex> l(s_mutex);
        s_session.reset();
    }
    s_locked = false;
    agentchan_link::cancel();  // leaving the screen ends a pairing started from the page
    xTaskCreate(stopTask, "web_stop", 3072, nullptr, 3, nullptr);
}

bool running() { std::lock_guard<std::mutex> l(s_mutex); return s_server != nullptr; }
bool locked() { return s_locked; }

std::string ip() { return currentIp(); }

std::string url()
{
    std::lock_guard<std::mutex> l(s_mutex);
    if (!s_session || s_session->locked()) return {};
    std::string i = currentIp();
    return i.empty() ? std::string() : "http://" + i + "/?k=" + s_session->key();
}

}  // namespace web_setup

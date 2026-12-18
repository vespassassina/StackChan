#include "stackchan_camera.h"
#include <nvs.h>
#include <settings.h>
#include <vector>

static constexpr const char* kNs = "stckcam";

void StackChanCamera::SetExplainUrl(const std::string& url, const std::string& token)
{
    EspVideo::SetExplainUrl(url, token);
    if (url.empty() || (url == saved_url_ && token == saved_token_)) return;  // spare the flash
    nvs_handle_t h;
    if (nvs_open(kNs, NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_str(h, "u", url.c_str()) == ESP_OK && nvs_set_str(h, "t", token.c_str()) == ESP_OK &&
        nvs_commit(h) == ESP_OK) {
        saved_url_   = url;
        saved_token_ = token;
    }
    nvs_close(h);
}

// The brain serves photos at the same host:port as its OTA endpoint, under /xiaozhi/v1/vision.
// "http://192.168.2.6:8099/xiaozhi/ota/" -> "http://192.168.2.6:8099/xiaozhi/v1/vision". Empty if not http(s).
static std::string visionUrlFromOta(const std::string& ota)
{
    size_t scheme = ota.find("://");
    if (scheme == std::string::npos || (ota.compare(0, 4, "http") != 0)) return "";
    size_t end = ota.find('/', scheme + 3);
    return ota.substr(0, end) + "/xiaozhi/v1/vision";
}

void StackChanCamera::RestoreExplainUrl()
{
    // The saved OTA address is the truth about where the brain lives; an announced URL still overrides it
    // during a conversation. Reuse a saved token only when it belongs to the same URL.
    std::string derived = visionUrlFromOta(Settings("wifi", false).GetString("ota_url"));
    nvs_handle_t h;
    if (nvs_open(kNs, NVS_READONLY, &h) != ESP_OK) {  // nothing saved yet
        if (!derived.empty()) EspVideo::SetExplainUrl(derived, "");
        return;
    }
    size_t ul = 0, tl = 0;
    if (nvs_get_str(h, "u", nullptr, &ul) == ESP_OK && ul > 1 && nvs_get_str(h, "t", nullptr, &tl) == ESP_OK) {
        std::vector<char> u(ul), t(tl ? tl : 1);
        if (nvs_get_str(h, "u", u.data(), &ul) == ESP_OK && nvs_get_str(h, "t", t.data(), &tl) == ESP_OK) {
            saved_url_   = u.data();
            saved_token_ = t.data();
            if (derived.empty() || derived == saved_url_) EspVideo::SetExplainUrl(saved_url_, saved_token_);
        }
    }
    nvs_close(h);
    if (!derived.empty() && derived != saved_url_) EspVideo::SetExplainUrl(derived, "");
}

bool StackChanCamera::StreamCaptures()
{
    return CaptureFrame(false, 0);
}

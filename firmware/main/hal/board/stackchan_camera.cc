#include "stackchan_camera.h"
#include <nvs.h>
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

void StackChanCamera::RestoreExplainUrl()
{
    nvs_handle_t h;
    if (nvs_open(kNs, NVS_READONLY, &h) != ESP_OK) return;  // nothing saved yet
    size_t ul = 0, tl = 0;
    if (nvs_get_str(h, "u", nullptr, &ul) == ESP_OK && ul > 1 && nvs_get_str(h, "t", nullptr, &tl) == ESP_OK) {
        std::vector<char> u(ul), t(tl ? tl : 1);
        if (nvs_get_str(h, "u", u.data(), &ul) == ESP_OK && nvs_get_str(h, "t", t.data(), &tl) == ESP_OK) {
            saved_url_   = u.data();
            saved_token_ = t.data();
            EspVideo::SetExplainUrl(saved_url_, saved_token_);
        }
    }
    nvs_close(h);
}

bool StackChanCamera::StreamCaptures()
{
    return CaptureFrame(false, 0);
}

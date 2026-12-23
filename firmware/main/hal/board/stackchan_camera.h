#pragma once
#include "esp_video.h"

// EspVideo owns capture, format handling, preview, JPEG and HTTP upload.
// StackChan adds only the existing LAN video interface. No shutter sound (D-068).
class StackChanCamera : public EspVideo {
public:
    using EspVideo::EspVideo;

    bool StreamCaptures();

    // The brain announces the photo URL and token only at the start of a conversation. Keep the last
    // pair in NVS so the idle snapshot works right after a reboot (D-089). A stale token gets a 401
    // and is replaced by the next conversation.
    void SetExplainUrl(const std::string& url, const std::string& token) override;
    void RestoreExplainUrl();

    // Grab a fresh frame (2 warm-up frames discarded) without drawing it on the display.
    // Used by the idle snapshot, which must stay invisible.
    bool CaptureSilent() { return CaptureFrame(false, 2); }

    // False when the frame just captured is mostly black or white (D-110). True when unsure.
    bool FrameUsable(float* mean = nullptr, int* spread = nullptr);

private:
    std::string saved_url_, saved_token_;

public:
    auto TryLockFrame()
    {
        return std::unique_lock<std::recursive_mutex>(capture_mutex_, std::try_to_lock);
    }
    const uint8_t* GetFrameData() const
    {
        return frame_.data;
    }
    size_t GetFrameSize() const
    {
        return frame_.len;
    }
    int GetFrameWidth() const
    {
        return frame_.width;
    }
    int GetFrameHeight() const
    {
        return frame_.height;
    }
    int GetFrameFormat() const
    {
        return frame_.format;
    }
};

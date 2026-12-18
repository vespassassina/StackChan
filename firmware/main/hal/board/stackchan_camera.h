#pragma once
#include "esp_video.h"

// EspVideo owns capture, format handling, preview, JPEG and HTTP upload.
// StackChan adds only the existing LAN video interface. No shutter sound (D-068).
class StackChanCamera : public EspVideo {
public:
    using EspVideo::EspVideo;

    bool StreamCaptures();

    // Grab a fresh frame (2 warm-up frames discarded) without drawing it on the display.
    // Used by the idle snapshot, which must stay invisible.
    bool CaptureSilent() { return CaptureFrame(false, 2); }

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

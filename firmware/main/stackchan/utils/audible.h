#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdlib>

namespace stackchan {

// True when the PCM block carries real sound. Silence and dither floor stay false, so lip sync stops
// when the server pads the stream with quiet frames after the words end.
inline bool pcmAudible(const int16_t* pcm, size_t n, int threshold = 200)
{
    for (size_t i = 0; i < n; i++) {
        if (std::abs((int)pcm[i]) >= threshold) return true;
    }
    return false;
}

}  // namespace stackchan

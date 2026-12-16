// Host test: lip sync must ignore silent PCM.
#include "stackchan/utils/audible.h"
#include <cassert>
#include <cstdio>
#include <vector>

int main()
{
    using stackchan::pcmAudible;
    std::vector<int16_t> silence(960, 0);
    assert(!pcmAudible(silence.data(), silence.size()));
    std::vector<int16_t> noise(960);
    for (size_t i = 0; i < noise.size(); i++) noise[i] = (i % 2) ? 40 : -40;  // dither floor
    assert(!pcmAudible(noise.data(), noise.size()));
    std::vector<int16_t> speech(960);
    for (size_t i = 0; i < speech.size(); i++) speech[i] = (i % 2) ? 3000 : -3000;
    assert(pcmAudible(speech.data(), speech.size()));
    assert(!pcmAudible(nullptr, 0));
    printf("audible_test ok\n");
    return 0;
}

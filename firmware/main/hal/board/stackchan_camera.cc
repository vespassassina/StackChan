#include "stackchan_camera.h"

bool StackChanCamera::StreamCaptures()
{
    return CaptureFrame(false, 0);
}

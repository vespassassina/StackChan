/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"
#include <mooncake_log.h>


bool Hal::updateFirmware(std::function<void(std::string_view)> onLog)
{
    // Custom firmware: never pull the vendor image over it. Flash by USB.
    onLog("Updates are off (custom firmware)");
    return true;
}

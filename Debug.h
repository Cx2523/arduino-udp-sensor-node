#pragma once

#include <Arduino.h>
#include "FirmwareConfig.h"

#if ENABLE_DEBUG

#define LOG(...) Serial.print(__VA_ARGS__)
#define LOGLN(...) Serial.println(__VA_ARGS__)

#else

#define LOG(...) do {} while (0)
#define LOGLN(...) do {} while (0)

#endif
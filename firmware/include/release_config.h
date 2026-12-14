#pragma once

// Public download build: no Wi-Fi network or tokens inside. A new controller
// opens the "LumaFir Setup" access point, the phone app sends the home Wi-Fi
// and receives the tokens the controller makes for itself.
// The LED profile is the AlexGyver wiring: D1 mini, data on D1 (GPIO5),
// optional button on D3 (GPIO0). Release variants set GT_LED_COUNT and
// GT_LED_ORDER with build flags.
#define GT_WIFI_SSID ""
#define GT_WIFI_PASSWORD ""
#define GT_AUTONOMY_FLASH_ADDRESS 0x300000UL
#define GT_SETUP_OPEN_AP
#define GT_API_TOKEN ""
#define GT_HOSTNAME "lumafir"
#ifndef GT_LED_COUNT
#define GT_LED_COUNT 395
#endif
#define GT_LED_PIN 5
#define GT_LED_TYPE WS2812
#ifndef GT_LED_ORDER
#define GT_LED_ORDER GRB
#endif
// Full output, as on the reference tree. Size the power supply for it
// (docs/hardware/README.md) and use the brightness control to stay inside it.
#ifndef GT_LED_MAX_LEVEL
#define GT_LED_MAX_LEVEL 255
#endif
#define GT_BUTTON_PIN 0

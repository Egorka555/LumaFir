#pragma once

// Copy as local_config.h and set from the verified hardware and LAN.
#define GT_WIFI_SSID ""
#define GT_WIFI_PASSWORD ""
// Optional for a verified stock v1.2 controller: reuse its Wi-Fi profile in RAM.
// #define GT_STOCK_WIFI_EEPROM_ADDRESS 0x3FB000UL
// Enable only when both verified d1_mini Flash slots are reserved for this project.
// #define GT_AUTONOMY_FLASH_ADDRESS 0x300000UL
// Set an 8–63 character WPA2 password to enable the temporary setup network.
// #define GT_SETUP_PASSWORD ""
// Uncomment to run this temporary network without a Wi-Fi password.
// #define GT_SETUP_OPEN_AP
#define GT_API_TOKEN ""
// Optional separate token for temporary calibration commands.
// #define GT_CALIBRATION_TOKEN ""
#define GT_HOSTNAME "gyvertwink-custom-mvp"
#define GT_LED_COUNT 395
#define GT_LED_PIN 5
#define GT_LED_TYPE WS2812
// AlexGyver v1.2 default. Verify the physical strip with pure red, green and blue.
#define GT_LED_ORDER GRB
#define GT_LED_MAX_LEVEL 16
// Optional push button between this GPIO and GND (AlexGyver scheme: D3 = GPIO0).
// Single click: next effect (next cue of an active playlist). Double click: on/off.
// GPIO0 also selects USB programming mode, so do not hold the button while powering up.
// #define GT_BUTTON_PIN 0

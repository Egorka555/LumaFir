# Credits and third-party notices

| Project | Upstream contribution | Notice |
| --- | --- | --- |
| [AlexGyver / GyverTwink](https://github.com/AlexGyver/GyverTwink) | Original concept, firmware reference, color/effect behavior and wiring references. | [MIT, Alex, 2021](firmware/licenses/AlexGyver-MIT.txt) |
| [greed54 / ha-gyver-twink](https://github.com/Greed54/ha-gyver-twink) | Extended firmware and HA control approach. Portions of the light-card interaction and presentation informed the LumaFir frontend. | [MIT, greed54, 2024–2026](custom_components/gyvertwink_custom/frontend/greed54-MIT-LICENSE.txt) |
| [AlexGyver / FireFX](https://github.com/AlexGyver/FireFX) | Fire palette and layered-noise references. LumaFir evaluates its renderer on calibrated tree geometry. | [MIT, AlexGyver, 2020](firmware/licenses/FireFX-MIT.txt) |
| [FastLED](https://github.com/FastLED/FastLED) | LED output and primitive types. | [MIT](firmware/licenses/FastLED-MIT.txt) |
| [ArduinoJson](https://github.com/bblanchon/ArduinoJson/tree/v7.4.2) | ESP8266 JSON serialization. | [MIT](firmware/licenses/ArduinoJson-MIT.txt) |
| [ESP8266 Arduino Core](https://github.com/esp8266/Arduino/tree/2.7.4) | PlatformIO framework and board support. | [LGPL-2.1](firmware/licenses/ESP8266-Arduino-LICENSE.txt) with component-specific notices |
| [BearSSL](https://www.bearssl.org/) | SHA-256 through the ESP8266 Core SDK. | MIT |
| [Home Assistant Core](https://github.com/home-assistant/core) and [NumPy](https://github.com/numpy/numpy/tree/v2.3.2) | Integration host and calibration math. | Apache-2.0 and BSD-3-Clause, respectively |

PlatformIO retrieves firmware dependencies by version. Home Assistant installs the declared NumPy dependency. Upstream wiring images are linked from the hardware guide. The wiring diagrams in this repository were written for LumaFir using the verified pin configuration.

The LumaFir logo, recordings, GIFs and still images were supplied or approved for the project’s public demonstration. They are separate from the software license. Permission for unrelated reuse, including redistribution of any underlying audio rights, is not implied. The sample image is a frame from the corresponding original MP4.

# Install and update LumaFir

## First flash

1. Identify the board and pixel type. Follow the [hardware guide](hardware/README.md). Use a verified D1 mini with 4 MiB Flash for the persistent profile. Start with low brightness, correct LED power and common ground.
2. Install Python and [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html). From the repository root run:

   ```sh
   python -m venv .venv
   # Activate .venv for your operating system.
   python -m pip install platformio==6.1.18
   ```

3. Copy `firmware/include/local_config.example.h` to `firmware/include/local_config.h`. The local file is ignored by Git. Set the Wi-Fi SSID and passphrase for a trusted 2.4 GHz LAN, pixel count, GPIO, pixel type, order and a safe initial brightness limit. Generate two different random values of at least 32 printable characters for `GT_API_TOKEN` and `GT_CALIBRATION_TOKEN`. Store both in a password manager. The second token enables calibration and is needed for OTA. Leave the legacy Wi-Fi import disabled for a fresh installation.
4. For this verified D1 mini layout, first reserve the journal sectors documented below. Enable `GT_AUTONOMY_FLASH_ADDRESS` with the example address to persist maps, preferences and playback. The build without it can run live controls, but the map and settings do not survive a reboot. The Setup AP is optional and requires the journal. A protected temporary AP can be enabled with `GT_SETUP_PASSWORD`. Prefer keeping the open AP option disabled.
5. With LEDs disconnected or safely powered, connect USB. Identify the serial port locally. Before replacing another firmware, follow [Espressif’s read-flash instructions](https://docs.espressif.com/projects/esptool/en/latest/esp8266/esptool/basic-commands.html) to make a complete private backup. Verify the detected Flash size and do not erase the chip as part of routine installation.

   ```sh
   pio device list
   pio run -d firmware -e esp8266_stock_timing
   pio run -d firmware -e esp8266_stock_timing -t upload --upload-port <your-usb-port>
   ```

6. Find the controller in the router’s DHCP client list and optionally reserve its address. Test Solid at low brightness. Check red, green and blue one at a time. If the output swaps channels, correct the local profile and rebuild.

The `lumafir-esp8266-example-build` CI artifact contains a binary built with empty credentials and its checksum. That profile leaves networking and rendering off. Build with the existing private profile for an operational controller.

### Flash layout

The verified board has 4 MiB Flash. The persistent profile expects exclusive use of paired raw sectors for legacy/settings journals at `0x300000`, `0x302000`, `0x306000`, `0x328000` and `0x32A000`, the map at `0x304000`, V5 settings at `0x32C000`, V5 Spiral presets at `0x32E000`, V6 settings at `0x330000`, rebuilt Spiral presets at `0x332000`, Snake presets at `0x334000`, and the original preset banks from `0x308000` with stride `0x2000`. Do not mount or write another filesystem over those sectors. Existing non-LumaFir data at these addresses needs an installation-specific migration decision. Existing LumaFir journal data and maps should be kept.

## Home Assistant

Home Assistant Core 2026.11.2 is the tested baseline for integration 0.8.1.

1. **HACS:** open HACS → Custom repositories, add `https://github.com/Egorka555/LumaFir` as **Integration**, then download LumaFir. Enable prerelease versions in HACS if selecting the beta. See [HACS Custom Repositories](https://www.hacs.xyz/docs/faq/custom_repositories/). **Manual:** copy the entire `custom_components/gyvertwink_custom` folder to `config/custom_components/gyvertwink_custom`, including `frontend/`, `brand/` and `translations/`.
2. Restart Home Assistant. In Settings → Devices & services → Add integration choose **LumaFir**. Enter the device address, port 80 unless configured otherwise, API token and optional calibration token. Keep existing LumaFir entries when updating. Device, entity and automation identifiers continue using the existing domain.
3. In Settings → Dashboards → Resources, add `/gyvertwink-custom/calibration/studio.mjs?v=0.8.1` as **JavaScript Module**. Advanced Mode may be required to manage resources. Create or open a dashboard named LumaFir, add a manual card using [`studio-card.yaml`](../ui/studio-card.yaml), and set its `entity` to your actual LumaFir light entity. Enable Show in sidebar for that dashboard if desired.
4. Reopen the dashboard and perform a full reload after an update. Keep only one version of the LumaFir Studio JS resource. The panel header carries the logo across tabs. Native integration/device cards use local brand assets where supported. Dashboard sidebar entries use Home Assistant’s icon picker. Marketplace/catalog branding is managed by the corresponding platform.

## Calibration

1. Keep the LED order and routing fixed. Use the Calibrate tab as a Home Assistant administrator with the separate calibration token configured. Open Home Assistant on a trusted HTTPS origin that can request camera permission. Use a stationary camera with stable framing and reduced background lighting.
2. For a 2D map, capture the tree from the front. For 3D, follow the in-panel prompts for front, left and right captures. Check that each view captures the full tree and review missed points or warnings. The solver combines views and offers an estimate for some missed LEDs.
3. Preview and save the map to the controller, then verify its dimensions and count under Settings. Download a private backup. Recalibrate after moving LEDs. The 3D effects are offered only when the controller reports the required map.

## Updates and recovery

1. Save a private backup of the map and settings from LumaFir. Keep the same validated hardware and private network profile.
2. In the verified OTA profile (4 MiB D1 mini, 395 LEDs, GPIO5, RGB and firmware 0.5.4+), build as above. The generated `firmware.bin.sha256` belongs next to the binary. The image must embed the same API and technical tokens as the running controller and have a distinct firmware version.
3. Run the uploader on the trusted LAN with the address and identifier shown for your own ESP. The script prompts for tokens if a private config is omitted.

   ```sh
   python tools/ota_upload.py firmware/.pio/build/esp8266_stock_timing/firmware.bin \
     --host <controller-ipv4> --device <controller-id> --version <firmware-version>
   ```

   The script exports settings and map, verifies the upload and checks the running version after restart. Keep the backup private. An interrupted upload before commit leaves the previous image active. There is no automatic rollback after the bootloader installs a committed image.
4. On an unsupported profile or for recovery, use USB. If you need to revert to the original firmware, restore the verified private full-Flash backup only to the correct device. An old backup also restores its then-current settings. Never interchange full dumps between devices.

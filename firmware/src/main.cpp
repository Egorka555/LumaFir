#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include <FastLED.h>
#include <Updater.h>
#include <bearssl/bearssl_hash.h>

#include "button_input.h"
#include "calibration_session.h"
#include "effect_render.h"
#include "advanced_render.h"
#include <new>
#include "effect_presets.h"
#include "flash_slots.h"
#include "pairing.h"
#include "ota_session.h"
#include "playback_json.h"
#include "settings_journal.h"
#include "setup_portal.h"

#if defined(GT_RELEASE_PROFILE)
#include "release_config.h"
#elif defined(GT_LOCAL_CONFIG_AVAILABLE)
#include "local_config.h"
#else
#include "local_config.example.h"
#endif

namespace {
constexpr char version[] = "0.7.0";
constexpr char statePath[] = "/api/v1/state";
constexpr char effectsPath[] = "/api/v1/effects";
constexpr char capabilitiesPath[] = "/api/v1/capabilities";
#ifndef GT_API_TOKEN
#define GT_API_TOKEN ""
#endif
// Tokens built into a private local_config.h take precedence. Without them the
// controller makes its own on first start and hands them out while paired.
constexpr char builtInToken[] = GT_API_TOKEN;
#ifdef GT_CALIBRATION_TOKEN
constexpr char builtInCalibrationToken[] = GT_CALIBRATION_TOKEN;
#else
constexpr char builtInCalibrationToken[] = "";
#endif
static_assert(sizeof(builtInToken) <= gyvertwink::tokenCapacity + 1 &&
              sizeof(builtInCalibrationToken) <= gyvertwink::tokenCapacity + 1,
              "Tokens in local_config.h must be at most 64 characters");
gyvertwink::AccessTokens access;
const char* const token = access.api;
const char* const calibrationToken = access.technical;
#ifdef GT_FPS_BENCHMARK
uint32_t frameIntervalMs = 33;
#else
constexpr uint32_t frameIntervalMs = 33;
#endif
constexpr uint32_t saveDelayMs = 2000;

using gyvertwink::Effect;
using gyvertwink::EffectSettings;
using gyvertwink::LightState;
using gyvertwink::Preferences;

struct OtaStorage {
    bool begin(size_t size) { return Update.begin(size, U_FLASH); }
    bool write(uint8_t* bytes, size_t size) { return Update.write(bytes, size)==size; }
    bool finish() { return Update.end(false); }
    void cancel() { if (Update.isRunning()) Update.end(false); }
};

struct OtaSha256 {
    br_sha256_context context;
    void begin() { br_sha256_init(&context); }
    void add(const uint8_t* bytes, size_t size) { br_sha256_update(&context,bytes,size); }
    void finish(uint8_t* digest) { br_sha256_out(&context,digest); }
};

gyvertwink::OtaSession<OtaStorage,OtaSha256> ota;
Preferences config;
gyvertwink::PresetTransfer presetTransfer;
LightState& state = config.light;
gyvertwink::Playback playback;
gyvertwink::CalibrationSession calibration;
gyvertwink::ScheduleClock scheduleClock;
#if defined(GT_SETUP_OPEN_AP)
gyvertwink::SetupPortal portal(nullptr);
#elif defined(GT_SETUP_PASSWORD)
gyvertwink::SetupPortal portal(GT_SETUP_PASSWORD);
#else
gyvertwink::SetupPortal portal("");
#endif
#ifdef GT_AUTONOMY_FLASH_ADDRESS
gyvertwink::FlashSlots legacyFlash(GT_AUTONOMY_FLASH_ADDRESS);
gyvertwink::FlashSlots flash044(0x302000UL);
gyvertwink::FlashSlots flash052(0x306000UL);
gyvertwink::FlashSlots flashV3(gyvertwink::settingsV3Address);
gyvertwink::FlashSlots flashV4(gyvertwink::settingsV4Address);
gyvertwink::FlashSlots flashV5(gyvertwink::settingsV5Address);
gyvertwink::FlashSlots flash(gyvertwink::settingsV6Address);
gyvertwink::FlashSlots mapFlash(0x304000UL);
gyvertwink::FlashSlots accessFlash(gyvertwink::pairingAddress);
#else
gyvertwink::FlashSlots legacyFlash(0);
gyvertwink::FlashSlots flash044(0);
gyvertwink::FlashSlots flash052(0);
gyvertwink::FlashSlots flashV3(0);
gyvertwink::FlashSlots flashV4(0);
gyvertwink::FlashSlots flashV5(0);
gyvertwink::FlashSlots flash(0);
gyvertwink::FlashSlots mapFlash(0);
gyvertwink::FlashSlots accessFlash(0);
#endif
gyvertwink::Journal<gyvertwink::AccessTokens, gyvertwink::FlashSlots> accessJournal(accessFlash);
gyvertwink::PairingWindow pairing;
bool builtInTokens = false;
gyvertwink::Journal<Preferences, gyvertwink::FlashSlots, 6> journal(flash);
static_assert(sizeof(gyvertwink::JournalRecord<Preferences>) <= 4096, "Settings record exceeds one Flash sector");
using Geometry = gyvertwink::SpatialMap<GT_LED_COUNT>;
Geometry geometry;
gyvertwink::Journal<Geometry, gyvertwink::FlashSlots> mapJournal(mapFlash);
bool savePending = false;
uint32_t saveAt = 0;
CRGB pixels[GT_LED_COUNT];
CRGB transitionPixels[GT_LED_COUNT];
gt_three::Rgb advancedPixels[GT_LED_COUNT];
gyvertwink::AdvancedRenderer<GT_LED_COUNT> normalRenderer;
gyvertwink::AdvancedRenderer<GT_LED_COUNT> previewRenderer;
gyvertwink::AdvancedOptions previewOptions;
ESP8266WebServer server(80);
String deviceId;
uint32_t lastFrame = 0;
uint32_t frameRunUs = 0;
uint32_t frameInterval = 0;
#ifdef GT_FPS_BENCHMARK
uint32_t measuredFrames = 0;
uint32_t previousFrameStart = 0;
uint32_t computeTotalUs = 0;
uint32_t outputTotalUs = 0;
uint32_t intervalsOver60FpsBudget = 0;
uint32_t intervalsOver40FpsBudget = 0;
#endif
uint32_t phases[gyvertwink::effectCount] = {};
uint32_t transitionStarted = 0;
uint16_t transitionLength = 0;
bool snapshotTransition = false;
Effect lastEffect = Effect::Solid;
Effect previousEffect = Effect::Solid;
EffectSettings previewSettings;

static_assert(GT_LED_COUNT > 0 && GT_LED_COUNT <= 500, "LED count must be 1..500");
static_assert(GT_LED_MAX_LEVEL >= 1 && GT_LED_MAX_LEVEL <= 255, "Invalid output limit");

struct WifiCredentials {
    char ssid[33] = GT_WIFI_SSID;
    char password[65] = GT_WIFI_PASSWORD;
};
WifiCredentials credentials;

bool loadWifiCredentials(WifiCredentials& credentials) {
#ifdef GT_STOCK_WIFI_EEPROM_ADDRESS
    // Stock SimplePortal v1.2: SSID[32], pass[32], mode, EEManager key.
    uint32_t words[17];
    if (!ESP.flashRead(GT_STOCK_WIFI_EEPROM_ADDRESS, words, sizeof(words))) {
        return false;
    }
    const auto* record = reinterpret_cast<const uint8_t*>(words);
    if (record[64] != WIFI_STA || record[65] != 'a') return false;
    memcpy(credentials.ssid, record, 32);
    memcpy(credentials.password, record + 32, 32);
    credentials.ssid[32] = '\0';
    credentials.password[32] = '\0';
#endif
    return credentials.ssid[0] != '\0' && strlen(credentials.password) >= 8;
}

bool ready(Effect effect) {
    if (effect == Effect::Spiral && !gt_spiral::validGeometry(geometry.points, GT_LED_COUNT)) return false;
    const auto dimensions = gyvertwink::catalogItem(effect).dimensions;
    return !dimensions || (geometry.valid() && geometry.dimensions >= dimensions);
}

Effect displayEffect() {
    const auto effect = playback.effect(config);
    return ready(effect) ? effect : Effect::Solid;
}

CRGB colorAt(Effect effect, uint16_t index, const EffectSettings& settings) {
    return gyvertwink::renderPixel(
        effect, settings, config, geometry.points[index], index, GT_LED_COUNT,
        phases[static_cast<uint8_t>(effect)] / 1000
    );
}

const EffectSettings& effectSettings(Effect effect) {
    return config.settings[static_cast<uint8_t>(effect)];
}

void render(uint32_t now) {
    if (calibration.active()) return;
    if (playback.previewing() || !state.on) normalRenderer.pause();
    const uint32_t started = micros();
    const uint32_t elapsed = now - lastFrame;
    lastFrame = now;
    const Effect effect = displayEffect();
    if (lastEffect != effect) {
        previousEffect = lastEffect;
        lastEffect = effect;
        transitionStarted = now;
        transitionLength = 0;
        snapshotTransition = gyvertwink::hasAdvancedOptions(previousEffect) ||
                             gyvertwink::hasAdvancedOptions(effect);
        if (config.active && !playback.previewing()) {
            const auto& list = config.playlists[config.active - 1];
            const auto seconds = list.cues[playback.index()].seconds;
            transitionLength = min<uint32_t>(list.transitionMs, 1000UL * (seconds ? seconds : list.seconds));
            if (transitionLength && snapshotTransition) memcpy(transitionPixels, pixels, sizeof(pixels));
        }
    }
    if (now - transitionStarted >= transitionLength) transitionLength = 0;
    if (!state.on && !playback.previewing()) {
        transitionLength = 0;
        fill_solid(pixels, GT_LED_COUNT, CRGB::Black);
    } else if (effect == Effect::Solid && !transitionLength) {
        (playback.previewing() ? previewRenderer : normalRenderer).reset();
        const auto& settings = playback.previewing() ? previewSettings : effectSettings(effect);
        fill_solid(pixels, GT_LED_COUNT, colorAt(effect, 0, settings));
    } else {
        const auto& settings = playback.previewing() ? previewSettings : effectSettings(effect);
        auto advance = [elapsed](Effect item, const EffectSettings& parameters) {
            auto& phase = phases[static_cast<uint8_t>(item)];
            phase = gyvertwink::advancePhase(
                phase, elapsed, parameters.speed, parameters.reverse && item != Effect::Gradient
            );
        };
        const bool advanced = gyvertwink::hasAdvancedOptions(effect);
        auto& renderer = playback.previewing() ? previewRenderer : normalRenderer;
        if (!advanced) {
            renderer.reset();
            advance(effect, settings);
        }
        const bool frameReady = advanced && renderer.draw(
            effect, geometry, now, settings, playback.previewing() ? previewOptions : config.advanced, advancedPixels,
            [&settings, effect](uint8_t heat) {
                if (!settings.palette) return effect == Effect::Fire ? gt_fire::WarmPalette{}(heat) : gt_moving::cycleColor(heat/36U);
                const auto color = gyvertwink::paletteColor(config, settings.palette, heat);
                return gt_three::Rgb(color.r, color.g, color.b);
            }
        );
        if (transitionLength && !snapshotTransition) advance(previousEffect, effectSettings(previousEffect));
        const uint8_t mix = transitionLength
            ? (255UL * (now - transitionStarted)) / transitionLength : 255;
        for (uint16_t i = 0; i < GT_LED_COUNT; ++i) {
            const auto& rgb = advancedPixels[i];
            const CRGB current = advanced ? (frameReady ? CRGB(rgb.r, rgb.g, rgb.b) : CRGB(CRGB::Black))
                                          : colorAt(effect, i, settings);
            pixels[i] = transitionLength
                ? blend(snapshotTransition ? transitionPixels[i]
                                           : colorAt(previousEffect, i, effectSettings(previousEffect)), current, mix)
                : current;
        }
    }
    FastLED.setBrightness(gyvertwink::outputLevel(state.brightness, GT_LED_MAX_LEVEL));
#ifdef GT_FPS_BENCHMARK
    const uint32_t outputStarted = micros();
#endif
    FastLED.show();
    frameRunUs = micros() - started;
    frameInterval = elapsed;
#ifdef GT_FPS_BENCHMARK
    ++measuredFrames;
    computeTotalUs += outputStarted - started;
    outputTotalUs += frameRunUs - (outputStarted - started);
    if (previousFrameStart) {
        const uint32_t interval = started - previousFrameStart;
        intervalsOver60FpsBudget += interval > 16667;
        intervalsOver40FpsBudget += interval > 25000;
    }
    previousFrameStart = started;
#endif
}

void markChanged(uint32_t now) {
    if (!journal.writable()) return;
    savePending = true;
    saveAt = now + saveDelayMs;
}

#ifdef GT_BUTTON_PIN
static_assert(GT_BUTTON_PIN != GT_LED_PIN, "Button and LED data must use different GPIO");
gyvertwink::ClickButton button;

bool buttonPressed() {
    return digitalRead(GT_BUTTON_PIN) == LOW;  // Contact to GND, pull-up to 3.3 V.
}

// Double click: switch the garland on or off.
void buttonTogglePower(uint32_t now) {
    playback.endPreview(now);
    state.on = !state.on;
    playback.restartInterval(now);
    markChanged(now);
    render(now);
}

// Single click: next effect. An active playlist moves to its next cue,
// otherwise the next effect that this controller can render is selected.
void buttonNextEffect(uint32_t now) {
    const bool previewEnded = playback.endPreview(now);
    if (!state.on) {
        if (previewEnded) render(now);
        return;
    }
    if (config.active) {
        playback.step(config, now, 1, ESP.random());
    } else {
        const uint8_t current = static_cast<uint8_t>(displayEffect());
        for (uint8_t offset = 1; offset < gyvertwink::effectCount; ++offset) {
            const auto candidate = static_cast<Effect>((current + offset) % gyvertwink::effectCount);
            if (ready(candidate)) {
                state.effect = candidate;
                markChanged(now);
                break;
            }
        }
    }
    render(now);
}

void buttonTick(uint32_t now) {
    if (calibration.active()) {
        button.begin(buttonPressed(), now);  // Calibration owns the LEDs; drop clicks.
        return;
    }
    switch (button.tick(buttonPressed(), now)) {
        case gyvertwink::ButtonEvent::Single: buttonNextEffect(now); break;
        case gyvertwink::ButtonEvent::Double: buttonTogglePower(now); break;
        case gyvertwink::ButtonEvent::Hold: pairing.open(now, gyvertwink::pairingWindowMs); break;
        case gyvertwink::ButtonEvent::None: break;
    }
}
#endif

void configureClock() {
    scheduleClock.reset();
    if (config.schedule.enabled) {
        configTime(config.schedule.timezone, "pool.ntp.org", "time.cloudflare.com", "");
    }
}

// Serialize through a fixed buffer instead of duplicating JSON in a String.
struct JsonStream {
    WiFiClient client;
    uint8_t bytes[256];
    size_t used = 0;
    explicit JsonStream(WiFiClient value) : client(value) {}
    void flush() { if (used) client.write(bytes, used); used = 0; yield(); }
    size_t write(uint8_t value) { bytes[used++] = value; if (used == sizeof(bytes)) flush(); return 1; }
    size_t write(const uint8_t* values, size_t count) {
        for (size_t i = 0; i < count; ++i) write(values[i]);
        return count;
    }
};
void sendJson(int status, const JsonDocument& doc) {
    if (doc.overflowed()) { server.send(503, "application/json", "{\"error\":\"json_memory\"}"); return; }
    server.sendHeader("Cache-Control", "no-store");
    server.setContentLength(measureJson(doc));
    server.send(status, "application/json", "");
    JsonStream stream(server.client());
    serializeJson(doc, stream);
    stream.flush();
}

void sendError(int status, const char* error) {
    JsonDocument doc;
    doc["error"] = error;
    sendJson(status, doc);
}

bool calibrationEnabled() {
    return gyvertwink::validToken(calibrationToken) && strcmp(calibrationToken, token) != 0;
}

bool authorize(bool technical = false) {
    const String value = server.header("Authorization");
    constexpr char prefix[] = "Bearer ";
    constexpr size_t prefixLength = sizeof(prefix) - 1;
    const auto* expected = technical ? calibrationToken : token;
    const size_t tokenLength = strnlen(expected, gyvertwink::tokenCapacity + 1);
    if ((!technical || calibrationEnabled()) && tokenLength >= 32 &&
        value.length() == prefixLength + tokenLength &&
        value.startsWith(prefix)) {
        uint8_t difference = 0;
        for (size_t i = 0; i < tokenLength; ++i) {
            difference |= value[prefixLength + i] ^ expected[i];
        }
        if (difference == 0) {
            const auto& uri = server.uri();
            if (ota.active() && uri != statePath && uri != capabilitiesPath &&
                uri != "/api/v1/ota" && uri != "/api/v1/ota/commit") {
                sendError(409, "ota_active");
                return false;
            }
            return true;
        }
    }
    sendError(401, "unauthorized");
    return false;
}

void sendState() {
    JsonDocument doc;
    doc["device_id"] = deviceId;
    doc["on"] = state.on || playback.previewing();
    doc["brightness"] = state.brightness;
    const auto effect = displayEffect();
    doc["effect"] = gyvertwink::effectId(effect);
    doc["playlist"] = config.active;
    doc["paused"] = config.paused;
    doc["preview"] = playback.previewing();
    doc["position"] = config.active ? playback.index() + 1 : 0;
    doc["save_pending"] = savePending;
    doc["calibrating"] = calibration.active();
    const auto& settings = playback.previewing() ? previewSettings : effectSettings(effect);
    doc["speed"] = settings.speed;
    doc["scale"] = settings.scale;
    doc["reverse"] = settings.reverse;
    doc["palette"] = settings.palette;
    if (gyvertwink::hasAdvancedOptions(effect)) {
        gyvertwink::writeAdvanced(doc["options"].to<JsonObject>(), effect,
                                 playback.previewing() ? previewOptions : config.advanced, settings);
    }
    doc["map_dimensions"] = geometry.dimensions;
    doc["frame_us"] = frameRunUs;
    doc["frame_interval_ms"] = frameInterval;
#ifdef GT_FPS_BENCHMARK
    JsonObject bench = doc["benchmark"].to<JsonObject>();
    bench["cpu_mhz"] = ESP.getCpuFreqMHz();
    bench["frames"] = measuredFrames;
    bench["clock_ms"] = millis();
    bench["compute_us"] = computeTotalUs;
    bench["output_us"] = outputTotalUs;
    bench["over_16_67_ms"] = intervalsOver60FpsBudget;
    bench["over_25_ms"] = intervalsOver40FpsBudget;
#endif
    sendJson(200, doc);
}

bool authorizeWrite(bool technical = false, bool otaCommand = false) {
    if (!authorize(technical)) return false;
    if (server.header("X-GT-Device") != deviceId) {
        sendError(412, "device_mismatch");
        return false;
    }
    if (ota.active() && !otaCommand) {
        sendError(409, "ota_active");
        return false;
    }
    if (!technical && calibration.active()) {
        sendError(409, "calibration_active");
        return false;
    }
    return true;
}

void showCalibration(int index) {
    fill_solid(pixels, GT_LED_COUNT, CRGB::Black);
    if (index >= 0) pixels[index] = CRGB::White;
    FastLED.setBrightness(min<uint8_t>(GT_LED_MAX_LEVEL, 160));
    FastLED.show();
}

void finishCalibration(uint32_t now) {
    calibration.finish();
    if (config.active && !config.paused) playback.resume(now);
    transitionLength = 0;
    lastEffect = displayEffect();
    lastFrame = now;
    render(now);
}

bool readJson(JsonDocument& doc, size_t limit, uint8_t depth);

void calibrationCommand(HTTPMethod method) {
    if (!authorizeWrite(true)) return;
    const auto now = millis();
    if (calibration.expired(now)) finishCalibration(now);
    JsonDocument result;
    if (method == HTTP_POST) {
        const uint32_t session = ESP.random() | 1;
        if (!calibration.start(session, now)) return sendError(409, "calibration_active");
        normalRenderer.pause();
        playback.endPreview(now);
        if (config.active && !config.paused) playback.pause(now);
        showCalibration(-1);
        result["session"] = session;
        result["led_count"] = GT_LED_COUNT;
    } else {
        JsonDocument input;
        if (!readJson(input, 112, 2)) return;
        const JsonVariantConst session = input["session"];
        if (!session.is<uint32_t>() || !calibration.matches(session.as<uint32_t>(), now)) {
            return sendError(409, "calibration_session_lost");
        }
        if (method == HTTP_PUT) {
            const JsonVariantConst index = input["index"];
            if (input.size() != 2 || !index.is<int>() ||
                !calibration.select(session.as<uint32_t>(), index.as<int>(), GT_LED_COUNT, now)) {
                return sendError(400, "invalid_led_index");
            }
            showCalibration(index.as<int>());
            result["index"] = index;
        } else {
            if (input.size() != 1) return sendError(400, "invalid_calibration_command");
            finishCalibration(now);
            result["restored"] = true;
        }
    }
    sendJson(200, result);
}

bool readJson(JsonDocument& doc, size_t limit, uint8_t depth) {
    if (server.header("Content-Type") != "application/json") {
        sendError(415, "expected_json");
        return false;
    }
    const String body = server.arg("plain");
    if (body.length() > limit) {
        sendError(413, "request_too_large");
        return false;
    }
    if (deserializeJson(doc, body, DeserializationOption::NestingLimit(depth)) ||
        !doc.is<JsonObject>()) {
        sendError(400, "invalid_json_object");
        return false;
    }
    return true;
}

void updateState() {
    if (!authorizeWrite()) return;
    JsonDocument doc;
    if (!readJson(doc, 192, 2)) return;
    LightState next = state;
    if (!gyvertwink::applyPatch(doc.as<JsonObjectConst>(), next)) {
        sendError(400, "invalid_state_patch");
        return;
    }
    if (doc["effect"].is<const char*>() && !ready(next.effect)) {
        return sendError(409, "effect_requires_map");
    }
    const uint32_t now = millis();
    playback.endPreview(now);
    const bool manualEffect = doc["effect"].is<const char*>() && config.active;
    if (state.on != next.on) playback.restartInterval(now);
    if (manualEffect || state.on != next.on || state.brightness != next.brightness ||
        state.effect != next.effect) markChanged(now);
    state = next;
    if (manualEffect) {
        config.active = 0;
        config.paused = false;
        playback.reset(config, now);
    }
    render(now);
    sendState();
}

void sendPlaylists() {
    JsonDocument doc;
    gyvertwink::writePlaylists(doc, config);
    sendJson(200, doc);
}

void updatePlaylists() {
    if (!authorizeWrite()) return;
    JsonDocument doc;
    if (!readJson(doc, 4800, 7)) return;
    if (!gyvertwink::replacePlaylists(doc.as<JsonObjectConst>(), config)) {
        sendError(400, "invalid_playlists");
        return;
    }
    const auto now = millis();
    playback.reset(config, now);
    markChanged(now);
    render(now);
    sendPlaylists();
}

void updatePlayback() {
    if (!authorizeWrite()) return;
    JsonDocument doc;
    if (!readJson(doc, 192, 2)) return;
    const auto now = millis();
    const JsonVariantConst action = doc["action"];
    if (action == "activate" && doc.size() == 2 && doc["playlist"].is<uint8_t>()) {
        Preferences candidate = config;
        candidate.active = doc["playlist"].as<uint8_t>();
        candidate.paused = false;
        if (!gyvertwink::valid(candidate)) {
            sendError(400, "invalid_playlist");
            return;
        }
        config = candidate;
        playback.reset(config, now);
        markChanged(now);
    } else if (doc.size() == 1 && config.active && !playback.previewing() &&
               (action == "pause" || action == "resume")) {
        const bool paused = action == "pause";
        if (config.paused != paused) {
            config.paused = paused;
            if (paused) playback.pause(now);
            else playback.resume(now);
            markChanged(now);
        }
    } else if (doc.size() == 1 && config.active && !playback.previewing() &&
               (action == "next" || action == "previous")) {
        playback.step(config, now, action == "next" ? 1 : -1, ESP.random());
    } else {
        sendError(400, "invalid_playback_action");
        return;
    }
    render(now);
    sendState();
}

void startPreview() {
    if (!authorizeWrite()) return;
    JsonDocument doc;
    if (!readJson(doc, 2048, 5)) return;
    Effect effect;
    const auto seconds = doc["seconds"] | 30;
    const JsonObjectConst settings = doc["settings"].as<JsonObjectConst>();
    const bool hasSeconds = !doc["seconds"].isUnbound();
    const bool hasSettings = !doc["settings"].isUnbound();
    const size_t expectedKeys = 1 + hasSeconds + hasSettings;
    if (doc.size() != expectedKeys || !gyvertwink::readEffect(doc["effect"], effect) ||
        seconds < 1 || seconds > 120 ||
        (hasSeconds && !doc["seconds"].is<uint8_t>()) ||
        (hasSettings && settings.isNull())) {
        sendError(400, "invalid_preview");
        return;
    }
    if (!ready(effect)) return sendError(409, "effect_requires_map");
    auto candidate = effectSettings(effect);
    const bool continuing = playback.previewing() && playback.effect(config) == effect;
    auto options = continuing ? previewOptions : config.advanced;
    if (continuing) candidate = previewSettings;
    if (!settings.isNull() && !gyvertwink::patchEffectSettings(settings, candidate, effect, &options)) {
        sendError(400, "invalid_effect_settings");
        return;
    }
    if (!gyvertwink::validSettings(config, candidate)) return sendError(400, "invalid_palette");
    const auto now = millis();
    previewSettings = candidate;
    const auto& before = previewOptions.paint;
    const auto& after = options.paint;
    const bool paintColorsChanged = effect == Effect::Paint &&
        (before.colorCount != after.colorCount || before.colorMode != after.colorMode ||
         memcmp(before.colors, after.colors, after.colorCount * sizeof(gt_three::Rgb)));
    if (!continuing || paintColorsChanged) {
        previewRenderer.reset();
    }
    previewOptions = options;
    playback.startPreview(effect, now, seconds * 1000UL);
    render(now);
    sendState();
}

void endPreview(bool save) {
    if (!authorizeWrite()) return;
    const auto now = millis();
    if (save) {
        if (!playback.previewing()) {
            sendError(409, "no_preview");
            return;
        }
        state.effect = playback.effect(config);
        state.on = true;
        config.settings[static_cast<uint8_t>(state.effect)] = previewSettings;
        if (gyvertwink::hasAdvancedOptions(state.effect)) {
            config.advanced = previewOptions;
            normalRenderer = previewRenderer;
        }
        config.active = 0;
        config.paused = false;
        playback.reset(config, now);
        markChanged(now);
    } else {
        playback.endPreview(now);
    }
    render(now);
    sendState();
}

void sendSchedule() {
    JsonDocument doc;
    const auto& schedule = config.schedule;
    doc["enabled"] = schedule.enabled;
    doc["timezone"] = schedule.timezone;
    JsonArray events = doc["events"].to<JsonArray>();
    for (uint8_t i = 0; i < schedule.count; ++i) {
        JsonObject event = events.add<JsonObject>();
        event["days"] = schedule.events[i].days;
        event["minute"] = schedule.events[i].minute;
        event["on"] = schedule.events[i].on;
    }
    sendJson(200, doc);
}

void updateSchedule() {
    if (!authorizeWrite()) return;
    JsonDocument doc;
    if (!readJson(doc, 1400, 5)) return;
    const auto events = doc["events"].as<JsonArrayConst>();
    const auto zone = doc["timezone"].as<JsonString>();
    gyvertwink::Schedule schedule;
    if (doc.size() != 3 || !doc["enabled"].is<bool>() || !zone.size() ||
        zone.size() >= sizeof(schedule.timezone) || events.isNull() ||
        events.size() > gyvertwink::scheduleSlots) {
        return sendError(400, "invalid_schedule");
    }
    schedule.enabled = doc["enabled"].as<bool>();
    for (size_t i = 0; i < zone.size(); ++i) {
        const unsigned char ch = zone.c_str()[i];
        if (!ch || (!isalnum(ch) && !strchr("+-:,.<>/", ch))) {
            return sendError(400, "invalid_timezone");
        }
    }
    memcpy(schedule.timezone, zone.c_str(), zone.size());
    for (JsonObjectConst item : events) {
        if (item.size() != 3 || !item["days"].is<uint8_t>() ||
            !item["minute"].is<uint16_t>() || !item["on"].is<bool>()) {
            return sendError(400, "invalid_schedule_event");
        }
        auto& event = schedule.events[schedule.count++];
        event.days = item["days"].as<uint8_t>();
        event.minute = item["minute"].as<uint16_t>();
        event.on = item["on"].as<bool>();
    }
    if (!gyvertwink::valid(schedule)) return sendError(400, "invalid_schedule_event");
    config.schedule = schedule;
    configureClock();
    markChanged(millis());
    sendSchedule();
}

void libraryCommand(bool replace) {
    if (replace) {
        if (!authorizeWrite()) return;
        JsonDocument input;
        if (!readJson(input, 4500, 8)) return;
        if (!gyvertwink::replaceEffectsLibrary(input.as<JsonObjectConst>(), config)) {
            return sendError(400, "invalid_effects_library");
        }
        const auto now = millis();
        playback.endPreview(now);
        markChanged(now);
        render(now);
    } else if (!authorize()) {
        return;
    }
    JsonDocument output;
    gyvertwink::writeEffectsLibrary(output, config);
    sendJson(200, output);
}

template<typename Bank>
void loadPreviousPresets(Bank&) {}

template<typename LegacyBank, uint32_t Schema>
bool migratePresetBank(uint32_t address, gyvertwink::SpiralPresetBank& bank) {
    auto* previous = new (std::nothrow) LegacyBank;
    if (!previous) return false;
    gyvertwink::FlashSlots slots(address);
    gyvertwink::Journal<LegacyBank, gyvertwink::FlashSlots, Schema> old(slots);
    const bool found = old.load(*previous);
    if (found) gyvertwink::migrateSpiralPresets(*previous, bank);
    delete previous;
    return found;
}
void loadPreviousPresets(gyvertwink::SpiralPresetBank& bank) {
    if (migratePresetBank<gyvertwink::SpiralPresetBankV5, 2>(gyvertwink::spiralPresetsV5Address, bank)) return;
    migratePresetBank<gyvertwink::SpiralPresetBankV4, 1>(gyvertwink::effectPresetAddress +
        uint8_t(Effect::Spiral) * gyvertwink::effectPresetStride, bank);
}

template<typename Bank, uint32_t Schema = 1>
void effectPresetBankCommand(Effect effect, bool write) {
    gyvertwink::FlashSlots storage(effect == Effect::Spiral ? gyvertwink::spiralPresetsV6Address :
                                  effect == Effect::Snake ? gyvertwink::snakePresetsAddress :
                                  gyvertwink::effectPresetAddress + uint8_t(effect)*gyvertwink::effectPresetStride);
    gyvertwink::Journal<Bank, gyvertwink::FlashSlots, Schema> journal(storage);
    static Bank bank;
    const bool saved = journal.load(bank);
    if (!saved) {
        for (auto& slot : bank.slots) slot = typename Bank::Entry{};
        gyvertwink::importLegacyPresets(config, effect, bank);
        loadPreviousPresets(bank);
    }
    if (write) {
        if (!journal.writable()) return sendError(409, "preset_storage_unavailable");
        const auto previousCrc = gyvertwink::checksum(reinterpret_cast<const uint8_t*>(&bank), sizeof(bank));
        JsonDocument input;
        if (!readJson(input, 6400, 8)) return;
        const auto requestedBank = input["slots"].as<JsonArrayConst>();
        const auto palettes = gyvertwink::paletteMask(config);
        const char* operation = input["operation"] | "";
        if (input.size()==2 && !input["validate_slot"].isUnbound() && input["validate_palettes"].is<uint8_t>()) {
            typename Bank::Entry candidate;
            if (!input["validate_slot"].isNull() && !gyvertwink::readEffectPreset(input["validate_slot"].as<JsonObjectConst>(),
                effect, input["validate_palettes"], candidate)) return sendError(400, "invalid_preset_bank");
            JsonDocument valid; valid["valid"] = true; return sendJson(200, valid);
        }
        if (!strcmp(operation, "begin") && input.size()==1) {
            const uint32_t id = ESP.random() | 1U;
            presetTransfer.begin(effect, bank, id, millis());
            JsonDocument result; result["transaction"] = id; return sendJson(200, result);
        }
        if (!strcmp(operation, "stage") && input.size()==4 && input["transaction"].is<uint32_t>() && input["slot"].is<uint8_t>()) {
            if (!presetTransfer.stage<Bank>(effect, input["transaction"], millis(), input["slot"], input["preset"], palettes))
                return sendError(400, "invalid_preset_transfer");
            JsonDocument result; result["valid"] = true; return sendJson(200, result);
        }
        if (!strcmp(operation, "commit") && input.size()==2 && input["transaction"].is<uint32_t>()) {
            const auto result = presetTransfer.finish(effect, input["transaction"], millis(), bank, palettes);
            if (result == gyvertwink::PresetCommand::Conflict) return sendError(409, "preset_changed");
            if (result != gyvertwink::PresetCommand::Ok) return sendError(400, "invalid_preset_transfer");
        } else {
            if (!requestedBank.isNull() && input.size()==2 && input["validate_palettes"].is<uint8_t>()) {
                if (!gyvertwink::readEffectPresetBank(requestedBank, effect, input["validate_palettes"], bank)) {
                    return sendError(400, "invalid_preset_bank");
                }
                JsonDocument valid;
                valid["valid"] = true;
                return sendJson(200, valid);
            }
            if (!requestedBank.isNull() && input.size()==1) {
                if (!gyvertwink::readEffectPresetBank(requestedBank, effect, palettes, bank)) {
                    return sendError(400, "invalid_preset_bank");
                }
            } else {
                const auto result = gyvertwink::changeEffectPreset(input.as<JsonObjectConst>(), effect, palettes, bank);
                if (result == gyvertwink::PresetCommand::Conflict) return sendError(409, "preset_changed");
                if (result != gyvertwink::PresetCommand::Ok) return sendError(400, "invalid_preset_command");
            }
        }
        const auto nextCrc = gyvertwink::checksum(reinterpret_cast<const uint8_t*>(&bank), sizeof(bank));
        if (previousCrc != nextCrc && !journal.save(bank)) return sendError(503, "preset_save_failed");
    }
    // A moving-effect bank is streamed one slot at a time to bound JSON heap use.
    size_t length = 12 + gyvertwink::effectPresetSlots - 1;
    JsonDocument item;
    for (const auto& slot : bank.slots) {
        item.clear();
        if (slot.value.name[0]) gyvertwink::writeEffectPreset(item.to<JsonVariant>(), effect, slot);
        length += measureJson(item);
    }
    server.sendHeader("Cache-Control", "no-store");
    server.setContentLength(length);
    server.send(200, "application/json", "");
    JsonStream stream(server.client());
    stream.write(reinterpret_cast<const uint8_t*>("{\"slots\":["), 10);
    for (uint8_t i = 0; i < gyvertwink::effectPresetSlots; ++i) {
        if (i) stream.write(',');
        item.clear();
        if (bank.slots[i].value.name[0]) gyvertwink::writeEffectPreset(item.to<JsonVariant>(), effect, bank.slots[i]);
        serializeJson(item, stream);
    }
    stream.write(']'); stream.write('}'); stream.flush();
}

void effectPresetCommand(bool write) {
    if (!(write ? authorizeWrite() : authorize())) return;
    Effect effect;
    if (!gyvertwink::readEffect(server.arg("effect"), effect)) return sendError(400, "invalid_effect");
    if (effect == Effect::Fire) effectPresetBankCommand<gyvertwink::FirePresetBank>(effect, write);
    else if (effect == Effect::Spiral) effectPresetBankCommand<gyvertwink::SpiralPresetBank, 3>(effect, write);
    else if (effect == Effect::Snake) effectPresetBankCommand<gyvertwink::SnakePresetBank>(effect, write);
    else effectPresetBankCommand<gyvertwink::EffectPresetBank>(effect, write);
}

void storeMap() {
    if (!authorizeWrite(true)) return;
    if (calibration.active()) return sendError(409, "calibration_active");
    if (!mapJournal.writable()) return sendError(409, "map_storage_unavailable");
    JsonDocument input;
    if (!readJson(input, GT_LED_COUNT * 6 + 100, 2)) return;
    // WebServer serves one request at a time. Keep the upload buffer off the ESP stack.
    static Geometry candidate;
    if (!gyvertwink::readSpatialMap(input.as<JsonObjectConst>(), candidate)) {
        return sendError(400, "invalid_spatial_map");
    }
    if (!mapJournal.save(candidate)) return sendError(500, "map_write_failed");
    geometry = candidate;
    normalRenderer.reset();
    previewRenderer.reset();
    render(millis());
    JsonDocument output;
    output["dimensions"] = geometry.dimensions;
    output["led_count"] = geometry.ledCount;
    sendJson(200, output);
}

extern "C" uint32_t _FS_start;

bool otaSupported() {
    return calibrationEnabled() && ESP.getFlashChipRealSize()==0x400000UL &&
           ESP.getFlashChipSize()==0x400000UL && uintptr_t(&_FS_start)==0x40500000UL &&
           GT_LED_PIN==5 && GT_LED_COUNT==395 && GT_LED_ORDER==RGB &&
           journal.writable() && mapJournal.writable();
}

void sendOtaStatus() {
    JsonDocument doc;
    doc["device_id"]=deviceId;
    doc["profile"]=gyvertwink::otaProfile;
    doc["chunk_bytes"]=gyvertwink::otaChunkSize;
    doc["max_bytes"]=gyvertwink::otaMaxImage;
    doc["active"]=ota.active();
    doc["offset"]=ota.offset();
    doc["size"]=ota.size();
    doc["restarting"]=ota.restarting();
    doc["free_heap"]=ESP.getFreeHeap();
    doc["max_free_block"]=ESP.getMaxFreeBlockSize();
    sendJson(200,doc);
}

void sendOtaResult(gyvertwink::OtaResult result) {
    using gyvertwink::OtaResult;
    switch (result) {
        case OtaResult::Ok: return sendOtaStatus();
        case OtaResult::Busy: return sendError(409,"ota_busy");
        case OtaResult::Offset: return sendError(409,"ota_offset");
        case OtaResult::Image: return sendError(422,"ota_image_header");
        case OtaResult::Hash: return sendError(422,"ota_checksum");
        case OtaResult::Flash: return sendError(503,"ota_flash");
        case OtaResult::Invalid: return sendError(400,"ota_format");
    }
}

bool authorizeOta() {
    if (!authorizeWrite(true,true)) return false;
    if (!otaSupported() || portal.active() || WiFi.status()!=WL_CONNECTED) {
        sendError(409,"ota_unavailable");
        return false;
    }
    return true;
}

bool flushSettings() {
    if (savePending && !journal.save(config)) return false;
    savePending=false;
    return true;
}

void otaBegin() {
    if (!authorizeOta()) return;
    if (ota.active() || calibration.active() || playback.previewing()) return sendError(409,"ota_busy");
    JsonDocument input;
    if (!readJson(input, 256, 2)) return;
    const auto digest=input["sha256"].as<JsonString>();
    if (input.size()!=3 || !input["size"].is<uint32_t>() || input["profile"]!=gyvertwink::otaProfile ||
        digest.size()!=64) return sendError(400,"ota_format");
    if (!flushSettings()) return sendError(503,"settings_save_failed");
    sendOtaResult(ota.begin(input["size"],digest.c_str(),digest.size(),millis()));
}

void otaAppend() {
    if (!authorizeOta()) return;
    const auto offset=server.arg("offset");
    const auto data=server.arg("plain");
    if (!offset.length() || offset.length()>7 ||
        strspn(offset.c_str(),"0123456789")!=offset.length() || server.header("Content-Type")!="text/plain") {
        return sendError(400,"ota_format");
    }
    sendOtaResult(ota.append(strtoul(offset.c_str(),nullptr,10),data.c_str(),data.length(),millis()));
}

void otaCommit() {
    if (!authorizeOta()) return;
    if (!flushSettings()) {
        ota.cancel();
        return sendError(503,"settings_save_failed");
    }
    sendOtaResult(ota.commit(millis()));
}

void exportSpatialMap() {
    if (!authorizeWrite(true,true)) return;
    JsonDocument doc;
    doc["dimensions"]=geometry.dimensions;
    String packed;
    if (geometry.valid()) {
        if (!packed.reserve(GT_LED_COUNT*geometry.dimensions*2)) return sendError(503,"map_export_memory");
        const char digits[]="0123456789abcdef";
        const auto append=[&](uint8_t byte) {
            packed+=digits[byte>>4];
            packed+=digits[byte&15];
        };
        for (const auto& point : geometry.points) {
            append(point.x);
            append(point.y);
            if (geometry.dimensions==3) append(point.z);
        }
    }
    doc["points"]=packed;
    sendJson(200,doc);
}

void loadAccessTokens() {
    builtInTokens = gyvertwink::validToken(builtInToken);
    if (builtInTokens) {
        strlcpy(access.api, builtInToken, sizeof(access.api));
        strlcpy(access.technical, builtInCalibrationToken, sizeof(access.technical));
        return;
    }
    if (accessJournal.load(access) && gyvertwink::validTokens(access)) return;
    access = gyvertwink::makeTokens([] { return ESP.random(); });
    // Without the reserved sector the tokens last until the next restart only.
    accessJournal.save(access);
}

void sendTokens() {
    JsonDocument doc;
    doc["device_id"] = deviceId;
    doc["firmware_version"] = version;
    doc["api_token"] = token;
    if (calibrationEnabled()) doc["technical_token"] = calibrationToken;
    server.sendHeader("Cache-Control", "no-store");
    sendJson(200, doc);
}

void registerPairing() {
    // First setup: the phone that joined the setup access point gets the tokens.
    server.on("/setup/pair", HTTP_GET, [] {
        if (!portal.servesClient(server)) return server.send(404);
        if (!portal.firstSetup()) return sendError(403, "already_set_up");
        if (!portal.nonceMatches(server.arg("nonce"))) return sendError(400, "invalid_nonce");
        sendTokens();
    });
    // Home network: hand out the tokens while a pairing window is open.
    server.on("/api/v1/pair", HTTP_POST, [] {
        if (ota.active()) return sendError(409, "ota_active");
        if (!pairing.isOpen(millis())) return sendError(403, "pairing_closed");
        sendTokens();
    });
    // A paired client opens or closes the window for another one.
    server.on("/api/v1/pairing", HTTP_POST, [] {
        if (!authorizeWrite()) return;
        JsonDocument input;
        if (!readJson(input, 64, 1)) return;
        const char* action = input["action"] | "";
        const uint32_t now = millis();
        if (!strcmp(action, "open")) pairing.open(now, gyvertwink::pairingWindowMs);
        else if (!strcmp(action, "close")) pairing.close();
        else return sendError(400, "invalid_pairing_action");
        JsonDocument doc;
        doc["open"] = pairing.isOpen(now);
        doc["seconds"] = pairing.secondsLeft(now);
        sendJson(200, doc);
    });
}

void registerApi() {
    const char* headers[] = {"Authorization", "Content-Type", "X-GT-Device"};
    server.collectHeaders(headers, size_t{3});
    server.on(statePath, HTTP_GET, [] {
        if (authorize()) sendState();
    });
    server.on(statePath, HTTP_PATCH, updateState);
    server.on("/api/v1/playlists", HTTP_GET, [] {
        if (authorize()) sendPlaylists();
    });
    server.on("/api/v1/playlists", HTTP_PUT, updatePlaylists);
    server.on("/api/v1/playback", HTTP_POST, updatePlayback);
    server.on("/api/v1/preview", HTTP_POST, startPreview);
    server.on("/api/v1/preview", HTTP_PUT, [] { endPreview(true); });
    server.on("/api/v1/preview", HTTP_DELETE, [] { endPreview(false); });
    server.on("/api/v1/schedule", HTTP_GET, [] {
        if (authorize()) sendSchedule();
    });
    server.on("/api/v1/schedule", HTTP_PUT, updateSchedule);
    server.on("/api/v1/calibration", HTTP_POST, [] { calibrationCommand(HTTP_POST); });
    server.on("/api/v1/calibration", HTTP_PUT, [] { calibrationCommand(HTTP_PUT); });
    server.on("/api/v1/calibration", HTTP_DELETE, [] { calibrationCommand(HTTP_DELETE); });
    server.on("/api/v1/spatial-map", HTTP_GET, exportSpatialMap);
    server.on("/api/v1/spatial-map", HTTP_PUT, storeMap);
    server.on("/api/v1/ota", HTTP_GET, [] { if (authorizeOta()) sendOtaStatus(); });
    server.on("/api/v1/ota", HTTP_POST, otaBegin);
    server.on("/api/v1/ota", HTTP_PUT, otaAppend);
    server.on("/api/v1/ota", HTTP_DELETE, [] {
        if (!authorizeOta()) return;
        if (ota.restarting()) return sendError(409,"ota_restarting");
        ota.cancel();
        sendOtaStatus();
    });
    server.on("/api/v1/ota/commit", HTTP_POST, otaCommit);
    server.on("/api/v1/effect-presets", HTTP_GET, [] { effectPresetCommand(false); });
    server.on("/api/v1/effect-presets", HTTP_PUT, [] { effectPresetCommand(true); });
    server.on("/api/v1/effects-library", HTTP_GET, [] { libraryCommand(false); });
    server.on("/api/v1/effects-library", HTTP_PUT, [] { libraryCommand(true); });
    portal.registerRoutes(server);
    registerPairing();
    server.on(effectsPath, HTTP_GET, [] {
        if (!authorize()) return;
        JsonDocument doc;
        JsonArray effects = doc["effects"].to<JsonArray>();
        JsonArray items = doc["catalog"].to<JsonArray>();
        for (uint8_t i = 0; i < gyvertwink::effectCount; ++i) {
            const Effect effect = static_cast<Effect>(i);
            const auto& base = gyvertwink::catalogItem(effect);
            effects.add(gyvertwink::effectIds[i]);
            JsonObject item = items.add<JsonObject>();
            item["id"] = gyvertwink::effectIds[i];
            item["category"] = base.category;
            item["author"] = base.author;
            item["version"] = base.version;
            item["description"] = base.description;
            item["dimensions"] = base.dimensions;
            item["ready"] = ready(effect);
            if (gyvertwink::hasAdvancedOptions(effect)) {
                auto settings = item["settings"].to<JsonObject>();
                gyvertwink::writeSettings(settings, effectSettings(effect));
                gyvertwink::writeAdvanced(settings["options"].to<JsonObject>(), effect, config.advanced, effectSettings(effect));
            }
        }
        sendJson(200, doc);
    });
    server.on(capabilitiesPath, HTTP_GET, [] {
        if (!authorize()) return;
        JsonDocument doc;
        doc["api_version"] = 1;
        doc["firmware_version"] = version;
        doc["free_heap"] = ESP.getFreeHeap();
        doc["max_free_block"] = ESP.getMaxFreeBlockSize();
        doc["led_count"] = GT_LED_COUNT;
        doc["effects"] = true;
        doc["playlists"] = true;
        doc["preview"] = true;
        doc["persistence"] = journal.writable();
        doc["weekly_schedule"] = true;
        doc["setup_ap"] = portal.enabled();
        doc["effects_library"] = true;
        doc["effect_presets"] = true;
        doc["preset_transactions"] = true;
        doc["moving_effects_schema"] = 2;
        doc["spatial_map"] = mapJournal.writable();
        doc["map_dimensions"] = geometry.dimensions;
        doc["calibration"] = calibrationEnabled();
        doc["ota"] = otaSupported();
        doc["output_limit"] = GT_LED_MAX_LEVEL;
        doc["pairing"] = true;
        doc["pairing_open"] = pairing.isOpen(millis());
        doc["pairing_seconds"] = pairing.secondsLeft(millis());
        sendJson(200, doc);
    });
    server.onNotFound([] {
        if (portal.redirectRequest(server)) return;
        if (authorize()) sendError(404, "not_found");
    });
}
template<typename Payload, uint32_t Schema = 1>
bool migrateSettings(gyvertwink::FlashSlots& slots, void (*migrate)(const Payload&, Preferences&)) {
    // Legacy layouts are only needed at boot. Keep their payload and scratch
    // record off the SDK stack and release the memory before starting Wi-Fi.
    struct MigrationBuffer {
        Payload source;
        gyvertwink::JournalRecord<Payload> record;
    };
    auto* migration = new (std::nothrow) MigrationBuffer;
    if (!migration) return false;
    gyvertwink::Journal<Payload, gyvertwink::FlashSlots, Schema> old(slots);
    const bool found = old.load(migration->source, migration->record);
    if (found) migrate(migration->source, config);
    delete migration;
    return found;
}

void __attribute__((noinline)) restoreSettings() {
    if (journal.load(config) && gyvertwink::valid(config)) return;
    new (&config) Preferences;
    if (migrateSettings<gyvertwink::PreferencesV5, 5>(flashV5, gyvertwink::migrateV5)) {
        if (gyvertwink::valid(config)) { markChanged(millis()); return; }
        new (&config) Preferences;
    }
    if (migrateSettings<gyvertwink::PreferencesV4, 4>(flashV4, gyvertwink::migrateV4)) {
        if (gyvertwink::valid(config)) {
            markChanged(millis());
            return;
        }
        new (&config) Preferences;
    }
    if (migrateSettings<gyvertwink::PreferencesV3, 3>(flashV3, gyvertwink::migrateV3)) {
        if (gyvertwink::valid(config)) {
            markChanged(millis());
            return;
        }
        new (&config) Preferences;
    }
    if (migrateSettings<gyvertwink::Preferences052, 2>(flash052, gyvertwink::migrate052)) {
        if (gyvertwink::valid(config)) {
            markChanged(millis());
            return;
        }
        new (&config) Preferences;
    }
    if (!migrateSettings(flash044, gyvertwink::migrate044) &&
        !migrateSettings(legacyFlash, gyvertwink::migrate)) return;
    if (!gyvertwink::valid(config)) new (&config) Preferences;
    else markChanged(millis());
}
}  // namespace

void setup() {
#if defined(GT_SETUP_TRACE) || defined(GT_FPS_BENCHMARK) || defined(GT_SNOW_LANDING_TRACE)
    Serial.begin(115200);
#ifdef GT_SNOW_LANDING_TRACE
    const auto trace = +[](const gt_three::SnowLandingEvent& e) {
        static const char* const results[] = {"placed","saturated","outside","clearing","no_accumulation"};
        Serial.printf("snow,%lu,%lu,%u,%u,%u,%u,%d,%s\n",
                      static_cast<unsigned long>(e.id), static_cast<unsigned long>(e.timeMs),
                      e.lane, e.x, e.y, e.z, e.led, results[uint8_t(e.result)]);
    };
    normalRenderer.traceSnowLandings(trace);
    previewRenderer.traceSnowLandings(trace);
#endif
#endif
    WiFi.persistent(false);
    WiFi.mode(WIFI_OFF);
    loadAccessTokens();

    restoreSettings();
    if (!mapJournal.load(geometry) || !geometry.valid()) geometry = Geometry{};
    const bool haveWifi = loadWifiCredentials(credentials);
    playback.reset(config, millis());
    FastLED.addLeds<GT_LED_TYPE, GT_LED_PIN, GT_LED_ORDER>(pixels, GT_LED_COUNT);
    FastLED.setDither(0);
    render(millis());
#ifdef GT_BUTTON_PIN
    pinMode(GT_BUTTON_PIN, INPUT_PULLUP);
    button.begin(buttonPressed(), millis());
#endif
    deviceId = "esp8266-" + String(ESP.getChipId(), HEX);
    const bool savedWifi = config.wifiSsid[0];
    if (savedWifi || haveWifi) {
        WiFi.mode(WIFI_STA);
        WiFi.hostname(GT_HOSTNAME);
        WiFi.setAutoReconnect(true);
        WiFi.begin(savedWifi ? config.wifiSsid : credentials.ssid,
                   savedWifi ? config.wifiPassword : credentials.password);
    }
    portal.begin(journal.writable(), millis(), !savedWifi && !haveWifi);
    configureClock();
    registerApi();
    server.begin();
}

#ifdef GT_FPS_BENCHMARK
void benchmarkTick(uint32_t now) {
    constexpr struct Trial { Effect effect; uint8_t intervalMs; } trials[] = {
#if F_CPU == 160000000L
        {Effect::Gradient, 1}, {Effect::Noise, 1}, {Effect::Noise, 20}, {Effect::Noise, 17},
#else
        {Effect::Solid, 1}, {Effect::Rainbow, 1}, {Effect::Gradient, 1},
        {Effect::Noise, 1}, {Effect::DepthWave, 1}, {Effect::Twinkle, 1},
        {Effect::Noise, 25}, {Effect::Noise, 20}, {Effect::Noise, 17},
        {Effect::Fire, 33}, {Effect::Fire, 25},
#endif
    };
    constexpr size_t count = sizeof(trials) / sizeof(trials[0]);
    constexpr uint32_t trialMs = 8500;
    static size_t index = 0;
    static uint32_t startedAt = 0;
    if (index == count || now < 8000 || (!startedAt && now < 14000 && WiFi.status() != WL_CONNECTED)) return;
    if (startedAt && now - startedAt < trialMs) return;
    if (startedAt) {
        Serial.printf("GT_BENCH_RESULT,%s,%u,%lu,%lu,%lu,%lu,%lu,%lu,%u\n",
            gyvertwink::effectId(trials[index].effect), trials[index].intervalMs,
            static_cast<unsigned long>(now - startedAt), static_cast<unsigned long>(measuredFrames),
            static_cast<unsigned long>(computeTotalUs), static_cast<unsigned long>(outputTotalUs),
            static_cast<unsigned long>(intervalsOver60FpsBudget),
            static_cast<unsigned long>(intervalsOver40FpsBudget), ESP.getCpuFreqMHz());
        if (++index == count) {
            playback.endPreview(now);
            frameIntervalMs = 33;
            render(now);
            Serial.println("GT_BENCH_DONE");
            return;
        }
    }
    const auto trial = trials[index];
    Serial.printf("GT_BENCH_START,%s,%u\n", gyvertwink::effectId(trial.effect), trial.intervalMs);
    frameIntervalMs = trial.intervalMs;
    previewSettings = {};
    previewSettings.speed = 50;
    previewSettings.scale = 100;
    if (trial.effect == Effect::Fire) {
        previewSettings.speed = 100;
        previewSettings.scale = gt_fire::maxSparks + 1;
        previewOptions.fire.height = previewOptions.fire.intensity = previewOptions.fire.flicker = 100;
    }
    playback.startPreview(trial.effect, now, trialMs + 1000);
    measuredFrames = previousFrameStart = computeTotalUs = outputTotalUs = 0;
    intervalsOver60FpsBudget = intervalsOver40FpsBudget = 0;
    startedAt = now;
}
#endif

void loop() {
    const bool connected=WiFi.status()==WL_CONNECTED;
    const uint32_t tick=millis();
    ota.poll(tick,connected);
    if (ota.rebootDue(tick)) {
        ESP.restart();
        return;
    }
    if (connected || portal.active()) server.handleClient();
    if (ota.active()) {
        yield();
        return;
    }
    const uint32_t now = millis();
#ifdef GT_FPS_BENCHMARK
    benchmarkTick(now);
#endif
    if (calibration.expired(now)) finishCalibration(now);
#ifdef GT_BUTTON_PIN
    buttonTick(now);
#endif
    const bool firstSetup = portal.firstSetup();
    if (portal.tick(config, credentials.ssid, credentials.password, now)) {
        markChanged(now);
        // Let Home Assistant pair right after the phone has set up a new garland.
        if (firstSetup) pairing.open(now, gyvertwink::pairingAfterSetupMs);
    }
    static uint32_t lastClockCheck = 0;
    if (config.schedule.enabled && now - lastClockCheck >= 1000) {
        lastClockCheck = now;
        const time_t timeNow = time(nullptr);
        tm local{};
        bool power;
        if (localtime_r(&timeNow, &local) && scheduleClock.poll(config.schedule, timeNow, local, power)) {
            const bool previewEnded = playback.endPreview(now);
            const bool powerChanged = state.on != power;
            if (powerChanged) {
                state.on = power;
                playback.restartInterval(now);
                markChanged(now);
            }
            if (powerChanged || previewEnded) render(now);
        }
    }
    if (!calibration.active() && (playback.tick(config, now, ESP.random()) ||
        ((state.on || playback.previewing()) &&
#ifndef GT_FPS_BENCHMARK
         (displayEffect() != Effect::Solid || transitionLength) &&
#endif
         now - lastFrame >= frameIntervalMs))) {
        render(now);
    }
    if (!ota.active() && savePending && static_cast<int32_t>(now - saveAt) >= 0) {
        savePending = !journal.save(config);
        saveAt = now + 10000;
    }
    yield();
}

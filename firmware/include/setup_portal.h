#pragma once

#include <algorithm>
#include <DNSServer.h>
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>

#include "playback.h"
#include "setup_page.h"

namespace gyvertwink {
class SetupPortal {
public:
    explicit SetupPortal(const char* password) : password_(password), ssid_{}, pass_{} {}

    // firstSetup: the controller has no Wi-Fi network yet. The access point
    // then opens after a few seconds and stays open until it is configured.
    void begin(bool storageAvailable, uint32_t now, bool firstSetup = false) {
        const auto length = password_ ? strlen(password_) : 0;
        enabled_ = storageAvailable && (!password_ || (length >= 8 && length <= 63));
        firstSetup_ = enabled_ && firstSetup;
        nextOpen_ = now + (firstSetup_ ? firstSetupDelayMs : openDelayMs);
#ifdef GT_SETUP_TRACE
        Serial.printf("setup enabled=%d storage=%d wifi=%d mode=%d\n",
                      enabled_, storageAvailable, WiFi.status(), WiFi.getMode());
#endif
    }

    bool enabled() const { return enabled_; }
    bool active() const { return active_; }
    bool firstSetup() const { return firstSetup_; }
    // A request from a phone joined to the setup access point.
    bool servesClient(ESP8266WebServer& server) const { return fromPortal(server); }
    bool nonceMatches(const String& value) const { return active_ && !nonce_.isEmpty() && value == nonce_; }

    bool redirectRequest(ESP8266WebServer& server) const {
        if (!fromPortal(server) || server.method() != HTTP_GET) return false;
        server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/setup");
        server.sendHeader("Cache-Control", "no-store");
        server.send(302, "text/plain", "");
#ifdef GT_SETUP_TRACE
        Serial.println("setup HTTP redirect");
#endif
        return true;
    }

    void registerRoutes(ESP8266WebServer& server) {
        server.on("/setup", HTTP_GET, [this, &server] {
            if (!fromPortal(server)) return server.send(404);
#ifdef GT_SETUP_TRACE
            Serial.println("setup HTTP form opened");
#endif
            String page = FPSTR(setupPageStart);
            page += nonce_;
            page += FPSTR(setupPageEnd);
            server.sendHeader("Cache-Control", "no-store");
            server.send(200, "text/html; charset=utf-8", page);
        });
        server.on("/setup/networks", HTTP_GET, [this, &server] {
            if (!fromPortal(server)) return server.send(404);
#ifdef GT_SETUP_TRACE
            Serial.printf("setup network list requested, scanning=%d\n", scanning_);
#endif
            server.sendHeader("Cache-Control", "no-store");
            server.send(200, "application/json", scanning_
                ? String(F("{\"scanning\":true,\"networks\":[]}")) : scanResults_);
        });
        server.on("/setup", HTTP_POST, [this, &server] {
            if (!fromPortal(server)) return server.send(404);
            if (phase_ != Phase::Idle || scanning_) return server.send(409);
            const String ssid = server.arg("ssid");
            const String password = server.arg("password");
            if (server.arg("nonce") != nonce_ || ssid.isEmpty() || ssid.length() > 32 ||
                password.length() < 8 || password.length() > 63) {
                return server.send(400, "text/plain", "Invalid setup request");
            }
            ssid.toCharArray(ssid_, sizeof(ssid_));
            password.toCharArray(pass_, sizeof(pass_));
            phase_ = Phase::Queued;
            changeAt_ = millis() + 700;
            server.send(202, "text/plain",
                        "Connecting. The setup network closes after a successful connection.");
        });
    }

    bool tick(Preferences& config, const char* fallbackSsid, const char* fallbackPassword,
              uint32_t now) {
        if (!enabled_) return false;
        if (active_ && dnsReady_ && WiFi.status() != WL_CONNECTED) dns_.processNextRequest();
        if (scanning_) {
            const int count = WiFi.scanComplete();
            if (count != WIFI_SCAN_RUNNING) finishScan(count);
        }
        if (phase_ == Phase::Queued && due(now, changeAt_)) {
            WiFi.disconnect();
            WiFi.begin(ssid_, pass_);
            WiFi.setAutoReconnect(true);
            phase_ = Phase::Testing;
            changeAt_ = now + 20000;
            return false;
        }
        if (phase_ == Phase::Testing) {
            if (WiFi.status() == WL_CONNECTED && WiFi.SSID() == ssid_) {
                strlcpy(config.wifiSsid, ssid_, sizeof(config.wifiSsid));
                strlcpy(config.wifiPassword, pass_, sizeof(config.wifiPassword));
                firstSetup_ = false;
                close(now);
                return true;
            }
            if (due(now, changeAt_)) {
                WiFi.disconnect();
                WiFi.begin(config.wifiSsid[0] ? config.wifiSsid : fallbackSsid,
                           config.wifiSsid[0] ? config.wifiPassword : fallbackPassword);
                phase_ = Phase::Idle;
                pass_[0] = '\0';
            }
            return false;
        }
        if (WiFi.status() == WL_CONNECTED && phase_ == Phase::Idle) {
            if (active_) close(now);
            nextOpen_ = now + openDelayMs;
        } else if (active_ && !firstSetup_ && due(now, closeAt_)) {
            close(now);
        } else if (!active_ && due(now, nextOpen_)) {
            active_ = WiFi.softAP("LumaFir Setup", password_, 1, 0, 2);
            if (active_) {
                dns_.setErrorReplyCode(DNSReplyCode::NoError);
                dnsReady_ = dns_.start(53, "*", WiFi.softAPIP());
                reconnectAfterScan_ = WiFi.getMode() & WIFI_STA;
                if (!reconnectAfterScan_) WiFi.disconnect();
                scanning_ = WiFi.scanNetworks(true) == WIFI_SCAN_RUNNING;
                if (!scanning_) finishScan(0);
            }
#ifdef GT_SETUP_TRACE
            Serial.printf("setup AP result=%d mode=%d dns=%d\n", active_, WiFi.getMode(), dnsReady_);
            Serial.println(WiFi.softAPIP());
#endif
            nonce_ = String(ESP.random(), HEX) + String(ESP.random(), HEX);
            closeAt_ = now + 300000;
            nextOpen_ = now + (firstSetup_ ? firstSetupDelayMs : 600000);
        }
        return false;
    }

private:
#ifdef GT_SETUP_TRACE
    static constexpr uint32_t openDelayMs = 5000;
#else
    static constexpr uint32_t openDelayMs = 60000;
#endif
    static constexpr uint32_t firstSetupDelayMs = 3000;
    enum class Phase { Idle, Queued, Testing };

    static bool due(uint32_t now, uint32_t at) {
        return static_cast<int32_t>(now - at) >= 0;
    }

    bool fromPortal(ESP8266WebServer& server) const {
        return active_ && server.client().localIP() == WiFi.softAPIP();
    }

    void finishScan(int count) {
        JsonDocument doc;
        doc["scanning"] = false;
        JsonArray networks = doc["networks"].to<JsonArray>();
        uint8_t order[127];
        for (int i = 0; i < count; ++i) order[i] = i;
        if (count > 0) {
            std::sort(order, order + count,
                      [](uint8_t a, uint8_t b) { return WiFi.RSSI(a) > WiFi.RSSI(b); });
        }
        for (int i = 0; i < count && networks.size() < 24; ++i) {
            const String name = WiFi.SSID(order[i]);
            if (name.isEmpty() || WiFi.encryptionType(order[i]) == ENC_TYPE_NONE) continue;
            bool duplicate = false;
            for (JsonVariantConst candidate : networks) {
                if (candidate == name) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate) networks.add(name);
        }
#ifdef GT_SETUP_TRACE
        Serial.printf("setup scan complete, listed=%u\n", static_cast<unsigned>(networks.size()));
#endif
        scanResults_ = "";
        serializeJson(doc, scanResults_);
        WiFi.scanDelete();
        scanning_ = false;
        if (!reconnectAfterScan_) WiFi.enableSTA(false);
        else if (WiFi.status() != WL_CONNECTED) WiFi.reconnect();
    }

    void close(uint32_t now) {
        if (dnsReady_) dns_.stop();
        dnsReady_ = false;
        if (!scanning_) scanResults_ = "";
        WiFi.softAPdisconnect(true);
        active_ = false;
        phase_ = Phase::Idle;
        pass_[0] = '\0';
        nextOpen_ = now + 600000;
    }

    const char* password_;
    bool enabled_ = false;
    bool firstSetup_ = false;
    bool active_ = false;
    bool dnsReady_ = false;
    bool scanning_ = false;
    bool reconnectAfterScan_ = false;
    DNSServer dns_;
    String scanResults_;
    Phase phase_ = Phase::Idle;
    uint32_t nextOpen_ = 0;
    uint32_t closeAt_ = 0;
    uint32_t changeAt_ = 0;
    String nonce_;
    char ssid_[33];
    char pass_[65];
};
}  // namespace gyvertwink

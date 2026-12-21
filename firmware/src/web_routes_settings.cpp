// Web-Server-Routen: Einstellungen lesen und speichern (WLAN, MQTT, API, Farben, Hardware, Werksreset).

#include "web_server_internal.h"

#include <ArduinoJson.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include "LittleFS.h"
#include <Preferences.h>

#include "led_controller.h"
#include "mqtt_handler.h"
#include "sensor_manager.h"
#include "wifi_manager.h"

extern Preferences preferences;

#include "debug.h"

void registerSettingsRoutes() {
    server.on("/api/settings/hardware", HTTP_GET, []() {
        JsonDocument doc;

        doc["ledPin"] = appState.ledPin;
        doc["dhtPin"] = appState.dhtPin;
        doc["numLeds"] = appState.numLeds;

        sendJson(doc);
    });


    server.on("/api/settings/api", HTTP_GET, []() {
        JsonDocument doc;

        doc["apiUrl"] = appState.apiUrl;
        doc["moodInterval"] = appState.moodUpdateInterval / 1000;
        doc["dhtInterval"] = appState.dhtUpdateInterval / 1000;
        doc["dhtEnabled"] = appState.dhtEnabled;

        sendJson(doc);
    });

    server.on("/api/settings/mqtt", HTTP_GET, []() {
        JsonDocument doc;

        doc["enabled"] = appState.mqttEnabled;
        doc["server"] = appState.mqttServer;
        doc["user"] = appState.mqttUser;
        doc["pass"] = "****";

        sendJson(doc);
    });

    server.on("/api/settings/colors", HTTP_GET, []() {
        JsonDocument doc;

        JsonArray colors = doc["colors"].to<JsonArray>();

        for (int i = 0; i < 5; i++) {
            uint32_t color = appState.customColors[i];
            char hexColor[8];
            snprintf(hexColor, sizeof(hexColor), "#%06X", color & 0xFFFFFF);
            colors.add(hexColor);
        }

        doc["colorNames"] = JsonArray();
        for (int i = 0; i < 5; i++) {
            if (i < 5 && colorNames[i]) {
                doc["colorNames"][i] = colorNames[i];
            }
        }

        sendJson(doc);
    });

    server.on("/wifiscan", HTTP_GET, []() {
        String jsonResult = scanWiFiNetworks();
        server.send(200, "application/json", jsonResult);
    });

    server.on("/savewifi", HTTP_POST, []() {
        if (rejectCrossSite()) return;
        JsonDocument doc;
        DeserializationError error = parseJsonBody(doc);

        if (error) {
            debug(String(F("JSON Parsing Fehler: ")) + error.c_str());
            server.send(400, "text/plain", "JSON Parsing Fehler");
            return;
        }

        String newSsid = doc["ssid"].as<String>();
        String newPass = doc["pass"].as<String>();

        if (newSsid.length() < 1 || newSsid.length() > 32) {
            debug(F("Ungueltige SSID-Laenge"));
            server.send(400, "text/plain", "SSID muss 1-32 Zeichen lang sein");
            return;
        }
        if (newPass.length() > 63) {
            debug(F("Ungueltige WiFi-Passwort-Laenge"));
            server.send(400, "text/plain", "Passwort darf maximal 63 Zeichen lang sein");
            return;
        }

        appState.wifiSSID = newSsid;
        appState.wifiPassword = newPass;
        appState.wifiConfigured = true;

        appState.settingsNeedSaving = true;
        appState.lastSettingsSaved = millis();

        appState.rebootNeeded = true;
        appState.rebootTime = millis() + REBOOT_DELAY;

        server.send(200, "text/plain", "OK");
        debug(F("Neue WiFi-Einstellungen gespeichert, Reboot geplant"));
    });

    server.on("/resetwifi", HTTP_POST, []() {
        if (rejectCrossSite()) return;
        appState.wifiSSID = "";
        appState.wifiPassword = "";
        appState.wifiConfigured = false;

        appState.settingsNeedSaving = true;
        appState.lastSettingsSaved = millis();

        appState.rebootNeeded = true;
        appState.rebootTime = millis() + REBOOT_DELAY;

        server.send(200, "text/plain", "OK");
        debug(F("WiFi-Einstellungen zurückgesetzt, Reboot geplant"));
    });

    server.on("/savemqtt", HTTP_POST, []() {
        if (rejectCrossSite()) return;
        JsonDocument doc;
        DeserializationError error = parseJsonBody(doc);

        if (error) {
            debug(String(F("JSON Parsing Fehler: ")) + error.c_str());
            server.send(400, "text/plain", "JSON Parsing Fehler");
            return;
        }

        bool changed = false;

        // Werte aus JSON extrahieren — nur vorhandene Keys uebernehmen
        if (doc["enabled"].is<bool>()) {
            bool newEnabled = doc["enabled"].as<bool>();
            if (newEnabled != appState.mqttEnabled) {
                appState.mqttEnabled = newEnabled;
                changed = true;
            }
        }
        if (doc["server"].is<const char*>()) {
            String newServer = doc["server"].as<String>();
            if (newServer != appState.mqttServer) {
                appState.mqttServer = newServer;
                changed = true;
            }
        }
        if (doc["user"].is<const char*>()) {
            String newUser = doc["user"].as<String>();
            if (newUser != appState.mqttUser) {
                appState.mqttUser = newUser;
                changed = true;
            }
        }
        // Leeres oder maskiertes Passwort nicht übernehmen, sonst überschriebe "****" das echte.
        if (doc["pass"].is<const char*>()) {
            String newPass = doc["pass"].as<String>();
            if (newPass != "****" && newPass.length() > 0 && newPass != appState.mqttPassword) {
                appState.mqttPassword = newPass;
                changed = true;
            }
        }

        if (changed) {
            // Einstellungen speichern
            appState.settingsNeedSaving = true;
            appState.lastSettingsSaved = millis();

            // Reboot planen — nur bei echter Aenderung
            appState.rebootNeeded = true;
            appState.rebootTime = millis() + REBOOT_DELAY;

            server.send(200, "text/plain", "OK");
            debug(F("MQTT-Einstellungen gespeichert, Reboot geplant"));
        } else {
            debug(F("MQTT-Einstellungen: Keine Aenderungen erkannt."));
            server.send(200, "text/plain; charset=utf-8", "Keine Änderungen");
        }
    });

    // API und Intervall Einstellungen speichern (ohne Neustart)
    server.on("/saveapi", HTTP_POST, []() {
        if (rejectCrossSite()) return;
        JsonDocument doc;
        DeserializationError error = parseJsonBody(doc);

        if (error) {
            debug(String(F("JSON Parsing Fehler: ")) + error.c_str());
            server.send(400, "text/plain", "JSON Parsing Fehler");
            return;
        }

        bool changed = false;

        if (doc["apiUrl"].is<const char*>()) {
            String newApiUrl = doc["apiUrl"].as<String>();
            if (newApiUrl.length() == 0 || !newApiUrl.startsWith("http")) {
                debug(F("Ungueltige API-URL abgelehnt"));
                server.send(400, "text/plain", "API-URL muss mit http/https beginnen");
                return;
            }
            if (newApiUrl != appState.apiUrl) {
                appState.apiUrl = newApiUrl;
                appState.lastMoodUpdate = 0;  // Erzwinge Sentiment-Update bei nächster Gelegenheit
                changed = true;
                debug(String(F("API URL geändert zu: ")) + appState.apiUrl);
            }
        }
        if (doc["moodInterval"].is<float>()) {
            unsigned long moodSeconds = constrain(doc["moodInterval"].as<unsigned long>(), 10UL, 7200UL);  // Mind. 10s, Max 2h — vor der Multiplikation clampen (32-Bit-Overflow-Schutz)
            unsigned long newMoodInterval = 1000UL * moodSeconds;
            if (newMoodInterval != appState.moodUpdateInterval) {
                appState.moodUpdateInterval = newMoodInterval;
                changed = true;
                debug(String(F("Mood Interval geändert zu: ")) + String(appState.moodUpdateInterval / 1000) + F("s"));
            }
        }
        if (doc["dhtEnabled"].is<bool>() || doc["dhtEnabled"].is<int>() || doc["dhtEnabled"].is<float>()) {
            bool newDhtEnabled = doc["dhtEnabled"].is<bool>()
                ? doc["dhtEnabled"].as<bool>()
                : (doc["dhtEnabled"].as<float>() != 0);
            if (newDhtEnabled != appState.dhtEnabled) {
                appState.dhtEnabled = newDhtEnabled;
                changed = true;
                debug(String(F("DHT Enabled geändert zu: ")) + (appState.dhtEnabled ? "ja" : "nein"));
            }
        }

        // DHT-Intervall
        if (doc["dhtInterval"].is<float>()) {
            unsigned long dhtSeconds = constrain(doc["dhtInterval"].as<unsigned long>(), 10UL, 3600UL);  // Mind. 10s, Max 1h — vor der Multiplikation clampen (32-Bit-Overflow-Schutz)
            unsigned long newDhtInterval = 1000UL * dhtSeconds;
            if (newDhtInterval != appState.dhtUpdateInterval) {
                appState.dhtUpdateInterval = newDhtInterval;
                changed = true;
                debug(String(F("DHT Interval geändert zu: ")) + String(appState.dhtUpdateInterval / 1000) + F("s"));
            }
        }

        if (changed) {
            debug(F("API/Intervall-Einstellungen geändert. Speichere und aktualisiere HA..."));
            appState.settingsNeedSaving = true;
            appState.lastSettingsSaved = millis();

            if (appState.mqttEnabled && mqtt.isConnected()) {
                haUpdateInterval.setState(float(appState.moodUpdateInterval / 1000.0));
                debug(String(F("  HA: haUpdateInterval auf ")) + String(appState.moodUpdateInterval / 1000.0) + F("s gesetzt."));


                haDhtInterval.setState(float(appState.dhtUpdateInterval / 1000.0));
                debug(String(F("  HA: haDhtInterval auf ")) + String(appState.dhtUpdateInterval / 1000.0) + F("s gesetzt."));
            } else {
                debug(F("  HA: MQTT nicht verbunden, Zustände nicht gesendet."));
            }
            server.send(200, "text/plain", "OK");
            debug(F("API/Intervall-Einstellungen erfolgreich gespeichert und HA aktualisiert (falls verbunden)."));
        } else {
            debug(F("API/Intervall-Einstellungen: Keine Änderungen erkannt."));
            server.send(200, "text/plain; charset=utf-8", "Keine Änderungen");
        }
    });

    server.on("/savecolors", HTTP_POST, []() {
        if (rejectCrossSite()) return;
        JsonDocument doc;
        DeserializationError error = parseJsonBody(doc);

        if (error) {
            debug(String(F("JSON Parsing Fehler: ")) + error.c_str());
            server.send(400, "text/plain", "JSON Parsing Fehler");
            return;
        }

        // Erst vollständig parsen, dann übernehmen, damit kein Teilzustand entsteht.
        if (doc["colors"].is<JsonArray>()) {
            JsonArray colorArray = doc["colors"].as<JsonArray>();
            uint32_t tempColors[5];
            int index = 0;

            bool parseError = false;
            for (JsonVariant colorValue : colorArray) {
                if (index < 5 && colorValue.is<String>()) {
                    String hexColor = colorValue.as<String>();
                    const char* hexStr = hexColor.c_str();
                    if (hexStr[0] == '#') hexStr++; // führendes '#' überspringen
                    uint32_t rgb = 0;
                    if (sscanf(hexStr, "%x", &rgb) != 1) {
                        debug(String(F("Ungültiger Farbwert ignoriert: ")) + hexColor);
                        parseError = true;
                        index++;
                        continue;
                    }
                    tempColors[index] = rgb & 0xFFFFFF;
                    index++;
                }
            }

            if (parseError || index != 5) {
                server.send(400, "text/plain; charset=utf-8", "Ungültiger Farbwert");
                return;
            }

            for (int i = 0; i < 5; i++) {
                appState.customColors[i] = tempColors[i];
            }

            // Neue Farben sofort zeigen; updateLEDs() meldet sie über loop() an HA.
            if (appState.lightOn) {
                updateLEDs();
            }

            appState.settingsNeedSaving = true;
            appState.lastSettingsSaved = millis();

            server.send(200, "text/plain", "OK");
            debug(F("Farbeinstellungen gespeichert."));
        } else {
            server.send(400, "text/plain; charset=utf-8", "Ungültiges Farbformat");
        }
    });

    server.on("/testapi", HTTP_POST, []() {
        if (rejectCrossSite()) return;
        JsonDocument doc;
        DeserializationError error = parseJsonBody(doc);

        if (error) {
            debug(String(F("JSON Parsing Fehler: ")) + error.c_str());
            server.send(400, "application/json", "{\"success\":false,\"message\":\"JSON Parsing Fehler\"}");
            return;
        }

        String testApiUrl = doc["apiUrl"].as<String>();

        HTTPClient http;
        http.setReuse(false);
        http.setUserAgent("MoodlightClient/1.0");

        debug(String(F("Teste API URL: ")) + testApiUrl);

        if (http.begin(wifiClientHTTP, testApiUrl)) {
            http.setTimeout(10000);
            int httpCode = http.GET();

            if (httpCode == HTTP_CODE_OK) {
                WiFiClient* stream = http.getStreamPtr();
                JsonDocument testDoc;
                DeserializationError testError = deserializeJson(testDoc, *stream);

                if (!testError) {
                    if (testDoc["sentiment"].is<float>()) {
                        float sentimentValue = testDoc["sentiment"].as<float>();
                        debug(String(F("API Test erfolgreich! Sentiment: ")) + String(sentimentValue, 2));

                        JsonDocument resultDoc;
                        resultDoc["success"] = true;
                        resultDoc["sentiment"] = sentimentValue;

                        String resultJson;
                        serializeJson(resultDoc, resultJson);
                        http.end();
                        server.send(200, "application/json", resultJson);
                        return;
                    } else {
                        debug(F("API Test: JSON enthält keinen gültigen 'sentiment' Wert"));
                        http.end();
                        server.send(200, "application/json", "{\"success\":false,\"message\":\"JSON enthält keinen gültigen 'sentiment' Wert\"}");
                        return;
                    }
                } else {
                    debug(String(F("API Test: JSON Parsing Fehler: ")) + testError.c_str());
                    http.end();
                    server.send(200, "application/json", "{\"success\":false,\"message\":\"JSON Parsing Fehler: " + String(testError.c_str()) + "\"}");
                    return;
                }
            } else {
                debug(String(F("API Test: HTTP Fehler: ")) + String(httpCode));
                http.end();
                server.send(200, "application/json", "{\"success\":false,\"message\":\"HTTP Fehler: " + String(httpCode) + "\"}");
                return;
            }
            http.end();
        } else {
            debug(String(F("API Test: Verbindungsfehler zu: ")) + testApiUrl);
            server.send(200, "application/json", "{\"success\":false,\"message\":\"Verbindungsfehler zur API\"}");
            return;
        }
    });

    // Hardware Einstellungen speichern (nur Pin/LEDs, erfordert Neustart)
    server.on("/savehardware", HTTP_POST, []() {
        if (rejectCrossSite()) return;
        JsonDocument doc;
        DeserializationError error = parseJsonBody(doc);

        if (error) {
            debug(String(F("JSON Parsing Fehler: ")) + error.c_str());
            server.send(400, "text/plain", "JSON Parsing Fehler");
            return;
        }

        bool needsReboot = false;
        String rejectedPins = "";

        // Pins 6-11 hängen am Flash, ihre Nutzung würde das Gerät bricken.
        if (doc["ledPin"].is<int>()) {
            int newLedPin = doc["ledPin"].as<int>();
            if (newLedPin >= 0 && newLedPin <= 39 && !(newLedPin >= 6 && newLedPin <= 11)) {
                if (newLedPin != appState.ledPin) {
                    appState.ledPin = newLedPin;
                    needsReboot = true;  // Pin-Änderung erfordert Neustart
                }
            } else {
                debug(String(F("Ungültiger LED-Pin ignoriert: ")) + newLedPin);
                rejectedPins += "ledPin=" + String(newLedPin) + " ";
            }
        }
        if (doc["dhtPin"].is<int>()) {
            int newDhtPin = doc["dhtPin"].as<int>();
            if (newDhtPin >= 0 && newDhtPin <= 39 && !(newDhtPin >= 6 && newDhtPin <= 11)) {
                if (newDhtPin != appState.dhtPin) {
                    appState.dhtPin = newDhtPin;
                    needsReboot = true;  // Pin-Änderung erfordert Neustart
                }
            } else {
                debug(String(F("Ungültiger DHT-Pin ignoriert: ")) + newDhtPin);
                rejectedPins += "dhtPin=" + String(newDhtPin) + " ";
            }
        }

        if (doc["numLeds"].is<int>()) {
            int newNumLeds = constrain(doc["numLeds"].as<int>(), 1, MAX_LEDS);
            if (newNumLeds != appState.numLeds) {
                appState.numLeds = newNumLeds;
                appState.statusLedIndex = appState.numLeds - 1;
                needsReboot = true;  // LED-Anzahl-Änderung erfordert Neustart
            }
        }


        if (rejectedPins.length() > 0 && !needsReboot) {
            // Nur abgelehnte Pins, keine sonstige Aenderung — Fehler statt stillem Ignorieren melden
            server.send(400, "text/plain; charset=utf-8", "Ungueltige Pin-Werte abgelehnt: " + rejectedPins);
            return;
        }

        if (needsReboot) {
            appState.settingsNeedSaving = true;
            appState.lastSettingsSaved = millis();  // Speichert die geänderten Pins/LEDs

            appState.rebootNeeded = true;
            appState.rebootTime = millis() + REBOOT_DELAY;

            String response = "OK";
            if (rejectedPins.length() > 0) {
                response += " (Ungueltige Pins ignoriert: " + rejectedPins + ")";
            }
            server.send(200, "text/plain; charset=utf-8", response);
            debug(F("Hardware Pin/LED-Einstellungen gespeichert, Reboot geplant"));
        } else {
            debug(F("Hardware Pin/LED-Einstellungen: Keine Änderungen erkannt."));
            server.send(200, "text/plain; charset=utf-8", "Keine Änderungen");
        }
    });

    // Factory Reset - Alle Einstellungen zurücksetzen
    server.on("/factoryreset", HTTP_POST, []() {
        if (rejectCrossSite()) return;
        debug(F("Factory Reset angefordert"));

        preferences.begin("moodlight", false);
        preferences.clear();
        preferences.end();

        // Sonst lädt loadSettings() beim nächsten Boot die alte Datei und der Reset greift nicht.
        if (LittleFS.exists("/data/settings.json")) {
            LittleFS.remove("/data/settings.json");
        }
        if (LittleFS.exists("/data/settings.json.bak")) {
            LittleFS.remove("/data/settings.json.bak");
        }

        appState.wifiSSID = "";
        appState.wifiPassword = "";
        appState.wifiConfigured = false;
        appState.mqttEnabled = false;
        appState.mqttServer = "";
        appState.mqttUser = "";
        appState.mqttPassword = "";
        appState.apiUrl = DEFAULT_NEWS_API_URL;
        appState.moodUpdateInterval = DEFAULT_MOOD_UPDATE_INTERVAL;
        appState.dhtUpdateInterval = DEFAULT_DHT_READ_INTERVAL;
        appState.ledPin = DEFAULT_LED_PIN;
        appState.dhtPin = DEFAULT_DHT_PIN;
        appState.numLeds = DEFAULT_NUM_LEDS;

        appState.rebootNeeded = true;
        appState.rebootTime = millis() + REBOOT_DELAY;

        server.send(200, "text/plain", "OK");
        debug(F("Factory Reset durchgeführt, Reboot geplant"));
    });

    server.on("/api/settings/all", HTTP_GET, []() {
        JsonDocument doc;

        doc["moodInterval"] = appState.moodUpdateInterval / 1000;
        doc["dhtInterval"] = appState.dhtUpdateInterval / 1000;
        doc["autoMode"] = appState.autoMode;
        doc["lightOn"] = appState.lightOn;
        doc["manBright"] = appState.manualBrightness;

        char hexColor[10];
        snprintf(hexColor, sizeof(hexColor), "#%06X", appState.manualColor & 0xFFFFFF);
        doc["manColor"] = hexColor;


        // WiFi-Einstellungen (Passwort maskiert)
        doc["wifiSSID"] = appState.wifiSSID;
        doc["wifiConfigured"] = appState.wifiConfigured;

        // Erweiterte Einstellungen (Passwort maskiert)
        doc["apiUrl"] = appState.apiUrl;
        doc["mqttServer"] = appState.mqttServer;
        doc["mqttUser"] = appState.mqttUser;
        doc["dhtPin"] = appState.dhtPin;
        doc["dhtEnabled"] = appState.dhtEnabled;
        doc["ledPin"] = appState.ledPin;
        doc["numLeds"] = appState.numLeds;
        doc["mqttEnabled"] = appState.mqttEnabled;

        JsonArray colors = doc["colors"].to<JsonArray>();
        for (int i = 0; i < 5; i++) {
            char hexColorArr[10];
            snprintf(hexColorArr, sizeof(hexColorArr), "#%06X", appState.customColors[i] & 0xFFFFFF);
            colors.add(hexColorArr);
        }

        // Das Dateisystem ist bereits gemountet.
        {
            size_t totalBytes = LittleFS.totalBytes();
            size_t usedBytes = LittleFS.usedBytes();
            doc["fsTotal"] = totalBytes;
            doc["fsUsed"] = usedBytes;
            doc["hasSettings"] = LittleFS.exists("/data/settings.json");
            doc["hasStats"] = false; // stats managed in backend
            doc["hasFeeds"] = false; // feeds managed in backend
        }

        sendJson(doc);
    });
}

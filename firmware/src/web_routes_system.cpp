// Web-Server-Routen: Status, Metriken, Diagnose, Logs, Speicher und Neustart.

#include "web_server_internal.h"

#include <ArduinoJson.h>
#include <WiFi.h>
#include "LittleFS.h"
#include <Adafruit_NeoPixel.h>
#include "MoodlightUtils.h"
#include <Preferences.h>

#include "led_controller.h"
#include "mqtt_handler.h"
#include "sensor_manager.h"

extern Adafruit_NeoPixel pixels;
extern const String SOFTWARE_VERSION;

#include "debug.h"

extern MemoryMonitor memMonitor;
extern NetworkDiagnostics netDiag;
extern SystemHealthCheck sysHealth;
extern SafeFileOps fileOps;

// ===== API-Handler =====

void handleApiStatus() {
    JsonDocument doc;

    doc["wifi"] = WiFi.status() == WL_CONNECTED ? "Connected" : "Disconnected";
    doc["mqtt"] = appState.mqttEnabled && mqtt.isConnected() ? "Connected" : (appState.mqttEnabled ? "Disconnected" : "Disabled");

    unsigned long uptime = millis() / 1000;
    int days = uptime / 86400;
    int hours = (uptime % 86400) / 3600;
    int minutes = (uptime % 3600) / 60;
    int seconds = uptime % 60;
    char uptimeStr[50];
    snprintf(uptimeStr, sizeof(uptimeStr), "%dd %dh %dm %ds", days, hours, minutes, seconds);
    doc["uptime"] = uptimeStr;

    doc["rssi"] = WiFi.status() == WL_CONNECTED ? String(WiFi.RSSI()) + " dBm" : "N/A";
    doc["heap"] = String(ESP.getFreeHeap() / 1024) + " KB";
    doc["sentiment"] = String(appState.sentimentScore, 2) + " (" + appState.sentimentCategory + ")";
    doc["dhtEnabled"] = appState.dhtEnabled;
    doc["dht"] = isnan(appState.currentTemp) ? "N/A" : String(appState.currentTemp, 1) + "°C / " + String(appState.currentHum, 1) + "%";
    doc["mode"] = appState.autoMode ? "Auto" : "Manual";
    doc["lightOn"] = appState.lightOn;
    doc["brightness"] = appState.manualBrightness;
    doc["version"] = SOFTWARE_VERSION;

    uint32_t currentColor;
    if (appState.autoMode) {
        appState.currentLedIndex = constrain(appState.currentLedIndex, 0, 4);
        ColorDefinition color = getColorDefinition(appState.currentLedIndex);
        currentColor = pixels.Color(color.r, color.g, color.b);
    } else {
        currentColor = appState.manualColor;
    }

    uint8_t r = (currentColor >> 16) & 0xFF;
    uint8_t g = (currentColor >> 8) & 0xFF;
    uint8_t b = currentColor & 0xFF;
    char hexColor[8];
    snprintf(hexColor, sizeof(hexColor), "#%02X%02X%02X", r, g, b);
    doc["ledColor"] = hexColor;

    if (appState.initialAnalysisDone) {
        doc["percentile"] = appState.percentile;
        doc["ledIndex"] = appState.currentLedIndex;
        doc["headlinesAnalyzed"] = appState.headlinesAnalyzed;
        JsonObject thresholds = doc["thresholds"].to<JsonObject>();
        thresholds["p20"] = appState.thresholdP20;
        thresholds["p40"] = appState.thresholdP40;
        thresholds["p60"] = appState.thresholdP60;
        thresholds["p80"] = appState.thresholdP80;
        thresholds["fallback"] = appState.thresholdFallback;
        // LED-Farben für dynamische Perzentil-Grafik
        JsonArray colors = doc["ledColors"].to<JsonArray>();
        for (int i = 0; i < 5; i++) {
            char hex[8];
            snprintf(hex, sizeof(hex), "#%06X", appState.customColors[i] & 0xFFFFFF);
            colors.add(hex);
        }
        JsonObject historical = doc["historical"].to<JsonObject>();
        historical["min"] = appState.histMin;
        historical["max"] = appState.histMax;
        historical["median"] = appState.histMedian;
        historical["count"] = appState.histCount;
    }

    if (appState.statusLedMode != 0) {
        char statusLedColor[8] = "#000000";
        switch (appState.statusLedMode) {
        case 1:
            strcpy(statusLedColor, "#0000FF");
            break; // WiFi - Blau
        case 2:
            strcpy(statusLedColor, "#FF0000");
            break; // API - Rot
        case 3:
            strcpy(statusLedColor, "#00FF00");
            break; // Update - Grün
        case 4:
            strcpy(statusLedColor, "#00FFFF");
            break; // MQTT - Cyan
        case 5:
            strcpy(statusLedColor, "#FFFF00");
            break; // AP - Gelb
        }
        doc["statusLedMode"] = appState.statusLedMode;
        doc["statusLedColor"] = statusLedColor;
    } else {
        doc["statusLedMode"] = 0;
    }

    sendJson(doc);
}

// API-Endpunkt für Speicherinformationen
void handleApiStorageInfo() {
    uint64_t totalBytes, usedBytes, freeBytes;
    getStorageInfo(totalBytes, usedBytes, freeBytes);

    JsonDocument doc;
    doc["total"] = totalBytes;
    doc["used"] = usedBytes;
    doc["free"] = freeBytes;
    doc["percentUsed"] = (totalBytes > 0) ? ((float)usedBytes / totalBytes * 100) : 0;

    doc["recordCount"] = 0;

    sendJson(doc);
}

// ===== Statistik vom Backend =====
void handleApiStats() {
    int hours = 168;
    if (server.hasArg("hours")) {
        hours = server.arg("hours").toInt();
    }
    hours = constrain(hours, 1, 720);  // gegen OOM bei großen Backend-Antworten

    JsonDocument doc;
    if (fetchBackendStatistics(doc, hours)) {
        // String statt Pool-Buffer — History-Daten koennen >16KB sein
        String response;
        serializeJson(doc, response);
        server.send(200, "application/json", response);
        debug(String(F("Stats from backend sent: ")) + response.length() + F(" bytes"));
    } else {
        debug(F("Backend statistics fetch failed, sending 503"));
        server.send(503, "application/json", "{\"error\":\"Backend statistics unavailable\"}");
    }
}

void registerSystemRoutes() {
    server.on("/api/restart-counter", HTTP_GET, []() {
        Preferences prefs;
        prefs.begin("syshealth", true);
        unsigned long restarts = prefs.getULong("restarts", 0);
        prefs.end();
        server.send(200, "application/json", "{\"restarts\":" + String(restarts) + "}");
    });

    server.on("/api/reset-restart-counter", HTTP_GET, []() {
        if (rejectCrossSite()) return;
        Preferences prefs;
        prefs.begin("syshealth", false);
        prefs.putULong("restarts", 0);
        prefs.end();
        server.send(200, "application/json", "{\"status\":\"ok\",\"restarts\":0}");
        debug(F("Reboot-Counter zurückgesetzt"));
    });

    // Diagnose-APIs für das Debugging
    server.on("/api/system/metrics", HTTP_GET, []() {
        JsonDocument doc;

        doc["heap"] = ESP.getFreeHeap();
        doc["maxBlock"] = ESP.getMaxAllocHeap();
        doc["minHeap"] = memMonitor.getLowestHeap();

        uint64_t total, used, free;
        getStorageInfo(total, used, free);
        doc["fsTotal"] = (unsigned long)total;
        doc["fsUsed"] = (unsigned long)used;
        doc["fsFree"] = (unsigned long)(total - used);
        doc["fsPercent"] = (total > 0) ? ((float)used * 100.0 / total) : 0;

        doc["uptime"] = millis() / 1000;

        doc["wifiConnected"] = WiFi.status() == WL_CONNECTED;
        if (WiFi.status() == WL_CONNECTED) {
            doc["rssi"] = WiFi.RSSI();
            doc["ssid"] = WiFi.SSID();
            doc["channel"] = WiFi.channel();
            doc["ip"] = WiFi.localIP().toString();
        }

        doc["mqttEnabled"] = appState.mqttEnabled;
        doc["mqttConnected"] = appState.mqttEnabled && mqtt.isConnected();
        doc["temperature"] = temperatureRead();
        doc["sentiment"] = appState.sentimentScore;
        doc["sentimentCategory"] = appState.sentimentCategory;

        bool memoryOk = ESP.getFreeHeap() > 30000;
        bool fragmentationOk = (float)ESP.getMaxAllocHeap() / ESP.getFreeHeap() > 0.7;
        bool filesystemOk = (total == 0) || (((float)used * 100.0 / total) < 80.0);
        bool wifiOk = WiFi.status() == WL_CONNECTED && WiFi.RSSI() > -80;
        bool mqttOk = !appState.mqttEnabled || (appState.mqttEnabled && mqtt.isConnected());

        doc["status"]["memory"] = memoryOk ? "ok" : "warning";
        doc["status"]["fragmentation"] = fragmentationOk ? "ok" : "warning";
        doc["status"]["filesystem"] = filesystemOk ? "ok" : "warning";
        doc["status"]["wifi"] = wifiOk ? "ok" : "warning";
        doc["status"]["mqtt"] = mqttOk ? "ok" : "warning";
        doc["status"]["overall"] = (memoryOk && fragmentationOk && filesystemOk && wifiOk && mqttOk) ? "ok" : "warning";

        sendJson(doc);
    });

    server.on("/api/system/diagnose", HTTP_GET, []() {
        debug(F("Vollständige Systemdiagnose angefordert"));
        memMonitor.diagnose();
        netDiag.fullAnalysis();
        sysHealth.performFullCheck();
        fileOps.listDir("/", 1);

        JsonDocument doc;
        doc["success"] = true;
        doc["message"] = F("Diagnose abgeschlossen");

        sendJson(doc);
    });

    server.on("/api/system/cleanup", HTTP_GET, []() {
        if (rejectCrossSite()) return;
        debug(F("Dateisystem-Bereinigung angefordert"));
        int cleanedFiles = 0;

        // openNextFile() vor dem Löschen, sonst läuft der Iterator auf einem geschlossenen Handle weiter.
        if (LittleFS.exists("/temp")) {
            File root = LittleFS.open("/temp");
            if (root && root.isDirectory()) {
                File file = root.openNextFile();
                while (file) {
                    String filePath = String(file.path());
                    file = root.openNextFile(); // Naechste Datei VOR dem Loeschen holen
                    if (LittleFS.remove(filePath)) {
                        cleanedFiles++;
                        debug(String(F("Gelöscht: ")) + filePath);
                    }
                }
            }
        }

        if (LittleFS.exists("/data")) {
            File dataDir = LittleFS.open("/data");
            if (dataDir && dataDir.isDirectory()) {
                File file = dataDir.openNextFile();
                while (file) {
                    String filePath = String(file.path());
                    file = dataDir.openNextFile(); // Naechste Datei VOR dem Loeschen holen
                    // /data/settings.json.bak NICHT loeschen — Recovery-Backup
                    if (filePath.endsWith(".bak")) {
                        continue;
                    }
                    if (filePath.endsWith(".tmp")) {
                        if (LittleFS.remove(filePath)) {
                            cleanedFiles++;
                            debug(String(F("Gelöscht: ")) + filePath);
                        }
                    }
                }
            }
        }

        JsonDocument doc;
        doc["success"] = true;
        doc["filesRemoved"] = cleanedFiles;
        doc["message"] = String(cleanedFiles) + F(" Dateien bereinigt");

        uint64_t total, used, free;
        getStorageInfo(total, used, free);
        doc["freeSpace"] = (unsigned long)free;
        doc["freeSpacePercent"] = (total > 0) ? ((float)free * 100.0 / total) : 0;

        sendJson(doc);
    });

    server.on("/api/status", HTTP_GET, handleApiStatus);
    server.on("/api/stats", HTTP_GET, handleApiStats);

    server.on("/api/storage", HTTP_GET, handleApiStorageInfo);

    server.on("/api/system/info", HTTP_GET, []() {
        JsonDocument doc;

        doc["version"] = getCurrentUiVersion();
        doc["firmwareVersion"] = getCurrentFirmwareVersion();
        doc["chip"] = ESP.getChipModel();

        uint8_t mac[6];
        WiFi.macAddress(mac);
        char macStr[18];
        snprintf(macStr, sizeof(macStr), "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
        doc["mac"] = macStr;

        sendJson(doc);
    });

    server.on("/logs", HTTP_GET, []() {
        String logs = "";
        logs.reserve(LOG_BUFFER_SIZE * 200); // Pre-allokieren um Fragmentierung zu vermeiden
        for (int i = 0; i < LOG_BUFFER_SIZE; i++) {
            int idx = (appState.logIndex + i) % LOG_BUFFER_SIZE;
            if (appState.logBuffer[idx][0] != '\0') {
                logs += appState.logBuffer[idx];
                logs += "\n";
            }
        }
        server.send(200, "text/plain; charset=utf-8", logs);
    });

    server.on("/restart", HTTP_GET, []() {
        if (rejectCrossSite()) return;
        server.send(200, "text/html", "<html><body><h1>Restarting...</h1><p>Device will restart in a few seconds.</p><script>setTimeout(function(){window.location.href='/';}, 10000);</script></body></html>");
        delay(1000);
        ESP.restart();
    });
}

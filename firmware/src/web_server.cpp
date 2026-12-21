// Web-Server: Instanz, JSON-Puffer-Pool, statische Dateien und Routen-Registrierung.

#include "web_server.h"
#include "web_server_internal.h"

#include <WiFi.h>
#include "LittleFS.h"
#include "MoodlightUtils.h"
#include <Preferences.h>
#include <time.h>

#include "mqtt_handler.h"
#include "request_origin_logic.h"

// === Externe Globals aus moodlight.cpp ===
extern const String SOFTWARE_VERSION;

#include "debug.h"

// Hardware-Instanz — definiert in diesem Modul
WebServer server(80);

bool isCrossSite() {
    return isCrossSiteRequest(server.header("Sec-Fetch-Site").c_str(),
                              server.header("Origin").c_str(),
                              server.hostHeader().c_str());
}

// Die Lampe hat keine Anmeldung: sonst könnte jede Webseite im Browser eines LAN-Geräts sie steuern.
bool rejectCrossSite() {
    if (!isCrossSite()) return false;
    debug(String(F("Anfrage einer fremden Webseite abgewiesen: ")) + server.uri());
    server.send(403, "text/plain; charset=utf-8", "Anfrage einer fremden Webseite abgewiesen");
    return true;
}

// === Externe Utility-Instanzen aus moodlight.cpp ===
extern MemoryMonitor memMonitor;
extern SystemHealthCheck sysHealth;

// JSON-Puffer-Pool: 4096 reicht, serializeJson wird gegen das Limit geprüft.
#define JSON_BUFFER_SIZE 4096
#define JSON_BUFFER_COUNT 2

struct JsonBufferPool {
    char buffers[JSON_BUFFER_COUNT][JSON_BUFFER_SIZE];
    bool inUse[JSON_BUFFER_COUNT];
    SemaphoreHandle_t mutex;

    void init() {
        mutex = xSemaphoreCreateMutex();
        for (int i = 0; i < JSON_BUFFER_COUNT; i++) {
            inUse[i] = false;
        }
        debug(F("JSON-Puffer-Pool initialisiert"));
    }

    char* acquire() {
        if (xSemaphoreTake(mutex, 100 / portTICK_PERIOD_MS) == pdTRUE) {
            for (int i = 0; i < JSON_BUFFER_COUNT; i++) {
                if (!inUse[i]) {
                    inUse[i] = true;
                    xSemaphoreGive(mutex);
                    return buffers[i];
                }
            }
            xSemaphoreGive(mutex);
        }
        // Fallback wenn kein Puffer verfügbar ist
        debug(F("WARNUNG: Kein JSON-Puffer verfügbar, verwende Heap!"));
        return new char[JSON_BUFFER_SIZE];
    }

    void release(char* buffer) {
        if (!buffer) return;
        if (xSemaphoreTake(mutex, 100 / portTICK_PERIOD_MS) == pdTRUE) {
            for (int i = 0; i < JSON_BUFFER_COUNT; i++) {
                if (buffer == buffers[i]) {
                    inUse[i] = false;
                    xSemaphoreGive(mutex);
                    return;
                }
            }
            xSemaphoreGive(mutex);
        }
        // delete[] immer, wenn nicht im Pool, auch wenn der Mutex scheiterte.
        delete[] buffer;
    }
};

JsonBufferPool jsonPool;

void initJsonPool() {
    jsonPool.init();
}

void sendJson(const JsonDocument &doc, int code) {
    char* jsonBuffer = jsonPool.acquire();
    serializeJson(doc, jsonBuffer, JSON_BUFFER_SIZE);
    server.send(code, "application/json", jsonBuffer);
    jsonPool.release(jsonBuffer);
}

DeserializationError parseJsonBody(JsonDocument &doc) {
    String jsonStr = server.arg("plain");
    return deserializeJson(doc, jsonStr);
}


// ===== Dateisystem-Initialisierung =====

void initFS() {
    if (!LittleFS.begin()) {
        debug(F("LittleFS Mount Failed, attempting format..."));
        if (!LittleFS.format()) {
            debug(F("LittleFS Format Failed!"));
            return;
        }
        if (!LittleFS.begin()) {
            debug(F("LittleFS Still Not Working After Format!"));
            return;
        }
    }

    const char* directories[] = {"/data", "/temp", "/extract", "/extract/css", "/extract/js", "/backup", "/css", "/js"};
    for (const char* dir : directories) {
        if (!LittleFS.exists(dir)) {
            debug(String(F("Creating directory: ")) + dir);
            if (!LittleFS.mkdir(dir)) {
                debug(String(F("Failed to create directory: ")) + dir);
                // Continue anyway, the operation might work later
            }
        }
    }


    if (!LittleFS.exists("/ui-version.txt")) {
        debug(F("Creating ui-version.txt..."));
        File versionFile = LittleFS.open("/ui-version.txt", "w");
        if (versionFile) {
            versionFile.print(SOFTWARE_VERSION);
            versionFile.close();
        }
    }

    // Keine /firmware-version.txt: sie überlebt einen USB-Flash und meldet dann eine alte Version.
}

// ===== Versions-Abfragen =====

String getCurrentUiVersion() {
    if (LittleFS.exists("/ui-version.txt")) {
        File versionFile = LittleFS.open("/ui-version.txt", "r");
        if (versionFile) {
            String version = versionFile.readString();
            versionFile.close();
            version.trim();
            return version;
        }
    }

    return String(SOFTWARE_VERSION);
}

String getCurrentFirmwareVersion() {
    // Einkompilierte Version, die einzige Quelle, die nicht veraltet.
    return String(SOFTWARE_VERSION);
}

// ===== Speicherinformationen =====

void getStorageInfo(uint64_t &totalBytes, uint64_t &usedBytes, uint64_t &freeBytes) {
    totalBytes = LittleFS.totalBytes();
    usedBytes = LittleFS.usedBytes();
    freeBytes = totalBytes - usedBytes;
}

// ===== Statische Dateien =====

void handleStaticFile(String path) {
    if (path.endsWith("/")) path += "index.html";

    String contentType = "text/html";
    bool isCacheable = false; // CSS/JS duerfen lange gecacht werden, HTML nicht
    if (path.endsWith(".css")) { contentType = "text/css"; isCacheable = true; }
    else if (path.endsWith(".js")) { contentType = "application/javascript"; isCacheable = true; }
    else if (path.endsWith(".json")) contentType = "application/json";
    else if (path.endsWith(".png")) { contentType = "image/png"; isCacheable = true; }
    else if (path.endsWith(".jpg")) { contentType = "image/jpeg"; isCacheable = true; }
    else if (path.endsWith(".ico")) { contentType = "image/x-icon"; isCacheable = true; }

    if (!path.startsWith("/")) {
        path = "/" + path;
    }

    // Direkt öffnen statt exists()+open(), spart einen Dateisystem-Zugriff.
    File file = LittleFS.open(path, "r");
    if (file) {
        if (isCacheable) {
            server.sendHeader("Cache-Control", "public, max-age=86400");
        } else {
            server.sendHeader("Cache-Control", "no-cache");
        }
        server.streamFile(file, contentType);
        file.close();
    } else {
        server.send(404, "text/plain", "Datei nicht gefunden: " + path);
    }
}

// ===== System-Logging =====

void logSystemStatus() {
    unsigned long currentMillis = millis();

    if (currentMillis - appState.lastStatusLog >= STATUS_LOG_INTERVAL) {
        debug(F("=== SYSTEM STATUS ==="));
        debug(String(F("Uptime: ")) + String(currentMillis / 1000 / 60) + F(" minutes"));
        debug(String(F("Free Heap: ")) + String(ESP.getFreeHeap()) + F(" bytes"));
        debug(String(F("WiFi Status: ")) + (WiFi.status() == WL_CONNECTED ? "Connected" : "Disconnected"));
        debug(String(F("WiFi RSSI: ")) + String(WiFi.RSSI()) + F(" dBm"));
        debug(String(F("MQTT Enabled: ")) + (appState.mqttEnabled ? "Yes" : "No"));
        if (appState.mqttEnabled) {
            debug(String(F("MQTT Status: ")) + (mqtt.isConnected() ? "Connected" : "Disconnected"));
        }
        debug(String(F("LED Status: ")) + (appState.lightOn ? "ON" : "OFF") + ", Mode: " + (appState.autoMode ? "Auto" : "Manual"));
        debug(String(F("Current Sentiment: ")) + String(appState.sentimentScore, 2) + F(" (") + appState.sentimentCategory + F(")"));
        debug(String(F("DHT Values: T=")) + String(appState.currentTemp, 1) + F("C, H=") + String(appState.currentHum, 1) + F("%"));
        debug(String(F("Intervals: Mood=")) + String(appState.moodUpdateInterval / 1000) + F("s, DHT=") + String(appState.dhtUpdateInterval / 1000) + F("s"));
        debug(F("===================="));

        appState.lastStatusLog = currentMillis;
    }
}

// ===== Web-Server Setup =====

void setupWebServer() {
    // WebServer liefert nur angemeldete Header; collectHeaders() ersetzt die Liste, darum nur hier.
    static const char *originHeaders[] = {"Sec-Fetch-Site", "Origin"};
    server.collectHeaders(originHeaders, 2);

    // Statische Dateien aus LittleFS
    server.on("/", HTTP_GET, []()
              { handleStaticFile("/index.html"); });

    server.on("/setup", HTTP_GET, []()
              { handleStaticFile("/setup.html"); });

    server.on("/mood", HTTP_GET, []()
              { handleStaticFile("/mood.html"); });

    server.on("/favicon.ico", HTTP_GET, []() {
        if (LittleFS.exists("/favicon.ico")) {
            File file = LittleFS.open("/favicon.ico", "r");
            server.sendHeader("Cache-Control", "public, max-age=86400");
            server.streamFile(file, "image/x-icon");
            file.close();
        } else {
            server.sendHeader("Cache-Control", "public, max-age=86400");
            server.send(204); // No content
        }
    });

    // For CSS and JS files that might be missing
    server.on("/css/style.css", HTTP_GET, []() { handleStaticFile("/css/style.css"); });
    server.on("/css/mood.css", HTTP_GET, []() { handleStaticFile("/css/mood.css"); });
    server.on("/js/script.js", HTTP_GET, []() { handleStaticFile("/js/script.js"); });
    server.on("/js/mood.js", HTTP_GET, []() { handleStaticFile("/js/mood.js"); });
    server.on("/js/setup.js", HTTP_GET, []() { handleStaticFile("/js/setup.js"); });

    registerSystemRoutes();
    registerSettingsRoutes();
    registerLightRoutes();
    registerUpdateRoutes();

    // Generischer Handler für alle anderen statischen Dateien
    server.onNotFound([]() {
        String path = server.uri();
        handleStaticFile(path);
    });

    // server.begin() erst nach der WiFi-Initialisierung (connectWiFiAndStartServices, startAPModeWithServer).
    debug(F("Webserver-Routen registriert"));
}


// === Regelmäßiger System-Gesundheitscheck ===
void runSystemHealthCheck() {
    unsigned long currentMillis = millis();
    debug(F("Führe regelmäßige Systemprüfung durch..."));

    memMonitor.update();


    sysHealth.update();

    if (sysHealth.isRestartRecommended()) {
        debug(F("System empfiehlt Neustart - plane Neustart für 3:00 Uhr..."));

        time_t now;
        time(&now);
        struct tm timeinfo;
        localtime_r(&now, &timeinfo);

        if (timeinfo.tm_hour >= NIGHT_REBOOT_HOUR_START && timeinfo.tm_hour < NIGHT_REBOOT_HOUR_END) {
            debug(F("Nachtstunden, führe Neustart sofort durch..."));
            appState.rebootNeeded = true;
            appState.rebootTime = currentMillis + NIGHT_REBOOT_DELAY;
        } else {
            debug(F("Neustart verschoben auf Nachtstunden..."));
            Preferences prefs;
            prefs.begin("syshealth", false);
            prefs.putBool("restartPending", true);
            prefs.end();
        }
    } else {
        // Selbstheilung: restartPending löschen wenn kein Neustart mehr nötig
        Preferences prefs;
        prefs.begin("syshealth", false);
        if (prefs.getBool("restartPending", false)) {
            debug(F("Neustart-Empfehlung aufgehoben, lösche restartPending-Flag"));
            prefs.putBool("restartPending", false);
        }
        prefs.end();
    }

    {
        Preferences prefs;
        prefs.begin("syshealth", true);
        bool restartPending = prefs.getBool("restartPending", false);
        prefs.end();

        if (restartPending) {
            time_t now;
            time(&now);
            struct tm timeinfo;
            localtime_r(&now, &timeinfo);

            if (timeinfo.tm_hour >= SCHEDULED_REBOOT_HOUR_START && timeinfo.tm_hour < SCHEDULED_REBOOT_HOUR_END) {
                debug(F("Geplanter Neustart wird ausgeführt..."));
                appState.rebootNeeded = true;
                appState.rebootTime = currentMillis + SCHEDULED_REBOOT_DELAY;

                Preferences prefs2;
                prefs2.begin("syshealth", false);
                prefs2.putBool("restartPending", false);
                prefs2.end();
            }
        }
    }

    uint64_t total, used, free;
    getStorageInfo(total, used, free);
    float percentUsed = (total > 0) ? ((float)used * 100.0 / total) : 0;

    if (percentUsed > STORAGE_WARNING_PERCENT) {
        debug(F("Hohe Dateisystembelegung erkannt"));
    }

    appState.lastSystemHealthCheckTime = currentMillis;
}

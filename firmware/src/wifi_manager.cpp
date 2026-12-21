#include "wifi_manager.h"

#include <WiFi.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <Adafruit_NeoPixel.h>
#include "esp_wifi.h"
#include <ESPmDNS.h>
#include <time.h>
#include "MoodlightUtils.h"

// Captive Portal IP (192.168.4.1 — Standard-IP fuer den Access Point)
#ifndef CAPTIVE_PORTAL_IP
#define CAPTIVE_PORTAL_IP \
    {192, 168, 4, 1}
#endif

// Externe Globals aus moodlight.cpp
extern AppState appState;
extern Adafruit_NeoPixel pixels;
extern WatchdogManager watchdog;

#include "debug.h"
#include "web_server.h"

// Hardware-Instanz — definiert in diesem Modul
DNSServer dnsServer;

extern void setStatusLED(int mode);

// Captive Portal Redirect Handler — leitet alle unbekannten Anfragen zur Setup-Seite
class CaptiveRequestHandler : public RequestHandler
{
public:
    CaptiveRequestHandler() {}
    virtual ~CaptiveRequestHandler() {}

    // Arduino-Core 3.x reicht die WebServer-Referenz durch, 2.x nicht.
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
    bool canHandle(WebServer &server, HTTPMethod method, const String &uri) override
#else
    bool canHandle(HTTPMethod method, const String &uri) override
#endif
    {
        return true; // Faengt alles ab
    }

    bool handle(WebServer &server, HTTPMethod requestMethod, const String &requestUri) override {
        // Don't create new strings in this critical handler
        if (requestUri.startsWith("/setup") ||
            requestUri.startsWith("/wifiscan") ||
            requestUri.startsWith("/style.css") ||
            requestUri.startsWith("/logs") ||
            requestUri.startsWith("/status") ||
            requestUri == "/") {
            return false; // Normal handler
        }

        static const char* redirectUrl = "http://192.168.4.1/setup";
        server.sendHeader("Location", redirectUrl, true);
        server.send(302, "text/plain", "");
        return true;
    }
};

// Nicht blockierend: checkNtpTimeSync() prüft das Ergebnis im nächsten Loop-Durchlauf.
void initTime() {
    if (WiFi.status() != WL_CONNECTED) {
        debug(F("NTP: Kann Zeit nicht synchronisieren, kein WLAN"));
        return;
    }

    debug(F("NTP: Starte Zeitsynchronisation..."));

    configTime(0, 0, NTP_SERVER, "time.nist.gov");

    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();

}

// === NTP-Sync-Status pruefen (nicht-blockierend, im naechsten Loop-Durchlauf aufrufen) ===
void checkNtpTimeSync() {
    if (appState.timeInitialized) return;

    time_t now;
    time(&now);

    if (now > 1600000000) { // Timestamp after 2020
        appState.timeInitialized = true;
        struct tm timeinfo;
        localtime_r(&now, &timeinfo);

        char dateStr[64];
        strftime(dateStr, sizeof(dateStr), "%d.%m.%Y %H:%M:%S", &timeinfo);
        debug(String(F("NTP: Zeit synchronisiert - ")) + dateStr);
    }
}

// === Sichere WiFi-Verbindung mit Timeout ===
bool safeWiFiConnect(const String &ssid, const String &password, unsigned long timeout)
{
    debug(String(F("Safely connecting to WiFi: ")) + ssid);

    WiFi.disconnect(true);
    delay(100);

    WiFi.setSleep(false);
    WiFi.begin(ssid.c_str(), password.c_str());

    unsigned long startTime = millis();
    int dotCounter = 0;

    while (WiFi.status() != WL_CONNECTED)
    {
        if (millis() - startTime > timeout)
        {
            debug(F("WiFi connection timeout"));
            return false;
        }

        delay(50);
        dotCounter++;
        if (dotCounter % 10 == 0)
        {
            debug(".");
            watchdog.feed(); // Watchdog füttern alle 500ms während Verbindungsaufbau
            yield();
        }
    }

    // Explicitly disable power save after connection
    esp_wifi_set_ps(WIFI_PS_NONE);
    debug(String(F("WiFi connected! IP: ")) + WiFi.localIP().toString());
    return true;
}

// === WiFi Station-Modus starten ===
bool startWiFiStation()
{
    if (!appState.wifiConfigured || appState.wifiSSID.isEmpty())
    {
        debug(F("Keine WiFi-Konfiguration vorhanden."));
        return false;
    }

    debug(String(F("Verbinde mit WiFi: ")) + appState.wifiSSID);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.persistent(false);

    bool connected = safeWiFiConnect(appState.wifiSSID, appState.wifiPassword, 15000);

    if (connected)
    {
        appState.wifiWasConnected = true;
        appState.wifiConnectedSince = millis(); // Stabilitäts-Timer starten
        appState.wifiEverConnected = true;

        initTime();
    }
    else
    {
        debug(F("WiFi Verbindungs-Timeout! Fahre trotzdem fort."));
    }

    return connected;
}

// === WiFi-Netzwerke scannen fuer Setup-Seite ===
String scanWiFiNetworks()
{
    debug(F("Scanne WiFi-Netzwerke..."));

    int n = WiFi.scanNetworks();
    debug(String(F("Scan abgeschlossen: ")) + n + F(" Netzwerke gefunden"));

    JsonDocument doc; // Groesser fuer viele WiFi-Netzwerke
    JsonArray networks = doc["networks"].to<JsonArray>();

    for (int i = 0; i < n; i++)
    {
        JsonObject network = networks.add<JsonObject>();
        network["ssid"] = WiFi.SSID(i);
        network["rssi"] = WiFi.RSSI(i);
        network["secure"] = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
    }

    String jsonResult;
    serializeJson(doc, jsonResult);
    WiFi.scanDelete(); // Scan-Ergebnisse freigeben, nachdem sie serialisiert wurden
    return jsonResult;
}

// === DNS-Anfragen fuer Captive Portal verarbeiten ===
void processDNS()
{
    if (appState.isInConfigMode)
    {
        dnsServer.processNextRequest();
    }
}

// === Periodischen WiFi-Reconnect pruefen und durchfuehren ===
void checkAndReconnectWifi()
{
    if (appState.isInConfigMode)
    {
        return;
    }

    unsigned long currentMillis = millis();

    // Only check WiFi every 5 seconds to reduce load
    static unsigned long lastWifiStatusCheck = 0;
    if (currentMillis - lastWifiStatusCheck < 5000)
    {
        return;
    }
    lastWifiStatusCheck = currentMillis;

    if (WiFi.status() != WL_CONNECTED)
    {
        if (appState.wifiWasConnected)
        {
            debug(F("WiFi Verbindung verloren! Starte Reconnect-Prozess..."));
            appState.wifiWasConnected = false;
            appState.wifiReconnectActive = true;  // Unterdrueckt pixels.show() waehrend Reconnect
            appState.wifiReconnectAttempts = 0;
            appState.wifiReconnectDelay = 5000;
            appState.disconnectStartMs = millis();  // Grace-Timer starten, KEIN setStatusLED(1) hier
        }

        // Status-LED erst nach Grace Period aktivieren
        if (appState.disconnectStartMs > 0 && (currentMillis - appState.disconnectStartMs > STATUS_LED_GRACE_MS)) {
            setStatusLED(1);
            appState.disconnectStartMs = 0;  // Einmalig setzen
        }

        if (currentMillis - appState.lastWifiCheck >= appState.wifiReconnectDelay)
        {
            appState.lastWifiCheck = currentMillis;
            appState.wifiReconnectAttempts++;

            if (appState.wifiConfigured && !appState.wifiSSID.isEmpty())
            {
                debug(String(F("WiFi Reconnect Versuch #")) + appState.wifiReconnectAttempts + String(F(" mit Delay ")) + String(appState.wifiReconnectDelay / 1000) + "s");

                WiFi.disconnect(true);
                delay(100);
                WiFi.begin(appState.wifiSSID.c_str(), appState.wifiPassword.c_str());

                // Short non-blocking wait time — feed watchdog to prevent WDT reset during reconnect
                unsigned long reconnectStart = millis();
                int attemptCount = 0;
                while (WiFi.status() != WL_CONNECTED && millis() - reconnectStart < 3000)
                {
                    delay(50);
                    attemptCount++;
                    if (attemptCount % 10 == 0)
                    {
                        watchdog.feed(); // Watchdog füttern alle 500ms während Reconnect
                        yield();
                    }
                }

                if (WiFi.status() == WL_CONNECTED)
                {
                    debug(F("WiFi erfolgreich wieder verbunden!"));
                    appState.wifiWasConnected = true;
                    appState.wifiReconnectActive = false;  // Reconnect beendet, LEDs wieder freigeben
                    appState.disconnectStartMs = 0;         // Grace-Timer zuruecksetzen
                    appState.wifiReconnectAttempts = 0;
                    appState.wifiReconnectDelay = 5000;
                    appState.wifiConnectedSince = millis(); // Stabilitäts-Timer starten
                    appState.wifiEverConnected = true;

                    // Explicitly disable power save mode after connection
                    esp_wifi_set_ps(WIFI_PS_NONE);

                    if (!appState.timeInitialized) {
                        initTime();
                    }

                    setStatusLED(0);
                }
                else
                {
                    appState.wifiReconnectDelay = min(appState.wifiReconnectDelay * 2, (unsigned long)MAX_RECONNECT_DELAY);
                    debug(String(F("WiFi Reconnect fehlgeschlagen. Naechster Versuch in ")) + String(appState.wifiReconnectDelay / 1000) + "s");
                }
            }
        }
    }
    else if (!appState.wifiWasConnected)
    {
        debug(F("WiFi ist wieder verbunden."));
        appState.wifiWasConnected = true;
        appState.wifiReconnectActive = false;  // Reconnect beendet, LEDs wieder freigeben
        appState.disconnectStartMs = 0;         // Grace-Timer zuruecksetzen
        appState.wifiReconnectAttempts = 0;
        appState.wifiReconnectDelay = 5000;
        appState.wifiConnectedSince = millis(); // Stabilitäts-Timer starten
        appState.wifiEverConnected = true;

        esp_wifi_set_ps(WIFI_PS_NONE);

        if (!appState.timeInitialized) {
            initTime();
        }

        setStatusLED(0);
    }

    // Status-LED zustandsbasiert: steht WLAN und antwortet die API, blinkt nichts.
    bool wifiOk = (WiFi.status() == WL_CONNECTED);
    bool apiOk  = appState.sentimentAPIAvailable;

    if (wifiOk && apiOk && (appState.statusLedMode == 1 || appState.statusLedMode == 2)) {
        setStatusLED(0);
        appState.disconnectStartMs = 0;
        debug(F("Status-LED zurueckgesetzt: WLAN und API sind in Ordnung"));
    }

    yield();
    delay(1);
}

// === AP-Modus mit Server-Start (fuer Setup-Phase) ===
void startAPModeWithServer()
{
    debug(F("Starte Access Point Modus..."));

    // Status-LED via Serial signalisieren, da pixels.show() vermieden wird
    debug(F("AP Mode activated (visual LED indicator skipped during init)."));

    WiFi.mode(WIFI_AP);
    delay(300); // Laengere Verzoegerung fuer Modus-Wechsel

    WiFi.softAP(DEFAULT_AP_NAME, DEFAULT_AP_PASSWORD);

    IPAddress IP = CAPTIVE_PORTAL_IP;
    IPAddress subnet(255, 255, 255, 0);
    WiFi.softAPConfig(IP, IP, subnet);

    delay(500);

    WiFi.disconnect(true); // Disconnect STA mode if it was somehow active

    // ESP-IDF Power Save im AP-Modus aus
    esp_wifi_set_ps(WIFI_PS_NONE);
    debug(F("ESP-IDF WiFi Power Save explicitly disabled (AP)."));

    server.begin();
    debug(F("Webserver im AP-Modus gestartet"));

    // setupWebServer() lief bereits global, nicht erneut aufrufen.

    dnsServer.start(DNS_PORT, "*", IP);
    appState.isInConfigMode = true; // Dies markiert, dass wir im AP-Modus sind

    debug("AP gestartet mit IP " + WiFi.softAPIP().toString());
    debug(String(F("SSID: ")) + DEFAULT_AP_NAME);

    server.addHandler(new CaptiveRequestHandler());

    // Status LED fuer AP-Modus (wird in loop aktualisiert)
    setStatusLED(5);

    appState.apModeStartTime = millis();
}

// === WiFi verbinden + NTP + mDNS + Server starten ===
bool connectWiFiAndStartServices() {
    if (!appState.wifiConfigured || appState.wifiSSID.isEmpty()) {
        debug(F("Keine WiFi-Konfiguration gefunden. Starte Access Point..."));
        startAPModeWithServer();
        return false;
    }

    debug(String(F("Vorhandene WiFi-Konfiguration gefunden: ")) + appState.wifiSSID);

    bool wifiConnected = startWiFiStation();

    if (!wifiConnected) {
        debug(F("WLAN beim Start nicht erreichbar, verbinde im Betrieb weiter."));
        appState.disconnectStartMs = millis();  // Status-LED nach der Grace Period
        return false;
    }

    debug(F("WiFi verbunden. Deaktiviere explizit Power Save..."));
    esp_wifi_set_ps(WIFI_PS_NONE);
    debug(F("ESP-IDF WiFi Power Save explicitly disabled (STA)."));

    // Verwaiste TCP-Sessions nach schnellem Reboot lassen lwIP sonst beim ersten Request abstürzen.
    debug(F("Warte auf TCP-Stack-Stabilisierung..."));
    delay(WIFI_SETTLE_MS);
    watchdog.feed();

    startNetworkServices();
    return true;
}

// === NTP + Webserver + mDNS, genau einmal pro Boot ===
void startNetworkServices() {
    if (appState.networkServicesStarted) return;
    appState.networkServicesStarted = true;

    initTime();

    debug(F("Starte Webserver..."));
    server.begin();
    debug(F("Webserver gestartet"));

    if (MDNS.begin("moodlight")) {
        MDNS.addService("http", "tcp", 80);
        debug(F("mDNS responder gestartet"));
    } else {
        debug(F("mDNS start fehlgeschlagen"));
    }
}

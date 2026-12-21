// Web-Server-Routen: Licht an/aus, Modus, Farbe, Helligkeit und Sentiment-Abruf.

#include "web_server_internal.h"

#include <Adafruit_NeoPixel.h>

#include "led_controller.h"
#include "mqtt_handler.h"

extern Adafruit_NeoPixel pixels;

#include "debug.h"

void registerLightRoutes() {
    // Force-Refresh fuer Sentiment — nutzt den gleichen Flag-Mechanismus wie HA-Button
    server.on("/refresh", HTTP_GET, []() {
        if (rejectCrossSite()) return;
        debug(F("Force-Update via Web — setze Flag fuer naechsten Loop"));
        server.send(200, "text/plain", "Refresh initiated");
        // Flag setzen, loop() fuehrt den Abruf sicher aus (wie beim HA-Button)
        appState.mqttRefreshPending = true;
    });

    server.on("/toggle-light", HTTP_GET, []() {
        if (rejectCrossSite()) return;
        appState.lightOn = !appState.lightOn;

        server.send(200, "text/plain", "OK");

        // LED-Update ueber Mutex-geschuetzten Pfad (NICHT pixels.show() direkt!)
        updateLEDs();

        appState.settingsNeedSaving = true;
        appState.lastSettingsSaved = millis();

        if (appState.mqttEnabled && mqtt.isConnected()) {
            haLight.setState(appState.lightOn);
        }

        debug(String(F("Licht über Web umgeschaltet: ")) + (appState.lightOn ? "AN" : "AUS"));
    });

    server.on("/toggle-mode", HTTP_GET, []() {
        if (rejectCrossSite()) return;
        appState.autoMode = !appState.autoMode;
        if (appState.mqttEnabled && mqtt.isConnected()) {
            haMode.setState(appState.autoMode ? 0 : 1);
        }

        if (appState.lightOn) {
            updateLEDs();
        }
        // Farbe des neuen Modus an HA melden (loop() sendet), auch bei ausgeschaltetem Licht
        appState.haLightStateDirty = true;

        appState.settingsNeedSaving = true;
        appState.lastSettingsSaved = millis();

        server.send(200, "text/plain", "OK");
        debug(String(F("Modus über Web umgeschaltet: ")) + (appState.autoMode ? "Auto" : "Manual"));
    });

    server.on("/set-color", HTTP_GET, []() {
        if (rejectCrossSite()) return;
        if (server.hasArg("hex")) {
            String hexColor = server.arg("hex");

            const char* hexStr = hexColor.c_str();
            if (hexStr[0] == '#') hexStr++; // führendes '#' überspringen
            uint32_t rgb = 0;
            if (sscanf(hexStr, "%x", &rgb) != 1) {
                server.send(400, "text/plain; charset=utf-8", "Ungültiger Hex-Farbwert");
                return;
            }
            rgb &= 0xFFFFFF;

            uint8_t r = (rgb >> 16) & 0xFF;
            uint8_t g = (rgb >> 8) & 0xFF;
            uint8_t b = rgb & 0xFF;

            // Wie bei HA schaltet eine Farbwahl im Auto-Modus auf Manual, ohne Startphasen-Sperre.
            uint32_t newColor = pixels.Color(r, g, b);
            ColorCommandAction action = decideColorCommand(appState.autoMode, false,
                                                           newColor, appState.manualColor);
            if (action != ColorCommandAction::Ignore) {
                appState.manualColor = newColor;
                if (action == ColorCommandAction::SwitchToManualAndApply) {
                    appState.autoMode = false;
                    if (appState.mqttEnabled && mqtt.isConnected()) {
                        haMode.setState(1);
                    }
                    debug(F("Farbwahl über Web im Auto-Modus — wechsle auf Manual"));
                }

                if (!appState.autoMode && appState.lightOn) {
                    updateLEDs();
                }

                // HA bekommt die angezeigte Farbe ueber loop() (syncHaLightState)
                appState.haLightStateDirty = true;

                appState.settingsNeedSaving = true;
                appState.lastSettingsSaved = millis();
            }

            server.send(200, "text/plain", "OK");
            debug(String(F("Farbe über Web gesetzt: #")) + hexColor);
        } else {
            server.send(400, "text/plain", "Missing hex parameter");
        }
    });

    server.on("/set-brightness", HTTP_GET, []() {
        if (rejectCrossSite()) return;
        if (server.hasArg("value")) {
            int brightness = server.arg("value").toInt();
            brightness = constrain(brightness, 10, 255);
            appState.manualBrightness = brightness;

            if (!appState.autoMode && appState.lightOn) {
                updateLEDs();
            }

            // HA bekommt die angezeigte Helligkeit über loop(); der Modus wechselt nicht.
            appState.haLightStateDirty = true;

            appState.settingsNeedSaving = true;
            appState.lastSettingsSaved = millis();

            server.send(200, "text/plain", "OK");
            debug(String(F("Helligkeit über Web gesetzt: ")) + brightness);
        } else {
            server.send(400, "text/plain", "Missing value parameter");
        }
    });
}

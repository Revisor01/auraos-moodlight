// Web-Server-Routen: Firmware- und UI-Upload, Update-Suche und -Installation.

#include "web_server_internal.h"

#include <ArduinoJson.h>
#include <WiFi.h>
#include <Update.h>
#include "LittleFS.h"
#define DEST_FS_USES_LITTLEFS
#include <ESP32-targz.h>

#include "led_controller.h"
#include "update_checker.h"

#include "debug.h"

// ===== Datei-Hilfsfunktionen =====

static bool copyFile(const String& source, const String& destination) {
    if (!LittleFS.exists(source)) {
        debug("Quelldatei existiert nicht: " + source);
        return false;
    }

    File sourceFile = LittleFS.open(source, "r");
    if (!sourceFile) {
        debug("Quelldatei konnte nicht geöffnet werden: " + source);
        return false;
    }

    File destFile = LittleFS.open(destination, "w");
    if (!destFile) {
        debug("Zieldatei konnte nicht erstellt werden: " + destination);
        sourceFile.close();
        return false;
    }

    static uint8_t buffer[512];
    size_t bytesRead = 0;

    while ((bytesRead = sourceFile.read(buffer, sizeof(buffer))) > 0) {
        if (destFile.write(buffer, bytesRead) != bytesRead) {
            debug(F("Fehler beim Schreiben in Zieldatei"));
            sourceFile.close();
            destFile.close();
            return false;
        }
        yield(); // Allow for WiFi processing
    }

    debug("Datei kopiert von " + source + " nach " + destination);
    destFile.close();
    sourceFile.close();
    return true;
}

// Helper function to delete a directory recursively
static bool deleteDir(const String& dirPath) {
    File root = LittleFS.open(dirPath);
    if (!root) {
        return false;
    }

    if (!root.isDirectory()) {
        return false;
    }

    File file = root.openNextFile();

    while (file) {
        if (file.isDirectory()) {
            String path = String(file.path());
            file = root.openNextFile(); // Get next file before deleting directory
            deleteDir(path);
        } else {
            String path = String(file.path());
            file = root.openNextFile(); // Get next file before deleting file
            LittleFS.remove(path);
        }
    }

    return LittleFS.rmdir(dirPath);
}

// ===== UI-Upload Handler =====

// Statisches Erfolgsflag über Extraktion, Kopieren und Platzprüfung hinweg
static bool uiUploadSuccess = false;
static String uiUploadError = "";
static File uiUploadFile;

void handleUiUpload() {
    if (isCrossSite()) return;
    HTTPUpload& upload = server.upload();
    static String uploadPath;
    static bool isTgzFile = false;
    static String extractedVersion;

    if (upload.status == UPLOAD_FILE_START) {
        uiUploadSuccess = false;
        uiUploadError = "";
        extractedVersion = "";
        uploadPath = "";

        String filename = upload.filename;
        Serial.printf("UI Upload: %s\n", filename.c_str());
        debug(String(F("UI Upload gestartet: ")) + filename);

        isTgzFile = filename.endsWith(".tgz") || filename.endsWith(".tar.gz");
        if (!isTgzFile) {
            debug(F("Fehler: Keine TGZ-Datei"));
            uiUploadError = "Keine TGZ-Datei";
            return;
        }

        // Freier Platz muss mindestens 3x Content-Length sein (TGZ, entpackt, Backup).
        int contentLength = server.clientContentLength();
        if (contentLength > 0) {
            uint64_t total, used, free;
            getStorageInfo(total, used, free);
            if (free < (uint64_t)contentLength * 3) {
                debug(String(F("Fehler: Nicht genuegend freier Speicherplatz fuer Upload (")) +
                      String((unsigned long)free) + F(" frei, ") + String((unsigned long)contentLength * 3) + F(" benoetigt)"));
                uiUploadError = "Nicht genuegend freier Speicherplatz";
                isTgzFile = false;
                return;
            }
        }

        // Extract version — nur bei UI-Praefix (Firmware-Dateien haben anderes Namensschema)
        if (filename.startsWith("UI-") && filename.length() > 3) {
            String versionStr = filename.substring(3);
            int dashPos = versionStr.indexOf("-");
            if (dashPos > 0) {
                extractedVersion = versionStr.substring(0, dashPos);
                debug(String(F("UI-Version aus Dateiname: ")) + extractedVersion);
            }
        }

        if (!LittleFS.exists("/temp")) {
            debug(F("Erstelle Verzeichnis /temp"));
            if (!LittleFS.mkdir("/temp")) {
                debug(F("Fehler beim Erstellen des /temp Verzeichnisses"));
                uiUploadError = "Konnte /temp nicht erstellen";
                return;
            }
        }

        if (!LittleFS.exists("/extract")) {
            debug(F("Erstelle Verzeichnis /extract"));
            if (!LittleFS.mkdir("/extract")) {
                debug(F("Fehler beim Erstellen des /extract Verzeichnisses"));
                uiUploadError = "Konnte /extract nicht erstellen";
                return;
            }
        }

        if (!LittleFS.exists("/extract/css")) {
            LittleFS.mkdir("/extract/css");
        }

        if (!LittleFS.exists("/extract/js")) {
            LittleFS.mkdir("/extract/js");
        }

        debug(F("Lösche alten Inhalt in /temp"));
        File tempRoot = LittleFS.open("/temp");
        if (tempRoot && tempRoot.isDirectory()) {
            File tempFile = tempRoot.openNextFile();
            while (tempFile) {
                String path = String(tempFile.path());
                tempFile = tempRoot.openNextFile();
                LittleFS.remove(path);
            }
        }

        debug(F("Lösche alten Inhalt in /extract"));
        File extractRoot = LittleFS.open("/extract");
        if (extractRoot && extractRoot.isDirectory()) {
            File extractFile = extractRoot.openNextFile();
            while (extractFile) {
                String path = String(extractFile.path());
                extractFile = extractRoot.openNextFile();
                LittleFS.remove(path);
            }
        }

        uploadPath = "/temp/" + filename;
        debug(String(F("Upload-Pfad: ")) + uploadPath);

        // Datei-Handle einmal pro Upload öffnen, nicht bei jedem WRITE.
        uiUploadFile = LittleFS.open(uploadPath, "w");
        if (!uiUploadFile) {
            debug(F("Fehler beim Erstellen der TGZ-Datei"));
            uiUploadError = "Konnte TGZ-Datei nicht erstellen";
            return;
        }
    }
    else if (upload.status == UPLOAD_FILE_WRITE && isTgzFile) {
        if (uiUploadFile) {
            size_t bytesWritten = uiUploadFile.write(upload.buf, upload.currentSize);
            if (bytesWritten != upload.currentSize) {
                debug(String(F("Fehler beim Schreiben: Nur ")) + bytesWritten + F(" von ") + upload.currentSize + F(" Bytes geschrieben"));
                uiUploadError = "Fehler beim Schreiben der Upload-Datei";
            }
        } else {
            debug(F("Fehler: TGZ-Datei-Handle nicht offen zum Schreiben"));
            uiUploadError = "Upload-Datei nicht offen";
        }
    }
    else if (upload.status == UPLOAD_FILE_ABORTED) {
        debug(F("UI Upload abgebrochen"));
        if (uiUploadFile) {
            uiUploadFile.close();
        }
        if (uploadPath.length() > 0 && LittleFS.exists(uploadPath)) {
            LittleFS.remove(uploadPath);
        }
        isTgzFile = false;
        uploadPath = "";
        uiUploadError = "Upload abgebrochen";
    }
    else if (upload.status == UPLOAD_FILE_END && isTgzFile) {
        if (uiUploadFile) {
            uiUploadFile.close();
        }

        debug(String(F("UI Upload abgeschlossen: ")) + upload.totalSize + F(" Bytes"));
        debug(F("Starte TAR-Extraktion..."));

        debug(String(F("Verfügbarer Heap vor Extraktion: ")) + ESP.getFreeHeap());

        TarGzUnpacker *TARGZUnpacker = new TarGzUnpacker();

        TARGZUnpacker->setTarVerify(false);  // Skip verification to save memory
        TARGZUnpacker->setupFSCallbacks(targzTotalBytesFn, targzFreeBytesFn);
        TARGZUnpacker->setGzProgressCallback(BaseUnpacker::defaultProgressCallback);
        TARGZUnpacker->setLoggerCallback(BaseUnpacker::targzPrintLoggerCallback);
        TARGZUnpacker->setTarProgressCallback(BaseUnpacker::defaultProgressCallback);
        TARGZUnpacker->setTarStatusProgressCallback(BaseUnpacker::defaultTarStatusProgressCallback);
        TARGZUnpacker->setTarMessageCallback(BaseUnpacker::targzPrintLoggerCallback);

        debug(String(F("Entpacke ")) + uploadPath + F(" nach /extract"));
        bool success = false;

        try {
            // Direct extraction to avoid temporary files
            success = TARGZUnpacker->tarGzExpanderNoTempFile(tarGzFS, uploadPath.c_str(), tarGzFS, "/extract");
        } catch (const std::exception& e) {
            debug(String(F("Ausnahme bei Extraktion: ")) + e.what());
        } catch (...) {
            debug(F("Unbekannte Ausnahme bei Extraktion"));
        }

        debug(String(F("Verfügbarer Heap nach Extraktion: ")) + ESP.getFreeHeap());

        if (success) {
            debug(F("TAR-Extraktion erfolgreich. Überprüfe Dateien..."));

            if (!LittleFS.exists("/backup")) {
                debug(F("Erstelle Backup-Verzeichnis"));
                LittleFS.mkdir("/backup");
            }

            debug(F("Erstelle Backup der aktuellen Dateien"));
            if (LittleFS.exists("/index.html"))
                copyFile("/index.html", "/backup/index.html");
            if (LittleFS.exists("/setup.html"))
                copyFile("/setup.html", "/backup/setup.html");
            if (LittleFS.exists("/mood.html"))
                copyFile("/mood.html", "/backup/mood.html");

            if (!LittleFS.exists("/css"))
                LittleFS.mkdir("/css");
            if (!LittleFS.exists("/js"))
                LittleFS.mkdir("/js");

            debug(F("Kopiere Hauptdateien"));
            copyFile("/extract/index.html", "/index.html");
            copyFile("/extract/setup.html", "/setup.html");
            copyFile("/extract/mood.html", "/mood.html");

            debug(F("Kopiere CSS-Dateien"));
            if (LittleFS.exists("/extract/css/style.css"))
                copyFile("/extract/css/style.css", "/css/style.css");
            if (LittleFS.exists("/extract/css/mood.css"))
                copyFile("/extract/css/mood.css", "/css/mood.css");

            debug(F("Kopiere JS-Dateien"));
            if (LittleFS.exists("/extract/js/script.js"))
                copyFile("/extract/js/script.js", "/js/script.js");
            if (LittleFS.exists("/extract/js/mood.js"))
                copyFile("/extract/js/mood.js", "/js/mood.js");
            if (LittleFS.exists("/extract/js/setup.js"))
                copyFile("/extract/js/setup.js", "/js/setup.js");

            if (extractedVersion.length() > 0) {
                debug(String(F("Speichere UI-Version: ")) + extractedVersion);
                File versionFile = LittleFS.open("/ui-version.txt", "w");
                if (versionFile) {
                    versionFile.print(extractedVersion);
                    versionFile.close();
                }
            }

            // /extract nach erfolgreicher Installation rekursiv leeren
            debug(F("Leere /extract nach erfolgreicher Installation"));
            deleteDir("/extract");
            LittleFS.mkdir("/extract");
            LittleFS.mkdir("/extract/css");
            LittleFS.mkdir("/extract/js");

            debug(F("UI-Update erfolgreich!"));
            uiUploadSuccess = true;
        } else {
            int errorCode = TARGZUnpacker->tarGzGetError();
            debug(String(F("Extraktion fehlgeschlagen mit Fehler: ")) + errorCode);

            switch (errorCode) {
                case -1: uiUploadError = "Allgemeiner TAR-Lesefehler"; break;
                case -2: uiUploadError = "Nicht genuegend Speicher fuer TAR-Extraktion"; break;
                case -3: uiUploadError = "TAR-Header fehlerhaft"; break;
                case -4: uiUploadError = "TAR-Datei fehlerhaft"; break;
                case -5: uiUploadError = "Fehler beim Schreiben der extrahierten Dateien"; break;
                default: uiUploadError = "Unbekannter Fehlercode " + String(errorCode); break;
            }
            debug(String(F("Fehler: ")) + uiUploadError);
        }

        debug(F("Aufräumen nach UI-Update"));
        LittleFS.remove(uploadPath);
        uploadPath = "";

        delete TARGZUnpacker;
    }
}

void registerUpdateRoutes() {
    server.on("/ui-upload", HTTP_POST,
        []() {
            if (rejectCrossSite()) return;
            // Auf das Erfolgsflag prüfen statt immer 200 zu senden.
            if (uiUploadSuccess) {
                server.send(200, "text/html", "<html><body><h1>UI Update Complete</h1><a href='/setup'>Return to Setup</a></body></html>");
            } else {
                String errMsg = uiUploadError.length() > 0 ? uiUploadError : "Unbekannter Fehler";
                server.send(500, "text/plain; charset=utf-8", "UI-Update fehlgeschlagen: " + errMsg);
            }
        },
        handleUiUpload
    );

    server.on(
        "/update", HTTP_POST, []() {
            if (rejectCrossSite()) return;
            server.sendHeader("Connection", "close");
            if (Update.hasError()) {
                server.send(500, "text/html", "<html><body><h1>Update Failed!</h1><a href='/'>Return to Homepage</a></body></html>");
                // Kein Restart bei fehlgeschlagenem Update
            } else {
                server.send(200, "text/html", "<html><body><h1>Update Successful!</h1><p>Device is restarting...</p><script>setTimeout(function(){window.location.href='/';}, 10000);</script></body></html>");
                delay(1000);
                ESP.restart();
            }
        },
        []() {
            if (isCrossSite()) return;
            HTTPUpload &upload = server.upload();
            static String extractedVersion = "";
            static bool magicByteChecked = false;

            if (upload.status == UPLOAD_FILE_START) {
                String filename = upload.filename;
                debug("Update: " + filename);
                magicByteChecked = false;

                // Check naming convention: Firmware-X.X-AuraOS.bin
                if (filename.startsWith("Firmware-") && filename.endsWith(".bin")) {
                    int dashPos = filename.indexOf('-', 9); // Position after "Firmware-X.X"

                    if (dashPos > 0) {
                        extractedVersion = filename.substring(9, dashPos);
                        debug(String(F("Firmware-Version aus Dateiname: ")) + extractedVersion);
                    }
                } else {
                    debug(F("Warnung: Firmware folgt nicht der Namenskonvention (Firmware-X.X-AuraOS.bin)"));
                }

                setStatusLED(3); // Update-Modus für Status-LED

                if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
                    debug(F("ERROR: Update Begin fehlgeschlagen"));
                    Update.printError(Serial);
                }
            }
            else if (upload.status == UPLOAD_FILE_WRITE) {
                // Erster Chunk muss mit dem ESP32-Magic-Byte 0xE9 beginnen, gegen falsche Dateien.
                if (!magicByteChecked) {
                    magicByteChecked = true;
                    if (upload.currentSize == 0 || upload.buf[0] != 0xE9) {
                        debug(F("ERROR: Ungültige Firmware-Datei (Magic Byte 0xE9 fehlt) - Update abgebrochen"));
                        Update.abort();
                        return;
                    }
                }
                if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
                    debug(F("ERROR: Update Write fehlgeschlagen"));
                    Update.printError(Serial);
                }
            }
            else if (upload.status == UPLOAD_FILE_END) {
                if (Update.end(true)) {
                    debug("Update erfolgreich: " + String(upload.totalSize) + " Bytes");

                    if (extractedVersion.length() > 0) {
                        debug(String(F("Speichere Firmware-Version: ")) + extractedVersion);
                        File versionFile = LittleFS.open("/firmware-version.txt", "w");
                        if (versionFile) {
                            versionFile.print(extractedVersion);
                            versionFile.close();
                        }
                    }
                }
                else {
                    debug(F("ERROR: Update End fehlgeschlagen"));
                    Update.printError(Serial);
                }
            }
            else if (upload.status == UPLOAD_FILE_ABORTED) {
                debug(F("Firmware-Update abgebrochen"));
                Update.abort();
                setStatusLED(0);
            }
        });

    // Update-Status fuer die WebUI: was liegt bereit, was ist gerade los
    server.on("/api/update/status", HTTP_GET, []() {
        JsonDocument doc;
        doc["current"] = MOODLIGHT_VERSION;
        doc["check_enabled"] = appState.updateCheckEnabled;
        doc["update_available"] = appState.updateAvailable;
        doc["in_progress"] = appState.updateInProgress;
        if (appState.updateAvailable) {
            doc["latest"] = appState.updateVersion;
            // Release-Notes nur verlinkt, das spart RAM.
            doc["release_url"] = appState.updateReleaseUrl;
            doc["size"] = appState.updateFirmwareSize;
        }
        if (appState.lastUpdateCheck > 0) {
            doc["last_check_ago_s"] = (millis() - appState.lastUpdateCheck) / 1000;
        }
        if (appState.updateLastError.length() > 0) {
            doc["last_error"] = appState.updateLastError;
        }
        sendJson(doc);
    });

    // Sofort nachsehen, ohne auf den Stundentakt zu warten
    server.on("/api/update/check", HTTP_POST, []() {
        if (rejectCrossSite()) return;
        if (WiFi.status() != WL_CONNECTED) {
            server.send(503, "application/json",
                        "{\"status\":\"error\",\"message\":\"Keine WLAN-Verbindung\"}");
            return;
        }
        appState.lastUpdateCheck = millis();
        bool ok = checkForUpdate();

        JsonDocument doc;
        doc["status"] = ok ? "success" : "error";
        doc["update_available"] = appState.updateAvailable;
        if (appState.updateAvailable) {
            doc["latest"] = appState.updateVersion;
            doc["release_url"] = appState.updateReleaseUrl;
        }
        if (!ok) {
            doc["message"] = "Backend nicht erreichbar";
        }
        sendJson(doc, ok ? 200 : 502);
    });

    // Neustart in loop(), damit diese Antwort den Browser noch erreicht.
    server.on("/api/update/install", HTTP_POST, []() {
        if (rejectCrossSite()) return;
        if (!appState.updateAvailable) {
            server.send(400, "application/json",
                        "{\"status\":\"error\",\"message\":\"Kein Update vorgemerkt\"}");
            return;
        }
        if (appState.updateInProgress) {
            server.send(409, "application/json",
                        "{\"status\":\"error\",\"message\":\"Update laeuft bereits\"}");
            return;
        }

        String version = appState.updateVersion;
        bool ok = downloadAndInstallUpdate();

        JsonDocument doc;
        doc["status"] = ok ? "success" : "error";
        if (ok) {
            doc["message"] = String(F("Version ")) + version +
                             F(" installiert — das Geraet startet neu");
            doc["restarting"] = true;
        } else {
            doc["message"] = appState.updateLastError.length() > 0
                                 ? appState.updateLastError
                                 : String(F("Update fehlgeschlagen"));
        }
        sendJson(doc, ok ? 200 : 500);
    });

    // Automatische Suche an-/abschalten
    server.on("/api/update/settings", HTTP_POST, []() {
        if (rejectCrossSite()) return;
        if (!server.hasArg("plain")) {
            server.send(400, "application/json",
                        "{\"status\":\"error\",\"message\":\"Kein Body\"}");
            return;
        }
        JsonDocument doc;
        if (parseJsonBody(doc)) {
            server.send(400, "application/json",
                        "{\"status\":\"error\",\"message\":\"Ungueltiges JSON\"}");
            return;
        }
        if (doc["check_enabled"].is<bool>()) {
            appState.updateCheckEnabled = doc["check_enabled"].as<bool>();
            appState.settingsNeedSaving = true;
            debug(String(F("Update-Suche: ")) +
                  (appState.updateCheckEnabled ? F("aktiviert") : F("deaktiviert")));
        }
        JsonDocument resp;
        resp["status"] = "success";
        resp["check_enabled"] = appState.updateCheckEnabled;
        sendJson(resp);
    });

    server.on("/api/firmware-version", HTTP_GET, []() {
        JsonDocument doc;
        doc["version"] = getCurrentFirmwareVersion();
        sendJson(doc);
    });
}

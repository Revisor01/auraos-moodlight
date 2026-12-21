// Interne Schnittstelle zwischen web_server.cpp und den Routen-Dateien web_routes_*.cpp.
#pragma once

#include "web_server.h"
#include <ArduinoJson.h>

// Sendet doc als JSON über einen Puffer aus dem Pool statt über einen Heap-String.
void sendJson(const JsonDocument &doc, int code = 200);

// Liest den Anfrage-Body als JSON; an einer Stelle, damit der Parser nur einmal im Flash liegt.
DeserializationError parseJsonBody(JsonDocument &doc);

// Schutz gegen Anfragen fremder Webseiten
bool isCrossSite();
bool rejectCrossSite();

// Routen je Thema, aufgerufen aus setupWebServer()
void registerSystemRoutes();
void registerSettingsRoutes();
void registerLightRoutes();
void registerUpdateRoutes();

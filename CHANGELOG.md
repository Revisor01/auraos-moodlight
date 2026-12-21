# Changelog

Alle nennenswerten Änderungen an diesem Projekt werden hier dokumentiert.

Das Format orientiert sich an [Keep a Changelog 1.1.0](https://keepachangelog.com/de/1.1.0/),
die Versionierung folgt [Semantic Versioning 2.0.0](https://semver.org/lang/de/).

> **Hinweis zur Nummerierung:** Die Git-Tags `v1.0`–`v9.0` (25.–27. März 2026) sind
> *Planungs-Meilensteine* aus dem GSD-Workflow und **keine** Firmware-Versionen.
> Die Firmware-Versionen (`MOODLIGHT_VERSION` in `firmware/src/config.h`) laufen in
> einem eigenen Nummernkreis `9.x`. Ab v9.12 sind die Tags `v9.12`, `v9.13`, `v9.14`
> Firmware-Releases — die Meilenstein-Tags werden nicht fortgeführt.

## [Unreleased]

### Hinzugefügt
- Debug-Dokumentation für zwei abgeschlossene Diagnosen: spontane ESP32-Neustarts
  (`isRestartRecommended()` prüft Fragmentierung ohne geladene Uptime aus NVS) und
  rhythmisches LED-Pulsieren (`isPulsing` wurde beim Sentiment-Abruf gesetzt)
- Codebase-Analyse-Dokumente unter `.planning/codebase/` (Architektur, Konventionen,
  Struktur, Stack, Integrationen, Testing, Concerns)
- CHANGELOG.md (dieses Dokument), rückwirkend aus der Git-History rekonstruiert
- Release-Workflow `.github/workflows/release-firmware.yml`: Ein Tag-Push (`v9.15`)
  baut Firmware und UI in der CI und hängt beide ans GitHub-Release, mit dem
  passenden CHANGELOG-Abschnitt als Release-Notes. Prüft Tag gegen
  `MOODLIGHT_VERSION`, das UI-Archiv auf Vollständigkeit und das Binary auf das
  ESP32-Magic-Byte
- Tags und GitHub-Releases für v9.2 sowie v9.5–v9.11 und v9.13 rückwirkend nachgezogen
  (bestanden nur für v9.12 und v9.14)

### Geändert
- Auf dem Handy liegen die Seiten der Lampe hinter einem Menüknopf oben rechts, und der Einstellungsbereich wird über ein Auswahlfeld gewählt statt über eine seitlich wischbare Leiste.
- Auf dem Handy stehen Formularfelder und Knöpfe untereinander und nichts läuft mehr über den Bildschirmrand.
- Die Verwaltung des Analyse-Backends hat am Handy ein Menü hinter einem Knopf oben
  rechts statt einer quer scrollenden Leiste; die Kopfzeile bleibt beim Scrollen stehen.
- Feeds und Trends erscheinen am Handy als Liste statt als breite Tabelle.
- Die Projektseite ist jetzt unter moodlicht.de erreichbar; die bisherige Adresse leitet dorthin weiter.
- Die Projektseite kommt ohne lila Akzente, Farbnebel und Farbverläufe aus: Farbe zeigt nur noch, was die Lampe gerade leuchtet, und die Stimmungsskalen bestehen aus fünf getrennten Stufen.
- Einstellungen und Übersicht melden Speichern, Testen und Suchen direkt am Knopf
  statt in Browser-Fenstern. Neustart, Zurücksetzen und Updates werden mit einem
  zweiten Klick bestätigt; nach dem Neustart lädt die Seite nach sichtbarem Countdown neu.
- Die alte Adresse der Feed-Verwaltung führt jetzt direkt zum Feed-Bereich im
  Dashboard; die doppelte Einzelseite entfällt.
- Die Weboberfläche der Lampe ist neu gestaltet: ruhige Flächen in Hell und Dunkel,
  die einzige Farbe ist die, die die Lampe gerade zeigt. Die Wochenskala besteht aus
  fünf getrennten Farbstufen, die Statistik hat ein großes Verlaufsdiagramm.
- Die Einrichtungsseite lädt keine Schriften und Icons mehr aus dem Internet und
  funktioniert damit auch im Einrichtungs-WLAN der Lampe vollständig; Zoomen am
  Handy ist wieder möglich.
- Anmeldung, Dashboard und Feed-Verwaltung des Analyse-Backends sind neu gestaltet:
  ruhige Flächen in Hell und Dunkel, die aktuelle Lage als großer Wert mit
  Wochenskala, Bereiche direkt über die Navigation erreichbar.
- Neue Lizenz: GNU AGPL v3.0 statt MIT: Wer die Software verändert und anderen bereitstellt, auch als Webdienst, legt seine Änderungen offen. Eine kommerzielle Lizenz gibt es auf Anfrage.
- Meilenstein-Audits nach `.planning/milestones/` verschoben
- GSD-Konfiguration: Worktrees deaktiviert (`use_worktrees: false`)
- README inhaltlich richtiggestellt: nannte OpenAI GPT-4o-mini statt Anthropic
  Claude Haiku, Version v9.0, Python 3.11, `OPENAI_API_KEY`, die entfernte
  Diagnose-Seite und HA-Entitäten, die es so nie gab. Ergänzt: tatsächlicher
  Deploy-Weg über GHCR und Portainer-Webhook, OTA-Installation über den Update-Tab
- Projektseite: die zwölf Screenshots zeigten die UI vor dem Redesign in v9.13 und
  bewarben die entfernte Diagnose-Seite. Ersetzt durch vier aktuelle Aufnahmen vom
  Gerät unter Firmware v9.14 (MAC-Adresse maskiert)
- Projektseite: neuer Hero mit Taschenlampen-Effekt — die Seite startet dunkel,
  der Mauszeiger führt einen Lichtkegel über „Mood der Welt. Mut im Raum.", und
  nur im Licht erscheinen MOOD und MUT in der aktuellen Sentiment-Farbe. Das ist
  die Aussage der Lampe als Interaktion: man sieht die Lage erst, wenn man
  hinschaut
- Hero-CSS neu geschrieben statt weiter ergänzt (1421 → 982 Zeilen, keine
  `!important`-Flags mehr). Die alte Technik (`background-clip: text`) versagte in
  Firefox lautlos und ließ die Schrift grau; zwei deckungsgleiche Textebenen in
  derselben Grid-Zelle, die obere per `mask-image` auf den Lichtkegel begrenzt,
  funktionieren in Chrome und Firefox gleichermaßen. Geprüft bei 1440/1280/1024/
  768/390 px Breite, mit Rückfallebenen für Touch, `prefers-reduced-motion` und
  fehlendes `mask-image`
- Claim heißt „Die Welt ist besser, als die Nachrichten glauben machen" statt
  „öfter hell" — im Hero und im `<title>`. „Hell" war eine Lichtmetapher, gemessen
  wird aber Stimmung. Die Meta-Description behält „hell", dort geht es wörtlich um
  die Farbe der Lampe

### Behoben
- Wer einen Einstellungsbereich direkt aufruft oder die Seite neu lädt, sieht jetzt dessen gespeicherte Werte statt leerer Felder, etwa bei Hardware.
- Lange Schlagzeilen, Feed-Adressen und Firmware-Hinweise brechen in der Verwaltung
  am Handy um, statt die Seite seitlich verschiebbar zu machen.
- Kann die Verwaltung Feeds, Schlagzeilen oder Einstellungen nicht laden, sagt sie
  das, statt eine leere Liste zu zeigen.

### Entfernt
- `releases/v9.2/AuraOS-9.2.tgz` und `releases/v9.12/RELEASE-NOTES.md` aus dem
  Tracking — `releases/` steht in der .gitignore, die Binaries hängen an den
  GitHub-Releases, die Release-Notes sind in diesen CHANGELOG übernommen

### Sicherheit
- GitHub Vulnerability-Alerts, Dependabot Security Updates und CodeQL Default Setup
  für das Repository aktiviert
- Backend-Abhängigkeiten aktualisiert: Flask 3.1.0 → 3.1.3 (fehlender `Vary: Cookie`-
  Header, Fallback-Key statt aktuellem Signing-Key) und anthropic 0.86.0 → 0.87.0
  (Race Condition in der Pfadvalidierung des Memory Tools, unsichere Standard-
  Dateirechte im lokalen Filesystem-Memory-Tool)
- SSRF-Guard bei der Feed-Validierung greift jetzt auch für Redirects: Der Check lief
  nur gegen die Start-URL, `allow_redirects=True` erlaubte einem zugelassenen Host per
  302 die Umleitung auf `127.0.0.1` oder `169.254.169.254`. Redirects werden nun manuell
  verfolgt und jeder Hop erneut geprüft (max. 5 Weiterleitungen)
- `set_setting()` loggte jeden Wert im Klartext — darunter `anthropic_api_key` und
  `admin_password_hash`. Sensible Keys werden jetzt maskiert (nur Länge im Log)
- Sechs Endpoints gaben `str(e)` an den Client zurück und konnten dabei Interna aus
  psycopg2-Fehlern preisgeben (Hostnamen, Ports, Tabellennamen). Sie antworten jetzt
  mit „Interner Serverfehler"; der volle Trace bleibt im Log
- Subresource Integrity für die CDN-Skripte in `docs/index.html` und
  `firmware/data/mood.html` — ein kompromittiertes CDN kann keinen fremden Code mehr
  ausliefern. Der ungenutzte `chartjs-adapter-moment` wurde entfernt

### Sonstiges
- README, Vorlagen und Hinweise gibt es nur noch auf Deutsch.
## [9.26] – 2026-12-21

### Hinzugefügt
- Der Admin-Bereich zeigt bei jeder gespiegelten Firmware, ob sie signiert ist.
- Der Statusendpunkt der Stimmungs-API meldet einen Fehler, wenn seit drei
  Aktualisierungen keine neue Analyse gespeichert wurde; der Server erkennt
  eine stehengebliebene Analyse damit selbst.
- Der Statusendpunkt nennt Zeitpunkt und Grund der letzten gescheiterten Analyse,
  etwa aufgebrauchtes Guthaben, abgelehnten Schlüssel oder fehlende Verbindung.

### Geändert
- Die Schlagzeilen bewertet jetzt die aktuelle Generation von Claude Haiku. In den
  ersten Tagen kann die Lampe etwas negativer anzeigen, bis die Wochenwerte nachgezogen haben

### Behoben
- Ungültige Zeiträume oder Mengen bei der Abfrage des Stimmungsverlaufs führen zu einer verständlichen Fehlermeldung statt zu einem Serverfehler; zu große Zeiträume werden auf zehn Jahre begrenzt.
- Zu jeder Lampe wird jetzt ihre eigene Netzadresse gespeichert, nicht mehr bei allen dieselbe Adresse des Servers.
- Bleibt die Stimmungsanalyse stehen, liefert der Server Lampe und Firmware-Updates
  trotzdem weiter aus; bisher war dann die ganze Schnittstelle nicht erreichbar.
- Scheitert eine Analyse an einer vorübergehenden Störung, versucht der Server es
  nach fünf Minuten erneut statt erst zur nächsten regulären Aktualisierung.
- Liefert die Bewertung eine Schlagzeile doppelt und eine andere gar nicht, wird
  die Analyse verworfen, statt die fehlende Schlagzeile still als neutral zu zählen.
- Erreicht die Lampe den Stimmungsdienst nicht, versucht sie es nach einer, zwei und dann alle fünf Minuten erneut statt erst nach einer halben Stunde.
- Fällt der Stimmungsdienst aus, behält die Lampe ihre letzte Farbe, statt nach einer Stunde auf Neutral zu wechseln, als wäre die Lage neutral; den Ausfall zeigt das Status-Licht, und Home Assistant meldet die relative Stufe als unbekannt.
- Ohne Farbstufe vom Stimmungsdienst ordnet die Lampe den Wert nach denselben Grenzen ein wie der Dienst; ein Wert zwischen 0,20 und 0,30 gilt jetzt als „positiv“, nicht als „sehr positiv“.

### Sicherheit
- Die Lampe installiert über das Online-Update nur noch Firmware, die vom Projekt signiert ist. Der Upload von Hand über die Einstellungen bleibt als Rettungsweg ohne Signatur möglich.
- Findet die eingerichtete Lampe nach dem Einschalten ihr WLAN nicht, etwa weil der Router nach einem Stromausfall noch startet, öffnet sie nicht mehr sofort ihr offenes Einrichtungsnetz, sondern versucht es weiter und öffnet es erst nach 15 Minuten ohne jede Verbindung.
- Die Lampe nimmt Befehle wie Neustart, Werksreset, Farbwechsel oder Firmware-Upload nicht mehr von fremden Webseiten an, die im Browser eines Geräts im selben Netz geöffnet sind; die eigene Oberfläche, curl und Automationen funktionieren weiter.
- Die Anmeldung im Dashboard gilt nur noch über eine verschlüsselte Verbindung. Wer das Dashboard über http öffnet, muss auf https wechseln.
- Die Sperre nach falschen Passwörtern im Dashboard gilt jetzt je Absender. Bisher sperrten fünf Fehlversuche von irgendwem die Anmeldung für alle.
- Die Schlagzeilen-Analyse auf Abruf startet nur noch mit Anmeldung im Dashboard. Bisher konnte jeder sie ohne Anmeldung auslösen und damit Kosten bei der KI-Analyse verursachen; die Lampe ist nicht betroffen.
- Präparierte Links aus fremden Nachrichtenquellen können im Dashboard keinen Code mehr ausführen; Links, die nicht auf eine Webseite zeigen, erscheinen nur noch als Text.
- Das Dashboard führt nur noch Skripte aus, die der Dienst selbst ausliefert, und lässt sich nicht mehr in fremde Seiten einbetten.
- Die Liste der verbundenen Lampen mit Namen, Firmware-Stand und Adresse ist nur noch mit Anmeldung im Dashboard abrufbar; die Lampe selbst ist nicht betroffen.

### Sonstiges
- Der Stimmungsdienst ist intern aufgeräumt; Verhalten und Antworten bleiben gleich.
- Der Sentiment-Dienst läuft auf der aktuellen Python-Fassung; die Tests prüfen dieselbe.
## [9.25] – 2026-10-29

### Behoben
- Ist die Lampe ohne Strom oder ohne WLAN, zeigt Home Assistant sie und alle ihre
  Sensoren als „nicht verfügbar“. Bisher stand dort weiter der letzte Stand, etwa
  „OK“, auch wenn die Lampe seit Tagen aus war

## [9.24] – 2026-10-17

### Hinzugefügt
- Neuer Home-Assistant-Sensor „Weltlage relativ": sagt in Worten, welche Farbstufe
  die Lampe im Auto-Modus zeigt — von „viel schlechter als die Woche" bis „viel
  besser als die Woche". Anders als „Weltlage Kategorie", die die Lage absolut
  einordnet, vergleicht er mit den letzten sieben Tagen und passt damit immer zur
  Lampenfarbe
- Dazu der Sensor „Weltlage Stufe" mit derselben Stufe als Zahl von 0 bis 4, für
  Automationen und den Verlauf
- Solange keine echte Wochenstufe vorliegt — vor dem ersten Abruf, nach einer
  Stunde ohne Verbindung zum Server oder wenn dem Server noch zu wenig Verlauf
  für einen Wochenvergleich vorliegt — melden beide Sensoren „unbekannt" statt
  einer geratenen Stufe

### Geändert
- Die Weltlage wird auch im manuellen Modus abgerufen, damit die Weltlage-Sensoren
  in Home Assistant aktuell bleiben. Die Lampe behält dabei ihre manuelle Farbe;
  ein Fehler beim Abruf lässt das Status-Licht nur im Auto-Modus blinken

### Behoben
- Geänderte Farben aus den Einstellungen erscheinen sofort an der Lampe und in
  Home Assistant, nicht erst beim nächsten Abruf der Weltlage

## [9.23] – 2026-10-17

### Behoben
- Home Assistant zeigte im Auto-Modus die Farbe des manuellen Modus statt der
  Farbe der aktuellen Weltlage — etwa Warmweiß, während die Lampe rot leuchtete.
  Das Licht meldet jetzt immer die Farbe und Helligkeit, die es tatsächlich
  zeigt, auch nach einer neuen Weltlage und nach einem Moduswechsel
- Eine Farbwahl in Home Assistant oder im Dashboard blieb im Auto-Modus
  wirkungslos und wurde erst nach einem Wechsel auf Manuell sichtbar. Wer eine
  Farbe wählt, schaltet die Lampe jetzt auf Manuell und sieht die Farbe sofort —
  auch dann, wenn es dieselbe Farbe ist wie die zuletzt manuell gewählte.
  Helligkeit und Ein/Aus wechseln den Modus weiterhin nicht

### Geändert
- Im Auto-Modus zeigt Home Assistant die feste Auto-Helligkeit (100 %) statt
  des manuellen Werts. Eine im Auto-Modus gesetzte Helligkeit wird für den
  manuellen Modus gemerkt und gilt, sobald man dorthin wechselt

### Sonstiges
- Automatische Tests für die Farb- und Moduslogik

## [9.20] – 2026-08-02

### Behoben
- Der „Installieren"-Knopf im Update-Banner landete auf der Setup-Seite, aber
  nicht im Update-Tab. Die Hash-Auswertung hing in `pageInit()`, das an
  `window.onload` hängt und damit auf alle Ressourcen wartet — auch die Icons
  vom CDN. Sie läuft jetzt eigenständig bei `DOMContentLoaded` und schaltet den
  Tab direkt um, statt einen Klick-Handler zu benutzen, den es zu diesem
  Zeitpunkt noch nicht gibt. Ein `hashchange`-Listener fängt zusätzlich den
  Fall ab, dass die Setup-Seite bereits offen ist

### Geändert
- Fortschrittsanzeige beim Online-Update: Balken mit Prozentwert und benannten
  Phasen („Lade und schreibe Firmware…", „Schließe Update ab…") statt eines
  statischen „Lade Firmware…", das eine Minute lang unverändert stand. Der
  Neustart zählt sichtbar herunter.
  Der Wert ist geschätzt, nicht gemessen: Während das Gerät lädt und in die
  OTA-Partition schreibt, blockiert es und beantwortet keine Statusanfragen.
  Ein gemessener Balken stünde die ganze Zeit auf 0 und spränge dann auf 100.
  Dauert es länger als veranschlagt, bleibt die Anzeige bei 98 % stehen, statt
  einen Abschluss zu behaupten, den das Gerät nicht bestätigt hat

## [9.19] – 2026-08-02

### Hinzugefügt
- Der Update-Tab zeigt, wann zuletzt gesucht wurde („gerade eben", „vor 40
  Minuten"). Ohne diese Angabe sieht man einem stillen Update-Bereich nicht an,
  ob das Gerät stündlich nachfragt oder seit Tagen nichts mehr getan hat — die
  Firmware lieferte den Wert bereits, nur die Anzeige fehlte

### Sonstiges
- Erste Version, die über den Online-Weg installiert wird: 9.18 brachte den
  Update-Checker mit, konnte sich selbst aber noch nicht so beziehen

## [9.18] – 2026-08-02

### Hinzugefügt
- Update-Hinweis auf der Startseite: Steht eine freigegebene Version bereit,
  erscheint über den Karten ein Banner mit Versionsnummer, Link zu den
  Release-Notes und einem Knopf, der direkt in den Update-Tab springt. Bisher
  war der Hinweis nur im Setup zu sehen — dort schaut man nur nach, wenn man
  ohnehin schon etwas ahnt
- `/setup#ui-update` öffnet den Update-Tab direkt; die Tab-Navigation wertet
  jetzt den URL-Hash aus

## [9.17] – 2026-08-01

### Hinzugefügt
- **Automatische Update-Suche.** Das Gerät fragt stündlich beim Backend nach, ob
  eine neuere Firmware freigegeben ist, und meldet sie im Update-Tab. Installiert
  wird ausschließlich auf Klick — ein Update, das sich von selbst einspielt,
  könnte das Licht mitten am Abend neu starten und im Fehlerfall ein Gerät
  zurücklassen, an das niemand mehr herankommt. Die Suche lässt sich abschalten.
- Die Release-Notes zeigt das Gerät nicht selbst an, sondern verlinkt auf die
  GitHub-Release-Seite. Spart RAM auf dem ESP32, und die Notes bleiben
  vollständig lesbar statt nach 200 Zeichen mitten im Satz abzubrechen
- Backend spiegelt die GitHub-Releases (`firmware_mirror.py`): Die Lampe kommt an
  GitHub nicht heran — dort liegt alles hinter HTTPS mit zwei Redirects über
  wechselnde Hosts und signierten URLs von mehreren hundert Zeichen. Jeder
  TLS-Handshake wäre eine Fehlerquelle in genau dem Pfad, der ein defektes Gerät
  retten soll. Das Backend lädt einmal herunter, die Geräte holen per einfachem
  HTTP
- **Freigabe im Admin-Dashboard.** Ein gespiegeltes Release ist zunächst nur
  vorhanden, nicht ausgeliefert: Erst die Freigabe macht es für die Geräte
  sichtbar. So lässt sich eine Version an einem Gerät testen, bevor sie auf alle
  geht — und per Klick wieder zurückziehen
- Der Release-Workflow stößt die Spiegelung nach dem Build automatisch an
  (`continue-on-error`, damit ein nicht erreichbarer Spiegel kein Release kippt)

### Sicherheit
- Vor dem Flashen prüft das Gerät: genug freier Heap (sonst geht der Speicher
  mitten im Schreibvorgang aus), plausible Dateigröße, ESP32-Magic-Byte `0xE9`
  als erstes Byte und vollständiger Empfang. Eine abgebrochene Übertragung wird
  verworfen statt als gültige Firmware durchgewinkt — sonst startet das Gerät
  mit einer halben Firmware neu und kommt nicht wieder
- `/api/firmware/sync` ist über ein Token abgesichert, das mit
  `secrets.compare_digest` verglichen wird; die Antwortzeit verrät damit nicht,
  wie viele Zeichen stimmen. Freigabe und Versionsliste erfordern Admin-Login
- Versionsangaben werden gegen `^\d+\.\d+$` geprüft, bevor daraus Dateipfade
  entstehen — `../../etc/passwd` als Version läuft ins Leere
- Nur die freigegebene Version ist herunterladbar. Ein Gerät, das die alte URL
  noch kennt, kann eine zurückgezogene Version nicht nachladen

### Behoben
- `.env.example` nannte `OPENAI_API_KEY`, obwohl das Backend seit v9.0 Anthropic
  Claude Haiku nutzt; `ADMIN_PASSWORD` und `SECRET_KEY` fehlten ganz

## [9.16] – 2026-08-01

### Behoben
- Die Status-LED blinkte dauerhaft weiter, obwohl längst alles funktionierte.
  Die Rückstellungen hingen an einzelnen Ereignissen und griffen unzuverlässig:
  Der WLAN-Status (blau) wurde nur beim Wechsel getrennt → verbunden gelöscht —
  stand die Verbindung nach einem Neustart sofort, lief das nie. Der API-Status
  (rot) wurde erst beim nächsten erfolgreichen Sentiment-Abruf gelöscht, also
  bis zu 30 Minuten später. Für Nutzende sieht dauerhaftes Blinken nach einem
  Defekt aus. Der Status wird jetzt zustandsbasiert geführt: Wenn WLAN steht und
  die API erreichbar ist, blinkt nichts.

## [9.15] – 2026-08-01

### Behoben
- **Der LED-Ring reagierte auf nichts mehr** — weder auf die Web-Steuerung noch auf
  Home Assistant, zeigte dauerhaft dieselbe Farbe und ließ sich nicht ausschalten.
  Ursache: `Adafruit_NeoPixel pixels;` wurde parameterlos konstruiert und erst
  danach per `setPin()` / `begin()` konfiguriert. Auf dem ESP32 funktioniert das
  nicht — `begin()` ruft intern `setPin()` mit dem gespeicherten Wert `-1` auf und
  verwirft die zuvor gesetzte Pin-Nummer. GPIO 26 wurde nie als Ausgang
  konfiguriert, der Ring bekam nie ein Signal. Die Firmware verhielt sich dabei
  unauffällig: `pixels.show()` lief, kein Fehler, kein Crash.
  Die Instanz wird jetzt in `initPixels()` mit den echten Konstruktorparametern
  erzeugt (`new Adafruit_NeoPixel(numLeds, ledPin, NEO_GRB + NEO_KHZ800)`).
- Nach `initFirstLEDUpdate()` gab nichts den tatsächlichen LED-Zustand aus. Der
  Ring wurde beim Start auf Schwarz gelöscht und blieb dunkel, bis zufällig ein
  Ereignis `updateLEDs()` auslöste — beim 30-Minuten-Poll potenziell eine halbe
  Stunde lang.
- Wurde `pixels.show()` durch `ledSafeToShow` oder `wifiReconnectActive`
  blockiert, war `ledUpdatePending` bereits zurückgesetzt — das Update ging
  verloren. Es wird jetzt erneut versucht.
- `/api/firmware-version` meldete eine veraltete Version: Der Wert wurde aus
  `/firmware-version.txt` im Flash gelesen, die aber nur beim OTA-Update
  geschrieben wird und einen USB-Flash unverändert überlebt. Die UI zeigte
  dadurch 9.14, während `/api/status` korrekt 9.15 auswies. Die Version kommt
  jetzt ausschließlich aus der einkompilierten `SOFTWARE_VERSION`.

## [9.14] – 2026-07-31

### Geändert
- Sentiment-Poll richtet sich am Analyse-Takt des Servers aus: Die Firmware berechnet
  aus dem Analyse-Zeitstempel der API-Antwort die Restzeit bis zur nächsten Analyse
  und pollt zu diesem Zeitpunkt plus 90 s Puffer. Anzeige und LED-Farbe liegen damit
  maximal ~2 Minuten statt bis zu 30 Minuten hinter der aktuellen Analyse.
  Sicherheitsnetze: Mindestabstand 60 s, Obergrenze bleibt das konfigurierte Intervall,
  bei API-Ausfall oder fehlender NTP-Zeit greift das bisherige Verhalten.

### Behoben
- Speichernutzung im Info-Tab als breite Grid-Kachel mit sichtbarem Fortschrittsbalken
- mood.html an die Design-Sprache des Dashboards angeglichen (mood.css, Chart-Farben
  auf die Score-Palette umgestellt), Gesamtverlauf (720 h) als Standard-Ansicht
- Status-Kacheln reflow-frei — kein Layout-Springen mehr im 5-Sekunden-Refresh
- System-Log von der Startseite in den Info-Tab der Einstellungen verschoben

## [9.13] – 2026-07-30

### Hinzugefügt
- Home-Assistant-Sensor `sensor.moodlight_weltlage_perzentil` (0–100 %): zeigt, wo der
  aktuelle Sentiment-Score im 7-Tage-Fenster liegt. Wird bei jedem Sentiment-Update
  publiziert, auch im Fehlerfall (Entität fällt nicht auf `unavailable`).

### Geändert
- UI-Redesign von Startseite und Einstellungen im Look der Weltlage-Ansicht:
  Gradient-Karten, Pill-Tabs, Icon-Kreise, Stat-Kacheln
- Typografie auf Inter + JetBrains Mono umgestellt (nicht-blockierend via CDN,
  System-Fallback im Captive-Portal ohne Internet, 0 Byte Flash-Verbrauch)

### Behoben
- Versionsanzeige im setup.html-Header

## [9.12] – 2026-07-29

Großes Stabilitäts- und Wartungsrelease. Zwei vollständige Code-Review-Runden über
Firmware, Backend und Web-UI mit über 60 umgesetzten Findings. Kern: die Ursache des
seit Monaten beobachteten LED-Pulsierens und der Spontan-Reboots ist gefunden.

### Hinzugefügt
- Perzentil-Visualisierung auf dem Haupt-Dashboard und in mood.html mit Score-Erklärung
- Read-only-Endpoint für den Neustart-Zähler sowie Endpoint zum Zurücksetzen
- Dynamische LED-Farben in der Statistik-Ansicht
- Backend: Redis-Cache (120 s) für History, Trend, Stats und Feed-Trends;
  gunicorn-Healthcheck im Compose, `.dockerignore`

### Geändert
- Statistik-Ladevorgang optimiert, Perzentil-Sektion nach oben verschoben,
  Filter für veraltete Daten entfernt
- Separate Diagnose-Seite entfernt — Inhalte im Update-/Info-Tab von setup.html
- Backend: Feeds werden parallel statt sequenziell geholt (vorher bis zu 15 s pro Feed)
- Backend: Perzentile erst ab 20 echten Messwerten (vorher 3), Kategorie-Logik nur
  noch in Python (DB-Trigger per Migration 002 entfernt)
- Firmware: ~51 KB Flash durch Totcode-Entfernung gespart (CSVBuffer, TaskManager,
  verwaiste Endpoints), ~24 KB RAM durch JSON-Pool-Verkleinerung (16 KB → 4 KB)
- Firmware: Blockaden im `loop()` reduziert (MQTT-Busy-Wait, stündlicher WiFi-Scan,
  `initTime()`-Blocking entfernt), Cache-Header für CSS/JS/Favicon,
  `WiFi.persistent(false)` gegen Flash-Writes bei jedem Reconnect
- UI: ~350 KB CDN-Ballast entfernt (moment.js + Chart.js-Adapter durch native
  Date-Formatierung ersetzt), Status-Polling entschärft (In-Flight-Guard, 5 s statt 2 s)

### Behoben
- Firmware: NeoPixel-Use-after-free — `pixels = Adafruit_NeoPixel(...)` in `setup()`
  erzeugte über den fehlenden Copy-Assignment-Operator einen Zugriff auf freigegebenen
  Speicher; Ursache des rhythmischen LED-Pulsierens und der Heap-Korruption mit Reboots.
  Initialisierung jetzt über `updateType()/updateLength()/setPin()/begin()`
- Firmware: nächtliche Reboot-Schleife — kumulierte NVS-Uptime wurde als aktuelle
  Laufzeit interpretiert, ab 30 Tagen Gesamtlaufzeit empfahl jeder Boot einen Neustart
- Firmware: MQTT sendete alle Initial-States bei jedem Boot doppelt (fehlendes
  `mqttWasConnected`-Flag, `setRetain(true)` auf Command-Entitäten)
- Firmware: MQTT-Passwort wurde beim Speichern durch die Maske `****` überschrieben
- Firmware: Neutral-Fallback greift wirklich (Erfolgs-Flags wurden in Fehlerpfaden
  zurückgesetzt), HA-Kategorie-Sensor aktualisiert wieder
- Firmware: OTA-Härtung — Magic-Byte-Prüfung (0xE9), HTTP 500 bei Fehlern,
  Abbruch-Handling, Platzprüfung vor Upload; Factory-Reset löscht `settings.json`
- Firmware: Eingabevalidierung für `numLeds` (1–64), GPIO-Pins (Flash-Pins gesperrt),
  SSID/Passwort-Längen, Farbwerte, Intervalle
- Backend: API-Ausfälle erzeugten falsche Daten — fehlgeschlagene Anthropic-Aufrufe
  wurden einen Monat lang als Sentiment 0.0 gespeichert (1911 unbrauchbare Messungen,
  verfälschte Perzentil-Schwellen). Fehler überspringen jetzt den Zyklus; Altdaten bereinigt
- Backend: Connection-Pool wird wirklich genutzt (vorher teilten sich alle Threads eine
  Connection mit gemeinsamer Transaktion), Rollback in allen Fehlerpfaden
- Backend: Worker-Robustheit — `reconfigure()` in den ersten 10 s tötete den Worker
  dauerhaft, Intervalländerungen lösten Sofort-Analysen aus; Lock gegen Parallelanalysen
- Backend: Cache-Invalidierung löschte den falschen Key, fehlendes `import requests`
  (`/api/news` war tot), `init.sql` läuft wieder auf frischer DB, timezone-aware Timestamps
- UI: XSS-Reste (WLAN-SSIDs, Settings, Log), Log-Anzeige wieder mehrzeilig,
  History kommt direkt vom Backend (vorher OOM-Risiko beim 720-h-Proxy über den ESP),
  „WLAN zurücksetzen"-Button funktioniert, kein weißer Flash im Dark Mode
- Build: fehlende diagnostics.html aus der tar-Liste entfernt, Geräte-IP korrigiert

### Sicherheit
- Backend: `SECRET_KEY` schlägt beim Start fehl, wenn nicht gesetzt (kein bekannter
  Fallback-Wert mehr), Login-Rate-Limit (5 Versuche / 60 s Sperre)
- Backend: `/api/news`-Kostenvektor gedeckelt (`headlines_per_source` max. 10),
  Open-Redirect im Login geschlossen, SSRF-Guard bei der Feed-Validierung, `SameSite=Lax`
- Backend: `requests` ≥ 2.32.4 (CVE-2024-47081)
- Firmware: `/logs` liefert `text/plain; charset=utf-8` — Stored-XSS-Weg geschlossen

## [9.11] – 2026-03-27

### Hinzugefügt
- Backend-Endpoint `GET /api/moodlight/feeds/trends` und `get_feed_trends()` in der
  Database-Klasse — Sentiment-Trend pro RSS-Feed

### Behoben
- DHT22 nutzt den Pin aus den Einstellungen statt des hardcodierten Standardwerts
  (Pin 17 → 18)

## [9.10] – 2026-03-27

### Geändert
- UI-Redesign aller Seiten: Inline-Styles durch CSS-Klassen ersetzt
  (index.html, setup.html, mood.html, diagnostics.html), Score-Farbklassen statt
  inline berechneter Farben, Dashboard-Karten-Layout

## [9.9] – 2026-03-27

### Hinzugefügt
- Schlagzeilen-Transparenz: Sektion „Analysierte Schlagzeilen" in mood.html mit
  fetch()-Integration
- Vollständiges SPA-Dashboard im Backend mit drei Tabs

## [9.8] – 2026-03-26

### Behoben
- Doppelte Watchdog-Initialisierung entfernt, TWDT nutzt `reconfigure`

## [9.7] – 2026-03-26

### Behoben
- Crash auf bestimmten ESP32-Board-Revisionen durch Konflikt zwischen WiFi- und
  NeoPixel-Event-Group

## [9.6] – 2026-03-26

### Geändert
- Firmware-Modularisierung abgeschlossen: `moodlight.cpp` auf 197 Zeilen reduziert
  (reine Orchestrierung). Logik liegt in `mqtt_handler`, `web_server`, `wifi_manager`,
  `sensor_manager`, `settings_manager`, `led_controller`, `debug`
- Magic Numbers nach `config.h` zentralisiert
- Dead Code und Kommentarreste entfernt

## [9.5] – 2026-03-26

### Hinzugefügt
- One-Click-Update-Workflow im Web-Interface
- `ChunkStream`-Klasse und VERSION.txt im kombinierten TGZ
- Eigene Partitionstabelle

### Geändert
- `build-release.sh` für den Zwei-Datei-Workflow (Firmware .bin + UI .tgz) neu geschrieben

### Behoben
- Versionsanzeige: `/api/firmware-version` liefert JSON
- BSD-tar `--exclude`-Reihenfolge für macOS-Kompatibilität

## [9.2] – 2026-03-26

### Geändert
- `build-release.sh` als Builder für ein kombiniertes TGZ

### Behoben
- `JsonBufferPool.release()`-Fix und RAII-Guard gegen Speicherlecks

## [9.0] – 2026-03-25

### Geändert
- Backend-Integration: lokale Datenverwaltung auf dem ESP32 entfernt, das Gerät ist
  ein dünner Client, der den vorberechneten Score von `analyse.godsapp.de` pollt
- `headlinesPerSource` in der Firmware optional
- Komplette UI-Bereinigung, Import/Export-Funktion entfernt

### Behoben
- MQTT-Callback-Fix, API-URL-Typ

## [1.0] – 2025-07-31

### Hinzugefügt
- Erste Version von AuraOS: ESP32-Moodlight mit Nachrichtenanalyse, NeoPixel-Steuerung,
  DHT-Sensor, Web-Interface, Home-Assistant-Integration via MQTT, Captive Portal
- Backend mit RSS-Feed-Analyse, Statistik-Dashboard und Trend-Ansicht
- Projekt-Homepage mit Live-Statistiken

[Unreleased]: https://github.com/Revisor01/auraos-moodlight/compare/v9.25...HEAD
[9.25]: https://github.com/Revisor01/auraos-moodlight/compare/v9.24...v9.25
[9.24]: https://github.com/Revisor01/auraos-moodlight/compare/v9.23...v9.24
[9.23]: https://github.com/Revisor01/auraos-moodlight/compare/v9.20...v9.23
[9.20]: https://github.com/Revisor01/auraos-moodlight/compare/v9.19...v9.20
[9.19]: https://github.com/Revisor01/auraos-moodlight/compare/v9.18...v9.19
[9.18]: https://github.com/Revisor01/auraos-moodlight/compare/v9.17...v9.18
[9.17]: https://github.com/Revisor01/auraos-moodlight/compare/v9.16...v9.17
[9.16]: https://github.com/Revisor01/auraos-moodlight/compare/v9.15...v9.16
[9.15]: https://github.com/Revisor01/auraos-moodlight/compare/v9.14...v9.15
[9.14]: https://github.com/Revisor01/auraos-moodlight/compare/v9.13...v9.14
[9.13]: https://github.com/Revisor01/auraos-moodlight/compare/v9.12...v9.13
[9.12]: https://github.com/Revisor01/auraos-moodlight/compare/v9.11...v9.12
[9.11]: https://github.com/Revisor01/auraos-moodlight/compare/v9.10...v9.11
[9.10]: https://github.com/Revisor01/auraos-moodlight/compare/v9.9...v9.10
[9.9]: https://github.com/Revisor01/auraos-moodlight/compare/v9.8...v9.9
[9.8]: https://github.com/Revisor01/auraos-moodlight/compare/v9.7...v9.8
[9.7]: https://github.com/Revisor01/auraos-moodlight/compare/v9.6...v9.7
[9.6]: https://github.com/Revisor01/auraos-moodlight/compare/v9.5...v9.6
[9.5]: https://github.com/Revisor01/auraos-moodlight/compare/v9.2...v9.5
[9.2]: https://github.com/Revisor01/auraos-moodlight/compare/v9.0...v9.2
[9.0]: https://github.com/Revisor01/auraos-moodlight/compare/v1.0...v9.0
[1.0]: https://github.com/Revisor01/auraos-moodlight/releases/tag/v1.0

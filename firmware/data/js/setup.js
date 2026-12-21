// Einstellungsseite der Lampe

const DEFAULT_NEWS_API_URL = 'http://analyse.godsapp.de/api/moodlight/current';

let feeds = [];

// Log-Polling nur, solange der Info-Tab sichtbar ist; nutzt refreshLog() aus script.js.
function startLogPolling() {
    if (!document.getElementById('logContent')) return;
    clearInterval(refreshLogInterval);
    refreshLog();
    refreshLogInterval = setInterval(refreshLog, 5000);
}

function stopLogPolling() {
    clearInterval(refreshLogInterval);
    refreshLogInterval = null;
}

function pageInit() {
    document.querySelectorAll('.tab-link').forEach(link => {
        link.addEventListener('click', function(e) {
            e.preventDefault();
            const tabId = this.getAttribute('data-tab');

            document.querySelectorAll('.tab-content').forEach(tab => tab.classList.remove('active'));
            document.getElementById(tabId + '-tab').classList.add('active');
            document.querySelectorAll('.tab-link').forEach(link => {
                link.classList.remove('active');
                link.setAttribute('aria-selected', 'false');
            });
            this.classList.add('active');
            this.setAttribute('aria-selected', 'true');

            // Bei jedem Wechsel stoppen, für 'about' startet es unten neu.
            stopLogPolling();

            if (tabId === 'api') {
                loadApiSettings();
            } else if (tabId === 'colors') {
                loadColorSettings();
            } else if (tabId === 'about') {
                loadSystemInfo();
                loadStorageInfo2();
                startLogPolling();
            } else if (tabId === 'mqtt') {
                loadMqttSettings();
            } else if (tabId === 'hardware') {
                loadHardwareSettings();
            } else if (tabId === 'wifi') {
                loadWifiStatusInfo();
            }
        });
    });

    // Sofort laden, damit die Version im Header erscheint; Standard-Tab ist "wifi".
    loadSystemInfo();

    const activeTab = document.querySelector('.tab-link.active');
    if (activeTab) {
        const tabId = activeTab.getAttribute('data-tab');
        if (tabId === 'about') {
            loadStorageInfo2();
            startLogPolling();
        } else if (tabId === 'wifi') {
            loadWifiStatusInfo();
        }
    }

    // Im Hintergrund kein Log-Polling; danach nur weiter, wenn der Info-Tab aktiv ist.
    document.addEventListener('visibilitychange', function() {
        if (document.hidden) {
            stopLogPolling();
        } else {
            const currentTab = document.querySelector('.tab-link.active');
            if (currentTab && currentTab.getAttribute('data-tab') === 'about') {
                startLogPolling();
            }
        }
    });
}

// #wifi-status-info mit der aktuellen SSID füllen
function loadWifiStatusInfo() {
    const el = document.getElementById('wifi-status-info');
    if (!el) return;

    fetch('/api/settings/all')
        .then(r => r.json())
        .then(data => {
            if (data.wifiConfigured && data.wifiSSID) {
                el.textContent = 'Verbunden mit \u201E' + data.wifiSSID + '\u201C.';
                el.className = 'alert alert-info';
            } else {
                el.textContent = 'Noch kein WLAN eingerichtet.';
                el.className = 'alert alert-warning';
            }
        })
        .catch(err => {
            console.error('Fehler beim Laden des WLAN-Status:', err);
        });
}


// MQTT-Toggle-Event-Handler
document.addEventListener('DOMContentLoaded', function() {
    const mqttToggle = document.getElementById('mqtt-enabled');
    if (mqttToggle) {
        mqttToggle.addEventListener('change', function() {
            toggleMqttSettings(this.checked);
        });
    }
});

function formatFileSize(bytes) {
    if (bytes < 1024) {
        return bytes + ' B';
    } else if (bytes < 1024 * 1024) {
        return (bytes / 1024).toFixed(2) + ' KB';
    } else {
        return (bytes / (1024 * 1024)).toFixed(2) + ' MB';
    }
}

function loadApiSettings() {
    fetch('/api/settings/api')
    .then(r => r.json())
    .then(data => {
        console.log('API-Einstellungen geladen:', data);
        if (data.apiUrl) {
            document.getElementById('api-url').value = data.apiUrl;
        }
        if (data.moodInterval) {
            document.getElementById('mood-interval').value = data.moodInterval;
        }
        if (data.dhtInterval) {
            document.getElementById('dht-interval').value = data.dhtInterval;
        }
        if (data.dhtEnabled !== undefined) {
            document.getElementById('dht-enabled').checked = data.dhtEnabled;
        }
        if (document.getElementById('default-api-url')) {
            document.getElementById('default-api-url').textContent = 'Standard: ' + DEFAULT_NEWS_API_URL;
        }
    })
    .catch(err => {
        console.error('Fehler beim Laden der API-Einstellungen:', err);
    });
}

function loadColorSettings() {
    fetch('/api/settings/colors')
    .then(r => r.json())
    .then(data => {
        console.log('Farbeinstellungen geladen:', data);
        if (data.colors && Array.isArray(data.colors)) {
            const colorSettingsDiv = document.getElementById('color-settings');
            if (colorSettingsDiv) {
                colorSettingsDiv.innerHTML = ''; // Bestehenden Inhalt löschen
                
                data.colors.forEach((color, index) => {
                    const colorName = data.colorNames && data.colorNames[index] ? 
                    data.colorNames[index] : `Farbe ${index+1}`;
                    
                    const colorItem = document.createElement('label');
                    colorItem.className = 'color-item';
                    colorItem.setAttribute('for', `color-${index}`);

                    const colorLabel = document.createElement('span');
                    colorLabel.className = 'color-label';
                    colorLabel.textContent = colorName;

                    const colorInput = document.createElement('input');
                    colorInput.type = 'color';
                    colorInput.id = `color-${index}`;
                    colorInput.className = 'color-input';
                    colorInput.setAttribute('data-index', index);
                    colorInput.value = color;
                    
                    colorItem.appendChild(colorInput);
                    colorItem.appendChild(colorLabel);
                    colorSettingsDiv.appendChild(colorItem);
                });
            }
        }
    })
    .catch(err => {
        console.error('Fehler beim Laden der Farbeinstellungen:', err);
    });
}

function loadStorageInfo2() {
    fetch('/api/storage')
    .then(response => response.json())
    .then(data => {
        // About page storage info
        const storageBar = document.getElementById('storage-progress-bar');
        const storageUsed = document.getElementById('storage-used');
        const storageTotal = document.getElementById('storage-total');
        const storageFree = document.getElementById('storage-free');
        const storagePercent = document.getElementById('storage-percent');

        if (storageBar) {
            storageBar.style.width = data.percentUsed.toFixed(1) + '%';
            storageBar.textContent = data.percentUsed.toFixed(1) + '%';
        }

        if (storageUsed) storageUsed.textContent = formatFileSize(data.used);
        if (storageTotal) storageTotal.textContent = formatFileSize(data.total);
        if (storageFree) storageFree.textContent = formatFileSize(data.free);
        if (storagePercent) storagePercent.textContent = data.percentUsed.toFixed(1);
        
        // Mood dashboard storage info
        const moodStorageBar = document.getElementById('mood-storage-bar');
        const moodRecords = document.getElementById('mood-records');
        const moodStorage = document.getElementById('mood-storage');
        
        if (moodStorageBar) {
            moodStorageBar.style.width = data.percentUsed.toFixed(1) + '%';
            moodStorageBar.textContent = data.percentUsed.toFixed(1) + '%';
        }
        
        if (moodRecords) moodRecords.textContent = data.recordCount.toLocaleString();
        if (moodStorage) moodStorage.textContent = formatFileSize(data.statsSize || 0);
    })
    .catch(error => {
        console.error('Fehler beim Laden der Speicherinformationen:', error);
    });
}

function showAllSettings() {
    fetch('/api/settings/all')
    .then(r => r.json())
    .then(data => {
        console.log('Alle Einstellungen:', data);

        // DOM-API statt innerHTML: Werte stammen aus der Gerätekonfiguration.
        const modalContent = document.createElement('div');
        modalContent.className = 'modal-content';

        const closeBtn = document.createElement('button');
        closeBtn.type = 'button';
        closeBtn.className = 'btn btn-text close-btn';
        closeBtn.textContent = 'Schließen';
        modalContent.appendChild(closeBtn);

        const settingsDisplay = document.createElement('div');
        settingsDisplay.className = 'settings-display';

        const heading = document.createElement('h3');
        heading.textContent = 'Gespeicherte Einstellungen';
        settingsDisplay.appendChild(heading);

        const table = document.createElement('table');
        const headerRow = document.createElement('tr');
        const th1 = document.createElement('th');
        th1.textContent = 'Einstellung';
        const th2 = document.createElement('th');
        th2.textContent = 'Wert';
        headerRow.appendChild(th1);
        headerRow.appendChild(th2);
        table.appendChild(headerRow);

        for (const [key, value] of Object.entries(data)) {
            const row = document.createElement('tr');
            const tdKey = document.createElement('td');
            tdKey.textContent = key;
            const tdValue = document.createElement('td');

            if (Array.isArray(value)) {
                tdValue.textContent = `[Array mit ${value.length} Einträgen]`;
            } else if (typeof value === 'object' && value !== null) {
                tdValue.textContent = '[Objekt]';
            } else {
                tdValue.textContent = value;
            }

            row.appendChild(tdKey);
            row.appendChild(tdValue);
            table.appendChild(row);
        }

        settingsDisplay.appendChild(table);
        modalContent.appendChild(settingsDisplay);

        const modal = document.createElement('div');
        modal.className = 'modal';
        modal.appendChild(modalContent);

        document.body.appendChild(modal);

        // Schließen-Button
        closeBtn.onclick = function() {
            document.body.removeChild(modal);
        };

        // Klick außerhalb schließt das Modal
        modal.onclick = function(event) {
            if (event.target === modal) {
                document.body.removeChild(modal);
            }
        };
    })
    .catch(err => {
        console.error('Fehler beim Laden der Einstellungen:', err);
        alert('Fehler beim Laden: ' + err.message);
    });
}

function loadHardwareSettings() {
    fetch('/api/settings/hardware')
    .then(r => r.json())
    .then(data => {
        console.log('Hardware-Einstellungen geladen:', data);
        if (data.ledPin !== undefined) {
            document.getElementById('led-pin').value = data.ledPin;
        }
        if (data.dhtPin !== undefined) {
            document.getElementById('dht-pin').value = data.dhtPin;
        }
        if (data.numLeds !== undefined) {
            document.getElementById('num-leds').value = data.numLeds;
        }
    })
    .catch(err => {
        console.error('Fehler beim Laden der Hardware-Einstellungen:', err);
    });
}

// Save WiFi Settings
function saveWiFiSettings() {
    const ssid = document.getElementById('wifi-ssid').value.trim();
    const pass = document.getElementById('wifi-pass').value.trim();
    
    if (!ssid) {
        alert('Bitte WLAN-SSID eingeben');
        return;
    }
    
    const data = {
        ssid: ssid,
        pass: pass
    };
    
    fetch('/savewifi', {
        method: 'POST',
        headers: {
            'Content-Type': 'application/json'
        },
        body: JSON.stringify(data)
    })
    .then(response => response.text())
    .then(result => {
        if (result === 'OK') {
            alert('WLAN-Einstellungen erfolgreich gespeichert. Die Lampe startet neu …');
        } else {
            alert('Fehler beim Speichern der WLAN-Einstellungen: ' + result);
        }
    })
    .catch(error => {
        console.error('Error saving WiFi settings:', error);
        alert('Fehler beim Speichern: ' + error.message);
    });
}

// WLAN-Einstellungen zurücksetzen (Button in setup.html)
function resetWiFi() {
    if (!confirm('WLAN-Einstellungen wirklich zurücksetzen? Das Gerät startet danach im Access-Point-Modus neu.')) {
        return;
    }

    fetch('/resetwifi', {
        method: 'POST'
    })
    .then(response => response.text())
    .then(result => {
        if (result === 'OK') {
            alert('WLAN-Einstellungen zurückgesetzt. Die Lampe startet neu …');
        } else {
            alert('Fehler beim Zurücksetzen der WLAN-Einstellungen: ' + result);
        }
    })
    .catch(error => {
        console.error('Error resetting WiFi settings:', error);
        alert('Fehler beim Zurücksetzen: ' + error.message);
    });
}

// Save MQTT Settings
function saveMQTTSettings() {
    const enabled = document.getElementById('mqtt-enabled').checked;
    const server = document.getElementById('mqtt-server').value.trim();
    const user = document.getElementById('mqtt-user').value.trim();
    const pass = document.getElementById('mqtt-pass').value.trim();
    
    if (enabled && !server) {
        alert('Bitte MQTT-Server eingeben');
        return;
    }
    
    const data = {
        enabled: enabled,
        server: server,
        user: user,
        pass: pass
    };
    
    fetch('/savemqtt', {
        method: 'POST',
        headers: {
            'Content-Type': 'application/json'
        },
        body: JSON.stringify(data)
    })
    .then(response => response.text())
    .then(result => {
        if (result === 'OK') {
            alert('MQTT-Einstellungen erfolgreich gespeichert. Die Lampe startet neu …');
        } else {
            alert('Fehler beim Speichern der MQTT-Einstellungen: ' + result);
        }
    })
    .catch(error => {
        console.error('Error saving MQTT settings:', error);
        alert('Fehler beim Speichern: ' + error.message);
    });
}

// Save API Settings
function saveAPISettings() {
    const apiUrl = document.getElementById('api-url').value.trim();
    const moodInterval = parseInt(document.getElementById('mood-interval').value);
    const dhtEnabled = document.getElementById('dht-enabled').checked;
    const dhtInterval = parseInt(document.getElementById('dht-interval').value);

    const data = {
        apiUrl: apiUrl || DEFAULT_NEWS_API_URL,
        moodInterval: moodInterval || 1800,
        dhtEnabled: dhtEnabled,
        dhtInterval: dhtInterval || 300
    };
    
    fetch('/saveapi', {
        method: 'POST',
        headers: {
            'Content-Type': 'application/json'
        },
        body: JSON.stringify(data)
    })
    .then(response => response.text())
    .then(result => {
        if (result === 'OK') {
            alert('API-Einstellungen erfolgreich gespeichert');
        } else if (result === 'Keine Änderungen') {
            alert('Keine Änderungen an den Einstellungen erkannt');
        } else {
            alert('Fehler beim Speichern der API-Einstellungen: ' + result);
        }
    })
    .catch(error => {
        console.error('Error saving API settings:', error);
        alert('Fehler beim Speichern: ' + error.message);
    });
}

// Test API connection
function testAPI() {
    const apiUrl = document.getElementById('api-url').value.trim();

    if (!apiUrl) {
        alert('Bitte API URL eingeben');
        return;
    }

    const spinner = document.getElementById('test-spinner');
    spinner.innerHTML = '<span class="loading"></span>';

    const data = {
        apiUrl: apiUrl
    };
    
    fetch('/testapi', {
        method: 'POST',
        headers: {
            'Content-Type': 'application/json'
        },
        body: JSON.stringify(data)
    })
    .then(response => response.json())
    .then(result => {
        spinner.innerHTML = '';
        
        if (result.success) {
            alert('API-Test erfolgreich! Sentiment: ' + result.sentiment);
        } else {
            alert('API-Test fehlgeschlagen: ' + result.message);
        }
    })
    .catch(error => {
        spinner.innerHTML = '';
        console.error('Error testing API:', error);
        alert('Fehler beim API-Test: ' + error.message);
    });
}

// Save Color Settings
function saveColorSettings() {
    const colorInputs = document.querySelectorAll('.color-input');
    const colors = [];
    
    colorInputs.forEach(input => {
        colors.push(input.value);
    });
    
    const data = {
        colors: colors
    };
    
    fetch('/savecolors', {
        method: 'POST',
        headers: {
            'Content-Type': 'application/json'
        },
        body: JSON.stringify(data)
    })
    .then(response => response.text())
    .then(result => {
        if (result === 'OK') {
            alert('Farbeinstellungen erfolgreich gespeichert');
        } else {
            alert('Fehler beim Speichern der Farbeinstellungen: ' + result);
        }
    })
    .catch(error => {
        console.error('Error saving color settings:', error);
        alert('Fehler beim Speichern: ' + error.message);
    });
}

// Reset to default colors
function resetDefaultColors() {
    const defaultColors = [
        '#FF0000', // sehr negativ (Rot)
        '#FFA500', // negativ (Orange)
        '#1E90FF', // neutral (Blau)
        '#545DF0', // positiv (Indigo/Violett-Blau)
        '#8A2BE2'  // sehr positiv (Violett)
    ];
    
    const colorInputs = document.querySelectorAll('.color-input');
    colorInputs.forEach((input, index) => {
        if (index < defaultColors.length) {
            input.value = defaultColors[index];
        }
    });
    
    alert('Standardfarben wurden wiederhergestellt. Zum Übernehmen „Farben speichern“ wählen.');
}

// Save Hardware Settings
function saveHardwareSettings() {
    const ledPin = parseInt(document.getElementById('led-pin').value);
    const dhtPin = parseInt(document.getElementById('dht-pin').value);
    const numLeds = parseInt(document.getElementById('num-leds').value);
    
    if (isNaN(ledPin) || isNaN(dhtPin) || isNaN(numLeds)) {
        alert('Bitte gültige Werte für alle Felder eingeben');
        return;
    }
    
    const data = {
        ledPin: ledPin,
        dhtPin: dhtPin,
        numLeds: numLeds
    };
    
    fetch('/savehardware', {
        method: 'POST',
        headers: {
            'Content-Type': 'application/json'
        },
        body: JSON.stringify(data)
    })
    .then(response => response.text())
    .then(result => {
        if (result === 'OK') {
            alert('Hardware-Einstellungen erfolgreich gespeichert. Die Lampe startet neu …');
        } else if (result === 'Keine Änderungen') {
            alert('Keine Änderungen an den Hardware-Einstellungen erkannt');
        } else {
            alert('Fehler beim Speichern der Hardware-Einstellungen: ' + result);
        }
    })
    .catch(error => {
        console.error('Error saving hardware settings:', error);
        alert('Fehler beim Speichern: ' + error.message);
    });
}

// Reset all settings
function resetAllSettings() {
    fetch('/factoryreset', {
        method: 'POST'
    })
    .then(response => response.text())
    .then(result => {
        if (result === 'OK') {
            alert('Alle Einstellungen wurden zurückgesetzt. Die Lampe startet neu …');
        } else {
            alert('Fehler beim Zurücksetzen der Einstellungen: ' + result);
        }
    })
    .catch(error => {
        console.error('Error resetting settings:', error);
        alert('Fehler beim Zurücksetzen: ' + error.message);
    });
}

// WiFi scanning
function scanWifi() {
    const spinner = document.getElementById('scan-spinner');
    spinner.innerHTML = '<span class="loading"></span>';
    
    const wifiList = document.getElementById('wifi-list');
    wifiList.innerHTML = '<p class="small">Suche Netze in der Nähe …</p>';
    
    fetch('/wifiscan')
    .then(response => response.json())
    .then(data => {
        spinner.innerHTML = '';
        wifiList.innerHTML = '';
        
        if (data.networks && data.networks.length > 0) {
            data.networks.sort((a, b) => b.rssi - a.rssi);
            
            data.networks.forEach(network => {
                const item = document.createElement('button');
                item.type = 'button';
                item.className = 'wifi-item';
                item.onclick = function() {
                    document.getElementById('wifi-ssid').value = network.ssid;

                    document.querySelectorAll('.wifi-item').forEach(el => {
                        el.classList.remove('wifi-selected');
                    });

                    this.classList.add('wifi-selected');
                };

                const rssiStrength = network.rssi > -60 ? 'Stark' : (network.rssi > -80 ? 'Mittel' : 'Schwach');

                // textContent statt innerHTML: SSIDs in Funkreichweite sind fremde Eingaben.
                const nameDiv = document.createElement('div');
                nameDiv.className = 'wifi-name';
                nameDiv.textContent = network.ssid;

                const signalDiv = document.createElement('div');
                signalDiv.className = 'wifi-signal';
                signalDiv.textContent = `${rssiStrength}, ${network.secure ? 'gesichert' : 'offen'}`;

                item.appendChild(nameDiv);
                item.appendChild(signalDiv);

                wifiList.appendChild(item);
            });
        } else {
            wifiList.innerHTML = '<p class="small">Kein Netz gefunden. Näher an den Router stellen und erneut suchen.</p>';
        }
    })
    .catch(error => {
        spinner.innerHTML = '';
        console.error('Error scanning WiFi:', error);
        wifiList.innerHTML = '';
        const p = document.createElement('p');
        p.className = 'small err-text';
        p.textContent = 'Suche fehlgeschlagen: ' + error.message;
        wifiList.appendChild(p);
    });
}

function loadSystemInfo() {
    fetch('/api/system/info')
    .then(r => r.json())
    .then(data => {
        console.log('Systeminformationen geladen:', data);
        if (data.version) {
            document.getElementById('software-version').textContent = data.version;
            // Der Header-Span fehlt auf manchen Seiten, die setup.js laden.
            const headerVersion = document.getElementById('version');
            if (headerVersion) {
                headerVersion.textContent = data.version;
            }
        }
        if (data.firmwareVersion) {
            document.getElementById('firmware-version').textContent = data.firmwareVersion;
        }
        if (data.chip) {
            document.getElementById('esp-chip').textContent = data.chip;
        }
        if (data.mac) {
            document.getElementById('mac-address').textContent = data.mac;
        }
    })
    .catch(err => {
        console.error('Fehler beim Laden der Systeminformationen:', err);
        // Sonst bliebe „Lädt…“ stehen, wenn das Gerät nicht antwortet.
        const headerVersion = document.getElementById('version');
        if (headerVersion) {
            headerVersion.textContent = '';
        }
    });
}

function loadMqttSettings() {
    fetch('/api/settings/mqtt')
    .then(r => r.json())
    .then(data => {
        console.log('MQTT-Einstellungen geladen:', data);
        if (data.enabled !== undefined) {
            document.getElementById('mqtt-enabled').checked = data.enabled;
            toggleMqttSettings(data.enabled);
        }
        if (data.server) {
            document.getElementById('mqtt-server').value = data.server;
        }
        if (data.user) {
            document.getElementById('mqtt-user').value = data.user;
        }
        // Leer statt "****", sonst überschriebe Speichern das echte Passwort mit der Maske.
        const passField = document.getElementById('mqtt-pass');
        if (passField) {
            passField.value = '';
            if (data.pass) {
                passField.placeholder = '(unverändert)';
            }
        }
    })
    .catch(err => {
        console.error('Fehler beim Laden der MQTT-Einstellungen:', err);
    });
}

function toggleMqttSettings(enabled) {
    const mqttSettings = document.getElementById('mqtt-settings');
    if (mqttSettings) {
        mqttSettings.classList.toggle('hidden', !enabled);
    }
}

// /setup#ui-update öffnet den Update-Tab; DOMContentLoaded, weil onload auf CDN-Icons wartet.
function applyTabFromHash() {
    const hash = (window.location.hash || '').replace('#', '');
    if (!hash) return;

    const target = document.querySelector('.tab-link[data-tab="' + hash + '"]');
    if (!target) return;

    // Direkt umschalten, der Klick-Handler entsteht erst in pageInit().
    document.querySelectorAll('.tab-content').forEach(t => t.classList.remove('active'));
    const pane = document.getElementById(hash + '-tab');
    if (pane) pane.classList.add('active');
    document.querySelectorAll('.tab-link').forEach(l => l.classList.remove('active'));
    target.classList.add('active');
}

if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', applyTabFromHash);
} else {
    applyTabFromHash();
}

// Auch bei schon offener Seite dem Hash folgen (zweiter Klick aufs Banner).
window.addEventListener('hashchange', applyTabFromHash);

// ===== Update =====

function checkUpdateReady() {
    var hasUi = document.getElementById('ui-file').files.length > 0;
    var hasFw = document.getElementById('fw-file').files.length > 0;
    document.getElementById('update-btn').disabled = !(hasUi && hasFw);
}

function startFullUpdate() {
    if (!confirm('Update starten? Zuerst UI, dann Firmware. Gerät startet danach neu.')) return;

    var uiFile = document.getElementById('ui-file').files[0];
    var fwFile = document.getElementById('fw-file').files[0];
    var btn = document.getElementById('update-btn');
    var progress = document.getElementById('update-progress');
    var step = document.getElementById('update-step');
    var bar = document.getElementById('update-bar');
    var status = document.getElementById('update-status');

    btn.disabled = true;
    progress.style.display = 'block';

    // Schritt 1/2: UI Upload
    step.textContent = 'Schritt 1 von 2: Oberfläche …';
    status.className = 'help';
    status.textContent = 'Lade Oberfläche hoch …';
    bar.style.width = '0%'; bar.textContent = '0%';

    doUpload('/ui-upload', uiFile, 'ui-file', bar, function(ok, msg) {
        if (!ok) {
            step.textContent = 'Fehler bei Schritt 1/2';
            status.textContent = 'UI-Upload fehlgeschlagen: ' + msg;
            status.className = 'help err-text';
            btn.disabled = false;
            return;
        }

        // Schritt 2/2: Firmware Flash
        step.textContent = 'Schritt 2 von 2: Firmware …';
        status.textContent = 'Schreibe Firmware. Die Lampe startet danach von selbst neu.';
        bar.style.width = '0%'; bar.textContent = '0%';

        doUpload('/update', fwFile, 'update', bar, function(fwOk, fwMsg) {
            if (fwOk) {
                step.textContent = 'Update abgeschlossen.';
                bar.style.width = '100%'; bar.textContent = '100%';
                status.textContent = 'Firmware geflasht. Seite lädt in 15 Sekunden neu …';
                status.className = 'help';
                setTimeout(function() { window.location.reload(); }, 15000);
            } else {
                step.textContent = 'Fehler bei Schritt 2/2';
                status.textContent = 'Firmware-Flash fehlgeschlagen: ' + fwMsg;
                status.className = 'help err-text';
                btn.disabled = false;
            }
        });
    });
}

function doUpload(url, file, fieldName, barEl, callback) {
    var xhr = new XMLHttpRequest();
    var fd = new FormData();
    fd.append(fieldName, file, file.name);

    // Nur Erfolg, wenn der Upload vor dem Abbruch 100 % erreicht hatte
    var uploadReached100 = false;
    xhr.upload.addEventListener('progress', function(e) {
        if (e.lengthComputable) {
            var pct = Math.round((e.loaded / e.total) * 100);
            barEl.style.width = pct + '%';
            barEl.textContent = pct + '%';
            if (pct >= 100) { uploadReached100 = true; }
        }
    });
    xhr.addEventListener('load', function() {
        callback(xhr.status === 200, xhr.responseText);
    });
    xhr.addEventListener('error', function() {
        // Abbruch durch Neustart heißt Erfolg, aber nur nach vollständigem Upload
        if (url === '/update' && uploadReached100) { callback(true, 'OK'); }
        else { callback(false, 'Verbindung fehlgeschlagen' + (url === '/update' && !uploadReached100 ? ' (Upload nicht vollständig)' : '')); }
    });
    xhr.addEventListener('timeout', function() {
        if (url === '/update' && uploadReached100) { callback(true, 'OK'); }
        else { callback(false, 'Timeout' + (url === '/update' && !uploadReached100 ? ' (Upload nicht vollständig)' : '')); }
    });
    xhr.timeout = 300000;
    xhr.open('POST', url);
    xhr.send(fd);
}

// Reserve für Firmware ohne /api/update/status
fetch('/api/firmware-version').then(function(r){return r.json();}).then(function(d){
    var el = document.getElementById('online-current-version');
    if (el && el.textContent === '–' && d.version) el.textContent = String(d.version).split(' ')[0];
}).catch(function(){});

// ===== Online-Update =====

function showUpdateResult(text, kind) {
    var box = document.getElementById('update-check-result');
    if (!box) return;
    box.textContent = text;
    box.className = 'alert alert-' + (kind || 'info');
    box.style.display = 'block';
}

// Zeichnet den Update-Bereich aus dem Status des Geraets
function applyUpdateStatus(d) {
    var cur = document.getElementById('online-current-version');
    if (cur) cur.textContent = d.current || '?.?';

    var toggle = document.getElementById('update-check-enabled');
    if (toggle) toggle.checked = !!d.check_enabled;

    // Zeigt, ob die stündliche Suche tatsächlich läuft
    var lastEl = document.getElementById('update-last-check');
    if (lastEl) {
        if (typeof d.last_check_ago_s === 'number') {
            var s = d.last_check_ago_s;
            var text;
            if (s < 90) {
                text = 'gerade eben';
            } else if (s < 5400) {
                text = 'vor ' + Math.round(s / 60) + ' Minuten';
            } else {
                text = 'vor ' + Math.round(s / 3600) + ' Stunden';
            }
            lastEl.textContent = 'Zuletzt gesucht ' + text + '.';
        } else {
            lastEl.textContent = 'Seit dem Neustart noch nicht gesucht.';
        }
    }

    var installBtn = document.getElementById('install-update-btn');
    var notesLink = document.getElementById('release-notes-link');

    if (d.update_available) {
        showUpdateResult('Version ' + d.latest + ' steht bereit.', 'success');
        if (installBtn) installBtn.style.display = '';
        // Notes liegen nicht auf dem Gerät, der Link führt zum Release
        if (notesLink && d.release_url) {
            notesLink.href = d.release_url;
            notesLink.style.display = '';
        }
    } else {
        if (installBtn) installBtn.style.display = 'none';
        if (notesLink) notesLink.style.display = 'none';
    }

    if (d.last_error) {
        showUpdateResult('Letzter Fehler: ' + d.last_error, 'warning');
    }
}

function loadUpdateStatus() {
    fetch('/api/update/status').then(function(r){return r.json();}).then(applyUpdateStatus)
    .catch(function(){ /* Geraet antwortet nicht — Abschnitt bleibt leer */ });
}

function checkForUpdateNow() {
    var btn = document.getElementById('check-update-btn');
    if (btn) { btn.disabled = true; }
    showUpdateResult('Frage beim Backend nach…', 'info');

    fetch('/api/update/check', { method: 'POST' })
    .then(function(r){ return r.json(); })
    .then(function(d){
        if (btn) btn.disabled = false;
        if (d.status !== 'success') {
            showUpdateResult(d.message || 'Prüfung fehlgeschlagen', 'warning');
            return;
        }
        if (d.update_available) {
            loadUpdateStatus();
        } else {
            showUpdateResult('Die installierte Version ist die neueste.', 'info');
        }
    })
    .catch(function(){
        if (btn) btn.disabled = false;
        showUpdateResult('Gerät nicht erreichbar', 'warning');
    });
}

var onlineUpdateTicker = null;

function setOnlineProgress(percent, step, detail) {
    var bar = document.getElementById('online-update-bar');
    if (bar) {
        var p = Math.max(0, Math.min(100, Math.round(percent)));
        bar.style.width = p + '%';
        bar.textContent = p + '%';
    }
    if (step) {
        var s = document.getElementById('online-update-step');
        if (s) s.textContent = step;
    }
    if (detail) {
        var dEl = document.getElementById('online-update-detail');
        if (dEl) dEl.textContent = detail;
    }
}

function stopOnlineTicker() {
    if (onlineUpdateTicker) {
        clearInterval(onlineUpdateTicker);
        onlineUpdateTicker = null;
    }
}

function installOnlineUpdate() {
    if (!confirm('Update jetzt installieren? Das Gerät startet danach neu.')) return;

    document.getElementById('online-update-actions').style.display = 'none';
    document.getElementById('online-update-progress').style.display = 'block';
    showUpdateResult('Update läuft — bitte nicht unterbrechen.', 'info');

    // Geschätzt (~60 s für 1,3 MB), weil das Gerät beim Flashen keine Statusanfragen beantwortet
    var started = Date.now();
    var DOWNLOAD_S = 55;   // Laden + Schreiben
    var FLASH_S = 12;      // Abschluss und Neustart

    setOnlineProgress(2, 'Verbinde mit dem Backend…',
                      'Bitte nicht unterbrechen und das Gerät nicht vom Strom trennen.');

    stopOnlineTicker();
    onlineUpdateTicker = setInterval(function() {
        var elapsed = (Date.now() - started) / 1000;
        if (elapsed < DOWNLOAD_S) {
            // 2 % bis 85 % ueber die Download-Phase
            setOnlineProgress(2 + (elapsed / DOWNLOAD_S) * 83,
                              'Lade und schreibe Firmware…');
        } else if (elapsed < DOWNLOAD_S + FLASH_S) {
            setOnlineProgress(85 + ((elapsed - DOWNLOAD_S) / FLASH_S) * 13,
                              'Schließe Update ab…');
        } else {
            // Bei 98 % stehenbleiben, bis das Gerät bestätigt
            setOnlineProgress(98, 'Fast fertig…');
        }
    }, 500);

    // Großzügig: Download und Flash dauern länger als ein normaler Request
    var ctrl = new AbortController();
    var timer = setTimeout(function(){ ctrl.abort(); }, 180000);

    fetch('/api/update/install', { method: 'POST', signal: ctrl.signal })
    .then(function(r){ return r.json(); })
    .then(function(d){
        clearTimeout(timer);
        stopOnlineTicker();
        if (d.status === 'success') {
            setOnlineProgress(100, 'Fertig — das Gerät startet neu.',
                              'Die Seite lädt sich in etwa 20 Sekunden von selbst neu.');
            showUpdateResult(d.message || 'Update installiert', 'success');
            startRebootCountdown();
        } else {
            document.getElementById('online-update-progress').style.display = 'none';
            document.getElementById('online-update-actions').style.display = '';
            showUpdateResult(d.message || 'Update fehlgeschlagen', 'warning');
        }
    })
    .catch(function(){
        clearTimeout(timer);
        stopOnlineTicker();
        // Abbruch kann ein Neustart sein, daher keine Fehlermeldung
        setOnlineProgress(100, 'Verbindung abgebrochen.',
                          'Falls das Gerät gerade neu startet, ist das normal.');
        startRebootCountdown();
    });
}

// Sichtbarer Countdown statt 20 Sekunden Stillstand
function startRebootCountdown() {
    var left = 20;
    var detail = document.getElementById('online-update-detail');
    var iv = setInterval(function() {
        left--;
        if (detail) {
            detail.textContent = left > 0
                ? 'Gerät startet neu — Seite lädt in ' + left + ' Sekunden…'
                : 'Lade neu…';
        }
        if (left <= 0) {
            clearInterval(iv);
            window.location.href = '/';
        }
    }, 1000);
}

function saveUpdateSettings() {
    var enabled = document.getElementById('update-check-enabled').checked;
    fetch('/api/update/settings', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ check_enabled: enabled })
    })
    .then(function(r){ return r.json(); })
    .then(function(){
        showUpdateResult(enabled
            ? 'Automatische Suche aktiviert.'
            : 'Automatische Suche deaktiviert.', 'info');
    })
    .catch(function(){
        showUpdateResult('Einstellung konnte nicht gespeichert werden', 'warning');
    });
}

loadUpdateStatus();

// Gemeinsame Funktionen für alle Lampenseiten
let refreshStatusInterval;
let refreshLogInterval;

const MOOD_DEFAULT = '#8A94A6';
const LED_NAMES = ['Sehr negativ', 'Negativ', 'Neutral', 'Positiv', 'Sehr positiv'];
const LED_DEFAULT_COLORS = ['#FF0000', '#FFA500', '#1E90FF', '#545DF0', '#8A2BE2'];

// Typografisches Minus, damit negative Werte nicht wie Bindestriche wirken
function fmtNum(v, digits) {
  if (typeof v !== 'number' || isNaN(v)) return '–';
  return v.toFixed(digits).replace('-', '\u2212');
}

// ===== Rückmeldung am Knopf =====

// Eine Meldezeile je Aktionsreihe, damit das Ergebnis dort steht, wo geklickt wurde.
function say(btn, text, kind) {
  const row = btn.closest('.actions') || btn.parentNode;
  let m = row.querySelector('.msg');
  if (!m) {
    m = document.createElement('span');
    m.setAttribute('aria-live', 'polite');
    row.appendChild(m);
  }
  clearTimeout(m._t);
  m.className = 'msg' + (kind ? ' msg-' + kind : '');
  m.setAttribute('role', kind === 'err' ? 'alert' : 'status');
  m.textContent = '';
  if (kind === 'busy') {
    const s = document.createElement('span');
    s.className = 'loading';
    s.setAttribute('aria-hidden', 'true');
    m.appendChild(s);
  }
  m.append(text || '');
  if (kind === 'ok') m._t = setTimeout(() => { m.textContent = ''; }, 5000);
}

// Fehlertexte des Browsers sind englisch und sagen nicht, was zu tun ist.
function errText(e) {
  return e instanceof TypeError || !e || !e.message
    ? 'Lampe nicht erreichbar. Verbindung prüfen und erneut versuchen.'
    : e.message;
}

// „Lädt“ erst nach 300 ms und dann mindestens 500 ms, damit schnelle Antworten nicht flackern.
function act(btn, busyText, work) {
  if (btn.disabled) return;
  btn.disabled = true;
  let shown = 0;
  const t = setTimeout(() => { shown = Date.now(); say(btn, busyText, 'busy'); }, 300);
  const finish = (r) => {
    clearTimeout(t);
    setTimeout(() => {
      btn.disabled = !!r[2];
      say(btn, r[1], r[0]);
      if (r[2]) r[2]();
    }, shown ? Math.max(0, 500 - (Date.now() - shown)) : 0);
  };
  Promise.resolve().then(work).then(finish, (e) => finish(['err', errText(e)]));
}

// Gefährliches erst beim zweiten Klick; ohne Bestätigung nach 4 s zurück in Ruhe.
function sure(btn, question) {
  const reset = (b) => {
    clearTimeout(b._arm);
    if (b.dataset.armed) { b.textContent = b.dataset.label; delete b.dataset.armed; }
  };
  if (btn.dataset.armed) { reset(btn); return true; }
  (btn.closest('.actions') || btn.parentNode).querySelectorAll('[data-armed]').forEach(reset);
  btn.dataset.label = btn.textContent;
  btn.dataset.armed = '1';
  btn.textContent = question;
  say(btn, 'Zum Bestätigen noch einmal klicken.');
  btn._arm = setTimeout(() => { reset(btn); say(btn, ''); }, 4000);
  return false;
}

// Zählt sichtbar herunter und lädt dann neu, solange die Lampe startet.
function reloadIn(btn, secs) {
  const tick = () => {
    say(btn, 'Lampe startet neu, Seite lädt in ' + secs + ' s neu.', 'info');
    if (secs-- <= 0) { location.reload(); return; }
    setTimeout(tick, 1000);
  };
  tick();
}

// Die Antwortseite von /restart leitet nach 10 s weiter; dieselbe Zeit hier sichtbar.
function restartLamp(btn) {
  if (!sure(btn, 'Wirklich neu starten?')) return;
  act(btn, 'Startet neu …', () => fetch('/restart').then((r) => {
    if (!r.ok) throw new Error('Neustart abgelehnt (' + r.status + '). Seite neu laden und erneut versuchen.');
    return ['info', '', () => reloadIn(btn, 10)];
  }));
}

// ===== Hell/Dunkel =====

function isDark() {
  const t = document.documentElement.dataset.theme;
  if (t) return t === 'dark';
  return window.matchMedia && window.matchMedia('(prefers-color-scheme: dark)').matches;
}

function updateThemeButton() {
  const btn = document.getElementById('theme-btn');
  if (btn) btn.textContent = isDark() ? 'Hell' : 'Dunkel';
}

function toggleDarkMode() {
  const dark = !isDark();
  document.documentElement.dataset.theme = dark ? 'dark' : 'light';
  localStorage.setItem('darkMode', dark);
  updateThemeButton();
  window.dispatchEvent(new Event('themechange'));
}

// ===== Menü am Handy =====

function initMenu() {
  const btn = document.querySelector('.menu-btn');
  const nav = document.getElementById('site-nav');
  if (!btn || !nav) return;
  const isOpen = () => btn.getAttribute('aria-expanded') === 'true';
  const set = (open, refocus) => {
    btn.setAttribute('aria-expanded', open ? 'true' : 'false');
    nav.toggleAttribute('data-open', open);
    if (!open && refocus) btn.focus();
  };
  btn.addEventListener('click', () => set(!isOpen()));
  nav.addEventListener('click', (e) => { if (e.target.closest('a')) set(false); });
  document.addEventListener('keydown', (e) => { if (e.key === 'Escape' && isOpen()) set(false, true); });
  document.addEventListener('click', (e) => {
    if (isOpen() && !nav.contains(e.target) && !btn.contains(e.target)) set(false);
  });
  nav.addEventListener('focusout', (e) => {
    if (isOpen() && e.relatedTarget && !nav.contains(e.relatedTarget) && e.relatedTarget !== btn) set(false);
  });
}

if (document.readyState === 'loading') {
  document.addEventListener('DOMContentLoaded', initMenu);
} else {
  initMenu();
}

// ===== Lichtpunkt =====

function applyMood(data) {
  if (!data) return;
  const root = document.documentElement;
  const on = !!data.lightOn;
  root.dataset.light = on ? 'on' : 'off';
  if (on && data.ledColor) {
    root.style.setProperty('--mood', data.ledColor);
    localStorage.setItem('moodColor', data.ledColor);
  }
  const v = document.getElementById('version');
  if (v && data.version && !v.textContent) v.textContent = String(data.version).split(' ')[0];
}

// ===== Log =====

function refreshLog() {
  fetch('/logs')
    .then(r => r.text())
    .then(data => {
      const log = document.getElementById('logContent');
      if (log) {
        // textContent statt innerHTML: Log-Zeilen können beliebige Zeichen enthalten.
        log.textContent = data;
        log.scrollTop = log.scrollHeight;
      }
    })
    .catch(err => console.error('Log error:', err));
}

// Verhindert, dass ein langsamer Request die UI mit veralteten Daten überschreibt.
let refreshStatusInFlight = false;

// Zeigt nur den Stand des letzten stündlichen Polls der Firmware, sucht selbst nicht.
function refreshUpdateBanner() {
  const banner = document.getElementById('update-banner');
  if (!banner) return;

  fetch('/api/update/status')
    .then(r => r.json())
    .then(data => {
      if (!data.update_available) {
        banner.style.display = 'none';
        return;
      }
      const vEl = document.getElementById('update-banner-version');
      const cEl = document.getElementById('update-banner-current');
      if (vEl) vEl.textContent = data.latest || '?';
      if (cEl) cEl.textContent = data.current || '?';

      // Release-Notes liegen nicht auf dem Gerät, der Link führt zum Release
      const notes = document.getElementById('update-banner-notes');
      if (notes) {
        if (data.release_url) {
          notes.href = data.release_url;
          notes.style.display = '';
        } else {
          notes.style.display = 'none';
        }
      }
      banner.style.display = 'flex';
    })
    .catch(() => {
      // Ältere Firmware kennt /api/update/status nicht; dann bleibt der Hinweis aus.
      banner.style.display = 'none';
    });
}

function refreshStatus() {
  if (refreshStatusInFlight) return;
  refreshStatusInFlight = true;

  fetch('/api/status')
    .then(r => r.json())
    .then(data => {
      applyMood(data);
      updateStats(data);
      updateMood(data);
      updatePercentile(data);
      updateSwitches(data);
    })
    .catch(err => {
      console.error('Status error:', err);
      const cls = document.getElementById('mood-class');
      if (cls && document.getElementById('mood-value').textContent === '–') {
        cls.textContent = 'Lampe antwortet nicht';
      }
    })
    .finally(() => { refreshStatusInFlight = false; });
}

function refreshSentiment() {
  const btn = document.getElementById('refresh-btn');
  // Eigener Span, damit nur die Beschriftung wechselt.
  const label = document.getElementById('refresh-btn-label');
  if (btn) btn.disabled = true;
  if (label) label.textContent = 'Ruft ab …';

  function resetButton() {
    if (btn) btn.disabled = false;
    if (label) label.textContent = 'Jetzt abrufen';
  }

  fetch('/refresh')
    .then(response => {
      if (!response.ok) throw new Error('Network response was not ok');
      return response.text();
    })
    .then(() => {
      // Mehrfach nachpollen, weil der Abruf auf dem Gerät unterschiedlich lange dauert.
      let pollCount = 0;
      const maxPolls = 3;
      const poll = () => {
        pollCount++;
        refreshStatus();
        if (pollCount < maxPolls) {
          setTimeout(poll, 3000);
        } else {
          resetButton();
        }
      };
      setTimeout(poll, 3000);
    })
    .catch(err => {
      console.error('Refresh error:', err);
      resetButton();
    });
}

// ===== Geräteangaben =====

const CONN_TEXT = { Connected: 'Verbunden', Disconnected: 'Getrennt', Disabled: 'Aus' };
const STATUS_LED_TEXT = { 1: 'WLAN verbindet', 2: 'Abruf gestört', 3: 'Update läuft', 4: 'MQTT verbindet', 5: 'Einrichtungsmodus' };

function setText(id, text) {
  const el = document.getElementById(id);
  if (el) el.textContent = text;
  return el;
}

function setConn(id, value) {
  const el = setText(id, CONN_TEXT[value] || value || '–');
  if (el) el.className = value && value !== 'Connected' ? 'err-text' : '';
}

// "0d 2h 59m 5s" in Tage, Stunden, Minuten
function fmtUptime(raw) {
  const m = /(\d+)d\s+(\d+)h\s+(\d+)m/.exec(raw || '');
  if (!m) return raw || '–';
  const d = +m[1], h = +m[2], min = +m[3];
  const parts = [];
  if (d) parts.push(d + (d === 1 ? ' Tag' : ' Tagen'));
  if (h || d) parts.push(h + ' Std.');
  parts.push(min + ' Min.');
  return parts.join(' ');
}

function updateStats(data) {
  if (!data) return;
  setConn('wifi-status', data.wifi);
  setConn('mqtt-status', data.mqtt);
  setText('rssi', data.rssi ? String(data.rssi).replace('-', '\u2212') : '');
  setText('uptime', fmtUptime(data.uptime));
  setText('heap', data.heap || '–');

  const dhtOn = !!data.dhtEnabled;
  ['dht-row-label', 'dht'].forEach(id => {
    const el = document.getElementById(id);
    if (el) el.style.display = dhtOn ? '' : 'none';
  });
  if (dhtOn && data.dht !== undefined) setText('dht', data.dht);

  const led = data.statusLedMode || 0;
  ['status-led-label', 'status-led'].forEach(id => {
    const el = document.getElementById(id);
    if (el) el.style.display = led ? '' : 'none';
  });
  if (led) setText('status-led', STATUS_LED_TEXT[led] || ('Modus ' + led));
}

function capitalizeFirst(text) {
  return text.charAt(0).toUpperCase() + text.slice(1);
}

// Fallback, falls das Backend keine Kategorie im erwarteten Format liefert
function getMoodClass(value) {
  return value >= 0.30 ? 'Sehr positiv' :
         value >= 0.10 ? 'Positiv' :
         value >= -0.20 ? 'Neutral' :
         value >= -0.50 ? 'Negativ' : 'Sehr negativ';
}

function updateMood(data) {
  if (!data || !data.sentiment) return;
  const value = parseFloat(data.sentiment.split(' ')[0]);
  setText('mood-value', fmtNum(value, 2));

  // Kategorie kommt vom Backend ("0.23 (positiv)").
  const m = data.sentiment.match(/\(([^)]+)\)/);
  setText('mood-class', m ? capitalizeFirst(m[1].trim()) : getMoodClass(value));
}

// ===== Wochenskala (Übersicht und Statistik) =====

// d: {score, percentile (0..1), ledIndex, ledColors[5], thresholds{p20..p80,fallback}, historical{min,max,median,count}}
function renderScale(d) {
  const section = document.getElementById('percentile-section');
  if (!section || !d.thresholds || !d.historical) return;
  section.style.display = '';

  const t = d.thresholds, h = d.historical;
  const colors = (d.ledColors && d.ledColors.length === 5) ? d.ledColors : LED_DEFAULT_COLORS;
  const idx = Math.max(0, Math.min(4, d.ledIndex || 0));
  const pct = Math.round((d.percentile || 0) * 100);

  setText('pct-desc', 'Höher als ' + pct + ' % der Werte der letzten 7 Tage. Das ergibt die Lampenstufe \u201E' + LED_NAMES[idx] + '\u201C.');
  setText('pct-min', fmtNum(h.min, 2));
  setText('pct-median', fmtNum(h.median, 2));
  setText('pct-max', fmtNum(h.max, 2));
  if (h.count) {
    setText('pct-count', 'Verglichen mit ' + h.count + ' Werten der letzten 7 Tage, nicht mit der festen Skala von \u22121 bis +1. Die Analyse bewertet Schlagzeilen per KI.');
  }

  const scale = document.getElementById('pct-scale');
  const range = h.max - h.min;
  if (scale) {
    scale.innerHTML = '';
    if (range > 0) {
      const cuts = [h.min, t.p20, t.p40, t.p60, t.p80, h.max].map(v => Math.max(h.min, Math.min(h.max, v)));
      for (let i = 0; i < 5; i++) {
        const seg = document.createElement('span');
        seg.style.flexGrow = String(Math.max(0, cuts[i + 1] - cuts[i]));
        seg.style.background = colors[i];
        scale.appendChild(seg);
      }
      const mark = document.createElement('span');
      mark.className = 'mark';
      mark.style.left = Math.max(0, Math.min(100, (d.score - h.min) / range * 100)) + '%';
      scale.appendChild(mark);
    }
  }

  const fb = document.getElementById('pct-fallback');
  if (fb) fb.style.display = t.fallback ? '' : 'none';

  const steps = document.getElementById('pct-steps');
  if (steps) {
    const ranges = [
      '< ' + fmtNum(t.p20, 2),
      fmtNum(t.p20, 2) + ' bis ' + fmtNum(t.p40, 2),
      fmtNum(t.p40, 2) + ' bis ' + fmtNum(t.p60, 2),
      fmtNum(t.p60, 2) + ' bis ' + fmtNum(t.p80, 2),
      '\u2265 ' + fmtNum(t.p80, 2)
    ];
    steps.innerHTML = '';
    ranges.forEach((r, i) => {
      const li = document.createElement('li');
      if (i === idx) { li.className = 'on'; li.setAttribute('aria-current', 'true'); }
      const sw = document.createElement('i');
      sw.style.background = colors[i];
      li.appendChild(sw);
      li.appendChild(document.createTextNode(LED_NAMES[i]));
      const small = document.createElement('small');
      small.textContent = r;
      li.appendChild(small);
      steps.appendChild(li);
    });
  }
}

function updatePercentile(data) {
  if (data.percentile === undefined) return;
  renderScale({
    score: parseFloat(data.sentiment.split(' ')[0]),
    percentile: data.percentile,
    ledIndex: data.ledIndex,
    ledColors: data.ledColors,
    thresholds: data.thresholds,
    historical: data.historical
  });
}

// ===== Steuerung =====

function showBrightness(v) {
  setText('brightness-val', Math.round(v / 255 * 100) + ' %');
}

function updateSwitches(data) {
  if (!data) return;
  const lightSwitch = document.getElementById('light-switch');
  const modeSwitch = document.getElementById('mode-switch');
  const brightness = document.getElementById('brightness');

  if (lightSwitch) {
    lightSwitch.checked = data.lightOn;
    lightSwitch.disabled = false; // erst nach echtem Zustand vom Gerät aktivieren
  }
  if (modeSwitch) {
    modeSwitch.checked = data.mode === 'Auto';
    modeSwitch.disabled = false;
  }
  // Während des Ziehens überschreibt der Poll den Slider nicht.
  if (!window.brightnessSliderActive && brightness) {
    brightness.value = data.brightness || 255;
    showBrightness(brightness.value);
  }
  const manual = data.mode !== 'Auto' && data.ledColor ? data.ledColor.toLowerCase() : '';
  document.querySelectorAll('.color-swatch').forEach(s => {
    const on = s.dataset.color === manual;
    s.classList.toggle('active', on);
    s.setAttribute('aria-pressed', on);
  });
}

// Bei Netzwerkfehlern trotzdem refreshStatus(), damit die UI den echten Gerätezustand zeigt.
function sendAndRefresh(url, what) {
  fetch(url)
    .then(() => setTimeout(refreshStatus, 300))
    .catch(err => {
      console.error(what + ' error:', err);
      setTimeout(refreshStatus, 300);
    });
}

function toggleLight() { sendAndRefresh('/toggle-light', 'toggleLight'); }
function toggleMode() { sendAndRefresh('/toggle-mode', 'toggleMode'); }
function setColor(color) { sendAndRefresh('/set-color?hex=' + color.replace('#', ''), 'setColor'); }
function setBrightness(value) {
  showBrightness(value);
  sendAndRefresh('/set-brightness?value=' + value, 'setBrightness');
}

const SWATCHES = [
  ['#ffffff', 'Weiß'], ['#e9ecef', 'Hellgrau'], ['#adb5bd', 'Grau'], ['#495057', 'Dunkelgrau'],
  ['#20c997', 'Grün'], ['#0dcaf0', 'Türkis'], ['#6610f2', 'Violett'], ['#e83e3e', 'Rot']
];

window.onload = function() {
  updateThemeButton();
  if (window.matchMedia) {
    window.matchMedia('(prefers-color-scheme: dark)').addEventListener('change', () => {
      if (!document.documentElement.dataset.theme) {
        updateThemeButton();
        window.dispatchEvent(new Event('themechange'));
      }
    });
  }

  const isDashboard = document.getElementById('weltlage') !== null;

  clearInterval(refreshStatusInterval);
  // Log-Polling steuert setup.js je nach aktivem Tab.
  clearInterval(refreshLogInterval);

  if (isDashboard) {
    refreshStatus();
    // Alle 5 s, damit die Lampe nicht unnötig mit Anfragen belastet wird
    refreshStatusInterval = setInterval(refreshStatus, 5000);
    // Seltener als der Status, das Gerät sucht ohnehin nur stündlich.
    refreshUpdateBanner();
    setInterval(refreshUpdateBanner, 300000);
  } else {
    // Auf den übrigen Seiten nur einmal, für Lichtpunkt und Version
    fetch('/api/status').then(r => r.json()).then(applyMood).catch(() => {});
  }

  const grid = document.getElementById('color-grid');
  if (grid) {
    SWATCHES.forEach(([color, name]) => {
      const swatch = document.createElement('button');
      swatch.type = 'button';
      swatch.className = 'color-swatch';
      swatch.style.backgroundColor = color;
      swatch.dataset.color = color;
      swatch.setAttribute('aria-label', name);
      swatch.onclick = function() {
        document.querySelectorAll('.color-swatch').forEach(s => s.classList.remove('active'));
        this.classList.add('active');
        setColor(color);
      };
      grid.appendChild(swatch);
    });
  }

  if (typeof pageInit === 'function') {
    pageInit();
  }
};

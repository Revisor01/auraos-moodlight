// Statistikseite: Verlauf, Einordnung und Schlagzeilen

// Ruhige Vorgaben, bis die konfigurierten LED-Farben der Lampe geladen sind
let MOOD_COLORS = ['#C8453C', '#D9853B', '#8A94A6', '#3F8FC4', '#4C6FD1'];

const BACKEND_BASE = 'https://analyse.godsapp.de/api/moodlight';
const CURRENT_URL = BACKEND_BASE + '/current';
const HEADLINES_URL = BACKEND_BASE + '/headlines?limit=20';

let allData = [];
let filteredData = [];
let hourlyAverages = [];
let weekdayAverages = [];
let dailyAverages = [];
let charts = {};

// Datums-Helfer: alle Charts nutzen category-Achsen, ein Zeit-Adapter ist nicht nötig.

// YYYY-MM-DD (lokale Zeit, kein UTC-Shift)
function formatDateISO(date) {
    const y = date.getFullYear();
    const m = String(date.getMonth() + 1).padStart(2, '0');
    const d = String(date.getDate()).padStart(2, '0');
    return `${y}-${m}-${d}`;
}

// DD.MM
function formatDayMonth(date) {
    const d = String(date.getDate()).padStart(2, '0');
    const m = String(date.getMonth() + 1).padStart(2, '0');
    return `${d}.${m}`;
}

// DD.MM.YYYY
function formatDayMonthYear(date) {
    const d = String(date.getDate()).padStart(2, '0');
    const m = String(date.getMonth() + 1).padStart(2, '0');
    const y = date.getFullYear();
    return `${d}.${m}.${y}`;
}

// HH:mm
function formatTimeHM(date) {
    const h = String(date.getHours()).padStart(2, '0');
    const m = String(date.getMinutes()).padStart(2, '0');
    return `${h}:${m}`;
}

// DD.MM HH:mm
function formatDayMonthTime(date) {
    return `${formatDayMonth(date)} ${formatTimeHM(date)}`;
}

// N Tage zurück, auf Tagesbeginn (00:00:00) gesetzt
function daysAgoStartOfDay(days) {
    const d = new Date();
    d.setDate(d.getDate() - days);
    d.setHours(0, 0, 0, 0);
    return d;
}

// N Stunden zurück (exakte Differenz, kein Tagesbeginn)
function hoursAgo(hours) {
    return new Date(Date.now() - hours * 3600000);
}

// Vergleicht zwei Date-Objekte: ist a zeitlich gleich oder nach b?
function isSameOrAfter(a, b) {
    return a.getTime() >= b.getTime();
}

// Auto-Refresh lädt den gewählten Zeitraum, nicht den 720h-Default.
let currentHours = 720;

document.addEventListener('DOMContentLoaded', function() {
    setupTabs();
    if (typeof Chart !== 'undefined') {
        Chart.defaults.font.family = getComputedStyle(document.body).fontFamily;
        Chart.defaults.font.size = 12;
        Chart.defaults.animation = false;
    }

    // Farben zuerst, damit Diagramme und Skala gleich in den Lampenfarben erscheinen
    loadLedColors().then(function() {
        loadPercentileContext();
        loadData(currentHours).then(function(result) {
            if (result) {
                loadedHoursSet.add(currentHours);
            }
        });
    });
    loadHeadlines();

    // Diagramme lesen Farben beim Zeichnen, darum nach Themenwechsel neu zeichnen
    window.addEventListener('themechange', function() {
        if (allData.length) createAllCharts();
    });

    // Automatisches Neuladen alle 5 Minuten — nutzt den zuletzt gewählten Zeitraum
    setInterval(function() { loadData(currentHours); }, 300000);
});

// Jeder Zeitraum wird beim ersten Wechsel geladen, danach aus dem Cache.
let loadedHoursSet = new Set();

function setupTabs() {
    document.querySelectorAll('.seg button').forEach(tab => {
        tab.addEventListener('click', function() {
            document.querySelectorAll('.seg button').forEach(t => {
                t.classList.remove('active');
                t.setAttribute('aria-selected', 'false');
            });
            this.classList.add('active');
            this.setAttribute('aria-selected', 'true');

            document.querySelectorAll('.tab-content').forEach(content => {
                content.classList.remove('active');
            });

            const tabId = this.getAttribute('data-tab');
            document.getElementById(`${tabId}-tab`).classList.add('active');

            const hours = this.getAttribute('data-hours');
            if (hours) {
                const hoursInt = parseInt(hours);
                currentHours = hoursInt; // fuer Auto-Refresh merken

                if (!loadedHoursSet.has(hoursInt)) {
                    document.getElementById('loading-message').textContent = 'Verlauf wird geladen …';
                    // Erst bei Erfolg als geladen markieren, damit ein Fehlschlag beim nächsten Klick neu lädt.
                    loadData(hoursInt).then(function(result) {
                        if (result) {
                            loadedHoursSet.add(hoursInt);
                        }
                    });
                }
            }

            Object.values(charts).forEach(chart => {
                if (chart && chart.canvas && chart.canvas.offsetParent !== null) {
                    chart.resize();
                }
            });
        });
    });
}

// History direkt vom Backend; CORS erlaubt den Zugriff.
const BACKEND_HISTORY_URL = BACKEND_BASE + '/history';

// Direkt vom Backend, um den ESP32 zu entlasten; bei Fehler über /api/stats des Geräts.
function loadData(hours) {
    hours = hours || 720; // Default: Gesamter Zeitraum (30 Tage)
    currentHours = hours; // für Auto-Refresh merken, welcher Zeitraum zuletzt geladen wurde
    const msg = document.getElementById('loading-message');
    msg.className = 'small';
    msg.textContent = 'Verlauf wird geladen …';

    return fetch(BACKEND_HISTORY_URL + '?hours=' + hours)
    .then(response => {
        if (!response.ok) {
            throw new Error(`HTTP error! status: ${response.status}`);
        }
        return response.json();
    })
    .then(result => handleLoadDataResult(result))
    .catch(error => {
        console.warn('Backend-Direktzugriff fehlgeschlagen, Fallback auf Geräte-API:', error);
        return loadDataFromDeviceFallback(hours);
    });
}

// Fallback: /api/stats des Geräts (geclampt auf 720h, langsamer da Proxy ueber ESP32)
function loadDataFromDeviceFallback(hours) {
    return fetch('/api/stats?hours=' + hours)
    .then(response => {
        if (!response.ok) {
            throw new Error(`HTTP error! status: ${response.status}`);
        }
        return response.text(); // Zuerst als Text abrufen für bessere Fehlerbehandlung
    })
    .then(text => {
        try {
            const result = JSON.parse(text);
            return handleLoadDataResult(result);
        } catch (e) {
            console.error('JSON Parse Error:', e);

            if (text.length > 2000) {
                console.error('Problem um Position 2048:', text.substring(2040, 2060));
            }

            showLoadError('Die Lampe hat unlesbare Daten geliefert. Seite neu laden.');
            throw e;
        }
    })
    .catch(error => {
        console.error('Fehler beim Laden der Daten (auch Fallback fehlgeschlagen):', error);
        showLoadError('Verlauf nicht erreichbar (' + error.message + '). In fünf Minuten wird es erneut versucht.');
        return null;
    });
}

// Backend und Geräte-Fallback liefern dasselbe {count, data:[...]}-Format.
function handleLoadDataResult(result) {
    if (result.error) {
        showLoadError('Der Server meldet: ' + result.error);
        console.error('Server-Fehler:', result.error);
        return null;
    }

    if (result && result.data && Array.isArray(result.data)) {
        processRawData(result.data);

        // Nur erwähnen, wenn der Server gekürzt hat; die Anzahl steht unter dem Diagramm
        let message = '';
        if (result.count && result.count > result.data.length) {
            message = `Gezeigt werden ${result.data.length} von ${result.count} Werten.`;
        }

        document.getElementById('loading-message').textContent = message;
        return result;
    } else {
        showLoadError('Für diesen Zeitraum liegen noch keine Werte vor.');
        return null;
    }
}

function showLoadError(text) {
    const msg = document.getElementById('loading-message');
    msg.textContent = text;
    msg.className = 'small err-text';
}

// Verarbeite die Rohdaten vom Server
function processRawData(data) {
    if (!data || data.length === 0) {
        console.error("Keine Daten zum Verarbeiten");
        return;
    }

    allData = data.map(item => {
        const timestamp = new Date(item.timestamp);
        // Backend sendet sentiment_score, nicht sentiment
        const value = item.sentiment_score !== undefined ? item.sentiment_score : item.sentiment;

        return {
            timestamp: timestamp,
            value: value,
            category: item.category, // Kommt bereits vom Server
            original_index: Math.floor(timestamp.getTime() / 1000) // Unix timestamp für ID
        };
    }).sort((a, b) => a.timestamp - b.timestamp);

    processData();
}

function processData() {
    if (!allData || allData.length === 0) {
        console.error("processData: Keine Daten zum Verarbeiten");
        return;
    }

    filteredData = [...allData];

    calculateStatistics();
    createAllCharts();
}

// Berechne statistische Kennzahlen
function calculateStatistics() {
    const data = filteredData;
    
    if (!data || data.length === 0) {
        resetStatsDisplay();
        clearOrResetCharts();
        return;
    }
    
    const values = data.map(item => item.value);
    const stats = {
        min: Math.min(...values),
        max: Math.max(...values),
        avg: values.reduce((a, b) => a + b, 0) / values.length,
        count: values.length,
        startDate: data[0].timestamp,
        endDate: data[data.length - 1].timestamp
    };
    
    const variance = values.reduce((acc, val) => acc + Math.pow(val - stats.avg, 2), 0) / values.length;
    stats.volatility = Math.sqrt(variance);
    
    const hourlyData = {};
    data.forEach(item => {
        const hour = item.timestamp.getHours();
        if (!hourlyData[hour]) hourlyData[hour] = { sum: 0, count: 0 };
        hourlyData[hour].sum += item.value;
        hourlyData[hour].count += 1;
    });
    
    hourlyAverages = Array.from({ length: 24 }, (_, i) => {
        return hourlyData[i] ? 
            { hour: i, value: hourlyData[i].sum / hourlyData[i].count } : 
            { hour: i, value: null };
    });
    
    const weekdayData = {};
    data.forEach(item => {
        const weekday = item.timestamp.getDay();
        if (!weekdayData[weekday]) weekdayData[weekday] = { sum: 0, count: 0 };
        weekdayData[weekday].sum += item.value;
        weekdayData[weekday].count += 1;
    });
    
    const weekdayNames = ['So', 'Mo', 'Di', 'Mi', 'Do', 'Fr', 'Sa'];
    weekdayAverages = Array.from({ length: 7 }, (_, i) => {
        return weekdayData[i] ? 
            { weekday: weekdayNames[i], value: weekdayData[i].sum / weekdayData[i].count } : 
            { weekday: weekdayNames[i], value: null };
    });
    
    const dailyData = {};
    data.forEach(item => {
        const day = formatDateISO(item.timestamp);
        if (!dailyData[day]) {
            dailyData[day] = { sum: 0, count: 0, date: item.timestamp };
        }
        dailyData[day].sum += item.value;
        dailyData[day].count += 1;
    });

    dailyAverages = Object.keys(dailyData).map(day => ({
        date: dailyData[day].date,
        day: day,
        displayDay: formatDayMonth(dailyData[day].date),
        value: dailyData[day].sum / dailyData[day].count
    })).sort((a, b) => a.date - b.date);
    
    if (dailyAverages.length > 1) {
        const xValues = dailyAverages.map((_, i) => i);
        const yValues = dailyAverages.map(day => day.value);
        const n = xValues.length;
        const sumX = xValues.reduce((a, b) => a + b, 0);
        const sumY = yValues.reduce((a, b) => a + b, 0);
        const sumXY = xValues.reduce((a, b, i) => a + b * yValues[i], 0);
        const sumXX = xValues.reduce((a, b) => a + b * b, 0);
        const denominator = (n * sumXX - sumX * sumX);
        stats.trend = denominator !== 0 ? (n * sumXY - sumX * sumY) / denominator : 0;
    } else {
        stats.trend = 0;
    }
    
    updateStatsDisplay(stats);
    generateSummary(stats);
}

// Statistik-Anzeige aktualisieren
function updateStatsDisplay(stats) {
    document.getElementById('avg-value').textContent = fmtNum(stats.avg, 2);
    document.getElementById('min-value').textContent = fmtNum(stats.min, 2);
    document.getElementById('max-value').textContent = fmtNum(stats.max, 2);
    document.getElementById('count-value').textContent = stats.count.toLocaleString('de-DE');

    const trend = stats.trend > 0.1 ? 'steigend' : stats.trend < -0.1 ? 'fallend' : 'stabil';
    document.getElementById('trend-indicator').textContent = 'Tagesdurchschnitt ' + trend;
}

function resetStatsDisplay() {
    ['avg-value', 'min-value', 'max-value', 'count-value'].forEach(id => {
        document.getElementById(id).textContent = '–';
    });
    document.getElementById('trend-indicator').textContent = '';
}

// Charts löschen oder zurücksetzen
function clearOrResetCharts() {
    Object.keys(charts).forEach(key => {
        if (charts[key] && typeof charts[key].destroy === 'function') charts[key].destroy();
    });
    charts = {};
    const legend = document.getElementById('hourly-legend');
    if (legend) legend.innerHTML = '';
}

// Chart.js löst keine CSS-Variablen auf, daher getComputedStyle für Hell und Dunkel.
function getThemeChartColors() {
    const st = getComputedStyle(document.documentElement);
    const v = name => st.getPropertyValue(name).trim();
    return { textMuted: v('--fg-low'), border: v('--line'), fg: v('--fg'), mid: v('--fg-mid'), surface: v('--surface'), mood: v('--mood') || '#8A94A6' };
}

function tooltipStyle(theme) {
    return { backgroundColor: theme.fg, titleColor: theme.surface, bodyColor: theme.surface, displayColors: false, cornerRadius: 8, padding: 8 };
}

// Als Funktionen, damit jede Neuerstellung die aktuellen Theme-Farben liest.
function getCommonLineChartOptions() {
    const theme = getThemeChartColors();
    return {
        responsive: true,
        maintainAspectRatio: false,
        interaction: { mode: 'index', intersect: false },
        plugins: {
            title: { display: false },
            legend: { display: false },
            tooltip: Object.assign(tooltipStyle(theme), {
                callbacks: { label: context => `Wert: ${fmtNum(context.parsed.y, 2)}` }
            })
        },
        scales: {
            x: {
                ticks: { maxRotation: 0, autoSkip: true, maxTicksLimit: window.innerWidth < 600 ? 4 : 8, color: theme.textMuted },
                grid: { display: false, drawBorder: false }
            },
            y: {
                ticks: { color: theme.textMuted, maxTicksLimit: 5, callback: v => fmtNum(v, 1) },
                grid: { drawBorder: false, color: theme.border },
                suggestedMin: -1,
                suggestedMax: 1
            }
        }
    };
}

function getCommonBarChartOptions() {
    const theme = getThemeChartColors();
    return {
        responsive: true,
        maintainAspectRatio: false,
        plugins: {
            title: { display: false },
            legend: { display: false },
            tooltip: Object.assign(tooltipStyle(theme), {
                callbacks: { label: context => `Durchschnitt: ${fmtNum(context.parsed.y, 2)}` }
            })
        },
        scales: {
            x: {
                ticks: { color: theme.textMuted, maxRotation: 0, autoSkip: true, autoSkipPadding: 8 },
                grid: { display: false, drawBorder: false }
            },
            y: {
                ticks: { color: theme.textMuted, maxTicksLimit: 5, callback: v => fmtNum(v, 1) },
                grid: { drawBorder: false, color: theme.border },
                suggestedMin: -1,
                suggestedMax: 1
            }
        }
    };
}

// Wrapper-Funktionen für Chart-Erstellung
function createAllCharts() {
    createAllTimeChart();
    createWeekChart();
    createDayChart();
    createHourlyChart();
    createWeekdayChart();
    createDistributionChart();
    createTrendChart();
}


// Hilfsfunktion für Chart-Erstellung oder Update
function createOrUpdateChart(chartKey, canvasId, chartType, dataProvider, options) {
    if (charts[chartKey]) {
        charts[chartKey].destroy();
        charts[chartKey] = null;
    }
    
    const ctx = document.getElementById(canvasId)?.getContext('2d');
    if (!ctx) {
        console.error(`Canvas context for ${canvasId} not found.`);
        return;
    }
    
    if (!filteredData || filteredData.length === 0) {
        console.log(`Skipping creation of ${chartKey} due to no data.`);
        return;
    }
    
    const chartData = dataProvider();
    if (!chartData || !chartData.labels || !chartData.datasets) {
        console.warn(`Data provider for ${chartKey} returned invalid data.`);
        return;
    }
    
    try {
        charts[chartKey] = new Chart(ctx, {
            type: chartType,
            data: chartData,
            options: options
        });
    } catch (error) {
        console.error(`Error creating chart ${chartKey}:`, error);
    }
}

function updateChart(chartKey, dataProvider) {
    if (!charts[chartKey]) {
        console.warn(`Attempted to update ${chartKey} chart, but it doesn't exist.`);
        return;
    }
    
    if (!filteredData || filteredData.length === 0) {
        console.log(`Skipping update of ${chartKey} due to no data.`);
        charts[chartKey].data.labels = [];
        charts[chartKey].data.datasets.forEach(ds => ds.data = []);
        charts[chartKey].update();
        return;
    }
    
    const newData = dataProvider();
    if (!newData || !newData.labels || !newData.datasets) {
        console.warn(`Data provider for updating ${chartKey} returned invalid data.`);
        return;
    }
    
    charts[chartKey].data.labels = newData.labels;
    
    newData.datasets.forEach((newDataset, index) => {
        if (charts[chartKey].data.datasets[index]) {
            charts[chartKey].data.datasets[index].data = newDataset.data;
            if (newDataset.backgroundColor) {
                charts[chartKey].data.datasets[index].backgroundColor = newDataset.backgroundColor;
            }
            if (newDataset.borderColor) {
                charts[chartKey].data.datasets[index].borderColor = newDataset.borderColor;
            }
        } else {
            charts[chartKey].data.datasets.push(newDataset);
        }
    });
    
    if (charts[chartKey].data.datasets.length > newData.datasets.length) {
        charts[chartKey].data.datasets.length = newData.datasets.length;
    }
    
    charts[chartKey].update();
}

// Individueller Chart-Code
function createAllTimeChart() {
    createOrUpdateChart('allTime', 'all-chart', 'line', getAllTimeData, getCommonLineChartOptions());
}

function updateAllTimeChart() {
    updateChart('allTime', getAllTimeData);
}

function getAllTimeData() {
    // Schrittfilter statt slice(-500), damit der ganze Zeitraum sichtbar bleibt.
    let chartData = filteredData;
    if (chartData.length > 500) {
        const step = Math.ceil(chartData.length / 500);
        chartData = chartData.filter((_, i) => i % step === 0);
    }
    return {
        labels: chartData.map(d => formatDayMonthTime(d.timestamp)),
        datasets: [{
            label: 'Stimmungswert',
            data: chartData.map(d => d.value),
            borderColor: getThemeChartColors().mood,
            borderWidth: 1.5,
            pointRadius: 0,
            pointHoverRadius: 4,
            tension: 0.2,
            fill: false
        }]
    };
}

function createWeekChart() {
    createOrUpdateChart('week', 'week-chart', 'bar', getWeekData, getCommonBarChartOptions());
}

function updateWeekChart() {
    updateChart('week', getWeekData);
}

function getWeekData() {
    const sevenDaysAgo = daysAgoStartOfDay(7);
    const weekData = dailyAverages.filter(d => isSameOrAfter(d.date, sevenDaysAgo));
    
    return {
        labels: weekData.map(d => d.displayDay),
        datasets: [{
            label: 'Täglicher Durchschnitt',
            data: weekData.map(d => d.value),
            backgroundColor: weekData.map(d => getColorBasedOnValue(d.value)),
            borderRadius: 2,
            maxBarThickness: 48
        }]
    };
}

function createDayChart() {
    createOrUpdateChart('day', 'day-chart', 'line', getDayData, getCommonLineChartOptions());
}

function updateDayChart() {
    updateChart('day', getDayData);
}

function getDayData() {
    const oneDayAgo = hoursAgo(24);
    const dayDataPoints = filteredData.filter(d => isSameOrAfter(d.timestamp, oneDayAgo));
    
    let lastDayDisplayData = dayDataPoints;
    
    if (lastDayDisplayData.length > 300) {
        const step = Math.ceil(lastDayDisplayData.length / 150);
        lastDayDisplayData = lastDayDisplayData.filter((_, i) => i % step === 0);
    }
    
    return {
        labels: lastDayDisplayData.map(d => formatTimeHM(d.timestamp)),
        datasets: [{
            label: 'Stündlicher Wert (letzter Tag)',
            data: lastDayDisplayData.map(d => d.value),
            borderColor: getThemeChartColors().mood,
            borderWidth: 1.5,
            pointRadius: 0,
            pointHoverRadius: 4,
            fill: false,
            tension: 0.2
        }]
    };
}

function createHourlyChart() {
    createOrUpdateChart('hourly', 'hourly-chart', 'bar', getHourlyData, getCommonBarChartOptions());
    createLegend('hourly-legend');
}

function updateHourlyChart() {
    updateChart('hourly', getHourlyData);
}

function getHourlyData() {
    const values = hourlyAverages.map(d => d.value === null ? 0 : d.value);
    
    return {
        labels: hourlyAverages.map(d => `${String(d.hour).padStart(2, '0')}:00`),
        datasets: [{
            label: 'Durchschnittlicher Stimmungswert',
            data: values,
            backgroundColor: values.map(v => getColorBasedOnValue(v)),
            borderRadius: 2
        }]
    };
}

function createWeekdayChart() {
    createOrUpdateChart('weekday', 'weekday-chart', 'bar', getWeekdayData, getCommonBarChartOptions());
    }

function updateWeekdayChart() {
    updateChart('weekday', getWeekdayData);
}

function getWeekdayData() {
    const values = weekdayAverages.map(d => d.value === null ? 0 : d.value);
    
    return {
        labels: weekdayAverages.map(d => d.weekday),
        datasets: [{
            label: 'Durchschnitt nach Wochentag',
            data: values,
            backgroundColor: values.map(v => getColorBasedOnValue(v)),
            borderRadius: 2
        }]
    };
}

function createDistributionChart() {
    createOrUpdateChart('distribution', 'distribution-chart', 'bar', getDistributionData, getDistributionOptions());
}

function updateDistributionChart() {
    updateChart('distribution', getDistributionData);
}

function getDistributionData() {
    const buckets = [
        { range: [-1, -0.7], label: 'Sehr negativ' },
        { range: [-0.7, -0.4], label: 'Negativ' },
        { range: [-0.4, -0.1], label: 'Leicht negativ' },
        { range: [-0.1, 0.1], label: 'Neutral' },
        { range: [0.1, 0.4], label: 'Leicht positiv' },
        { range: [0.4, 0.7], label: 'Positiv' },
        { range: [0.7, 1.1], label: 'Sehr positiv' }
    ];

    const bucketCounts = buckets.map(bucket => ({
        ...bucket,
        count: filteredData.filter(item => item.value >= bucket.range[0] && item.value < bucket.range[1]).length
    }));
    
    return {
        labels: bucketCounts.map(b => b.label),
        datasets: [{
            label: 'Anzahl der Messungen',
            data: bucketCounts.map(b => b.count),
            backgroundColor: getThemeChartColors().textMuted,
            borderRadius: 2,
            maxBarThickness: 16
        }]
    };
}

function getDistributionOptions() {
    const theme = getThemeChartColors();
    return {
        responsive: true,
        maintainAspectRatio: false,
        indexAxis: 'y',
        plugins: {
            title: { display: false },
            legend: { display: false },
            tooltip: Object.assign(tooltipStyle(theme), {
                callbacks: {
                    label: context => `Anzahl: ${context.raw} (${filteredData.length > 0 ? ((context.raw / filteredData.length) * 100).toFixed(1) : 0} %)`
                }
            })
        },
        scales: {
            x: { ticks: { color: theme.textMuted, maxTicksLimit: 5 }, grid: { drawBorder: false, color: theme.border } },
            y: { ticks: { color: theme.textMuted }, grid: { display: false, drawBorder: false } }
        }
    };
}

function createTrendChart() {
    createOrUpdateChart('trend', 'trend-chart', 'line', getTrendData, getCommonLineChartOptions());
}

function updateTrendChart() {
    updateChart('trend', getTrendData);
}

function getTrendData() {
    const trendLine = calculateTrendLine(dailyAverages);
    
    return {
        labels: dailyAverages.map(d => d.displayDay),
        datasets: [
            {
                label: 'Täglicher Durchschnitt',
                data: dailyAverages.map(d => d.value),
                borderColor: getThemeChartColors().mid,
                borderWidth: 1.5,
                pointRadius: 2,
                pointBackgroundColor: getThemeChartColors().mid,
                pointHoverRadius: 4,
                fill: false,
                tension: 0.1
            },
            ...(trendLine.length > 0 ? [{
                label: 'Trend',
                data: trendLine,
                borderColor: getThemeChartColors().textMuted,
                borderWidth: 1,
                borderDash: [4, 4],
                pointRadius: 0,
                fill: false,
                tension: 0
            }] : [])
        ]
    };
}

// Hilfsfunktionen
function calculateTrendLine(data) {
    if (!data || data.length < 2) return [];
    
    const xValues = Array.from({ length: data.length }, (_, i) => i);
    const yValues = data.map(d => d.value);
    const n = xValues.length;
    const sumX = xValues.reduce((a, b) => a + b, 0);
    const sumY = yValues.reduce((a, b) => a + b, 0);
    const sumXY = xValues.reduce((a, b, i) => a + b * yValues[i], 0);
    const sumXX = xValues.reduce((a, b) => a + b * b, 0);
    const denominator = (n * sumXX - sumX * sumX);
    
    if (Math.abs(denominator) < 1e-6) return [];
    
    const slope = (n * sumXY - sumX * sumY) / denominator;
    const intercept = (sumY - slope * sumX) / n;
    
    return xValues.map(x => slope * x + intercept);
}

// Schwellwerte wie scoreClass() im Dashboard der Sentiment-API.
function getColorBasedOnValue(value) {
    if (value >= 0.30) return MOOD_COLORS[4];
    if (value >= 0.10) return MOOD_COLORS[3];
    if (value >= -0.20) return MOOD_COLORS[2];
    if (value >= -0.50) return MOOD_COLORS[1];
    return MOOD_COLORS[0];
}

function createLegend(elementId) {
    const legend = document.getElementById(elementId);
    if (!legend) return;
    legend.innerHTML = '';
    [
        ['Sehr negativ unter \u22120.50', -0.6], ['Negativ bis \u22120.20', -0.3],
        ['Neutral bis 0.10', 0], ['Positiv bis 0.30', 0.1], ['Sehr positiv ab 0.30', 0.3]
    ].forEach(([label, v]) => {
        const item = document.createElement('li');
        item.className = 'legend-item';
        const color = document.createElement('span');
        color.className = 'legend-color';
        color.style.backgroundColor = getColorBasedOnValue(v);
        item.appendChild(color);
        item.appendChild(document.createTextNode(label));
        legend.appendChild(item);
    });
}

// Zusammenfassung der Weltlage generieren
function generateSummary(stats) {
    const summaryElement = document.getElementById('summary-text');
    if (!summaryElement) return;
    
    if (isNaN(stats.avg)) {
        summaryElement.textContent = "Nicht genügend Daten für eine Zusammenfassung vorhanden.";
        return;
    }
    
    let mood;
    const avg = stats.avg;
    
    if (avg > 0.5) mood = "äußerst positiv";
    else if (avg > 0.3) mood = "sehr positiv";
    else if (avg > 0.1) mood = "positiv";
    else if (avg > -0.1) mood = "neutral";
    else if (avg > -0.3) mood = "negativ";
    else if (avg > -0.5) mood = "sehr negativ";
    else mood = "äußerst negativ";
    
    let trend;
    const trendVal = stats.trend;
    
    if (trendVal > 0.1) trend = "deutlich verbessert";
    else if (trendVal > 0.02) trend = "leicht verbessert";
    else if (trendVal < -0.1) trend = "deutlich verschlechtert";
    else if (trendVal < -0.02) trend = "leicht verschlechtert";
    else trend = "relativ stabil geblieben";
    
    let volatility;
    const vol = stats.volatility;
    
    if (vol > 0.3) volatility = "sehr stark schwankend";
    else if (vol > 0.2) volatility = "stark schwankend";
    else if (vol > 0.1) volatility = "mäßig schwankend";
    else volatility = "relativ stabil";
    
    const startDateStr = formatDayMonthYear(stats.startDate);
    const endDateStr = formatDayMonthYear(stats.endDate);
    
    const summary = `
        Basierend auf ${stats.count} Messungen im Zeitraum vom ${startDateStr} bis ${endDateStr}
        ist die allgemeine Stimmung der Weltlage ${mood} mit einem Durchschnittswert von ${fmtNum(stats.avg, 2)}.
        Im Verlauf dieses Zeitraums hat sich die Stimmung ${trend}. Die Stimmungslage ist ${volatility},
        mit Werten zwischen ${fmtNum(stats.min, 2)} und ${fmtNum(stats.max, 2)}.
    `;
    
    summaryElement.textContent = summary.replace(/\s+/g, ' ').trim();
}

// ===== Lampenfarben, Einordnung, Schlagzeilen =====

// Konfigurierte Farben vom Gerät, sonst bleiben die Vorgaben
function loadLedColors() {
    return fetch('/api/settings/colors')
        .then(r => r.ok ? r.json() : null)
        .then(data => {
            if (data && Array.isArray(data.colors) && data.colors.length === 5 &&
                data.colors.every(c => /^#[0-9a-f]{6}$/i.test(c))) {
                MOOD_COLORS = data.colors;
            }
        })
        .catch(() => {});
}

function loadPercentileContext() {
    fetch(CURRENT_URL)
        .then(r => r.ok ? r.json() : null)
        .then(data => {
            if (!data || data.status !== 'success') return;
            const score = parseFloat(data.sentiment);
            document.getElementById('mood-value').textContent = fmtNum(score, 2);
            renderScale({
                score: score,
                percentile: data.percentile,
                ledIndex: data.led_index != null ? data.led_index : 2,
                ledColors: MOOD_COLORS,
                thresholds: data.thresholds,
                historical: data.historical
            });
        })
        .catch(() => {
            // Backend nicht erreichbar, der Abschnitt bleibt ausgeblendet
        });
}

function renderHeadlines(headlines) {
    const container = document.getElementById('headlines-list');
    container.innerHTML = '';
    if (!headlines || headlines.length === 0) {
        container.innerHTML = '<p class="small">Noch keine bewerteten Schlagzeilen.</p>';
        return;
    }
    headlines.forEach(h => {
        // textContent statt innerHTML: Schlagzeilen stammen aus fremden Feeds
        const item = document.createElement('div');
        item.className = 'headline-item';
        const score = document.createElement('span');
        score.className = 'headline-score';
        score.textContent = typeof h.sentiment_score === 'number' ? fmtNum(h.sentiment_score, 2) : '–';
        const text = document.createElement('span');
        text.textContent = h.headline;
        const feed = document.createElement('span');
        feed.className = 'headline-feed';
        feed.textContent = h.feed_name || h.source_name || '';
        item.append(score, text, feed);
        container.appendChild(item);
    });
}

function loadHeadlines() {
    fetch(HEADLINES_URL)
        .then(r => {
            if (!r.ok) throw new Error('HTTP ' + r.status);
            return r.json();
        })
        .then(data => {
            if (data.status === 'success') {
                renderHeadlines(data.headlines);
            } else {
                document.getElementById('headlines-list').innerHTML =
                    '<p class="small err-text">Schlagzeilen konnten nicht geladen werden.</p>';
            }
        })
        .catch(() => {
            document.getElementById('headlines-list').innerHTML =
                '<p class="small err-text">Analyse-Server nicht erreichbar, darum keine Schlagzeilen.</p>';
        });
}

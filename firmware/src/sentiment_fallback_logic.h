#pragma once

// Verhalten bei Ausfall des Stimmungs-Backends, ohne Arduino-Abhängigkeit, damit es nativ testbar ist.

// Gestaffelt statt sofort das volle Intervall: ein einzelner verpasster Abruf soll die Lampe nicht stundenlang festhalten.
inline unsigned long sentimentRetryDelayMs(int consecutiveFailures, unsigned long moodUpdateIntervalMs) {
    if (consecutiveFailures <= 0) return moodUpdateIntervalMs;
    unsigned long delayMs = consecutiveFailures == 1 ? 60000UL
                          : consecutiveFailures == 2 ? 120000UL
                          : 300000UL;
    return (moodUpdateIntervalMs > 0 && delayMs > moodUpdateIntervalMs) ? moodUpdateIntervalMs : delayMs;
}

// Ohne ersten Wert nur der allererste Versuch sofort, sonst ruft loop() bei totem Backend ununterbrochen ab.
inline bool sentimentPollDue(unsigned long elapsedMs, unsigned long effectiveDelayMs,
                             bool initialAnalysisDone, int consecutiveFailures) {
    if (!initialAnalysisDone && consecutiveFailures <= 0) return true;
    return elapsedMs >= effectiveDelayMs;
}

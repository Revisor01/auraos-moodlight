#pragma once

// Verhalten bei Ausfall des Stimmungs-Backends, ohne Arduino-Abhängigkeit, damit es nativ testbar ist.

#include <stdint.h>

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

// uint32_t wie millis() auf dem ESP32, damit der Überlauf nach 49 Tagen auch nativ gleich gerechnet wird.
inline bool sentimentOutageDetected(int consecutiveFailures, int maxFailures,
                                    uint32_t lastSuccessMs, uint32_t nowMs, uint32_t timeoutMs) {
    if (consecutiveFailures >= maxFailures) return true;
    return lastSuccessMs > 0 && (uint32_t)(nowMs - lastSuccessMs) > timeoutMs;
}

// Neutral nur ohne je erhaltenen Wert; sonst sähe ein Ausfall aus wie eine echte neutrale Lage.
inline bool outageShowsNeutral(bool hadRealValue) {
    return !hadRealValue;
}

// Schwellen wie get_sentiment_category() im Backend; float-Literale, damit -0.20f als neutral zählt.
inline int sentimentLedIndexFromScore(float score) {
    if (score >= 0.30f) return 4;
    if (score >= 0.10f) return 3;
    if (score >= -0.20f) return 2;
    if (score >= -0.50f) return 1;
    return 0;
}

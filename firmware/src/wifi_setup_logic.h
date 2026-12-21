#pragma once

// Wann der offene Setup-AP öffnet und wann die Netzdienste starten, ohne Arduino-Abhängigkeit für native Tests.

#include <stdint.h>

// Nach Stromausfall ist der Router oft langsamer als die Lampe; ein sofort offener AP wäre für jeden in Reichweite.
inline bool shouldOpenSetupAp(bool wifiConfigured, bool wifiEverConnected,
                              unsigned long msSinceBoot, unsigned long fallbackMs) {
    if (wifiEverConnected) return false;  // WLAN-Reset im Betrieb: der geplante Neustart öffnet den AP
    if (!wifiConfigured) return true;
    return msSinceBoot >= fallbackMs;
}

// Einmalig starten, und erst nach der Hysterese, sonst stürzt lwIP an verwaisten TCP-Sessions ab.
inline bool shouldStartNetworkServices(bool servicesStarted, bool wifiConnected,
                                       uint32_t connectedSinceMs, uint32_t nowMs,
                                       uint32_t settleMs) {
    if (servicesStarted || !wifiConnected || connectedSinceMs == 0) return false;
    return (uint32_t)(nowMs - connectedSinceMs) >= settleMs;
}

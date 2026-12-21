#pragma once

// Abwehr webseitenübergreifender Anfragen, ohne Arduino-Abhängigkeit, damit sie nativ testbar ist.

#include <stddef.h>
#include <string.h>

namespace request_origin_detail {

inline char lowerAscii(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + ('a' - 'A')) : c; }

inline bool equalsIgnoreCase(const char *a, size_t aLen, const char *b, size_t bLen) {
    if (aLen != bLen) return false;
    for (size_t i = 0; i < aLen; i++) {
        if (lowerAscii(a[i]) != lowerAscii(b[i])) return false;
    }
    return true;
}

inline bool equalsIgnoreCase(const char *a, const char *b) {
    return equalsIgnoreCase(a, strlen(a), b, strlen(b));
}

inline bool startsWithIgnoreCase(const char *s, const char *prefix) {
    size_t n = strlen(prefix);
    return strlen(s) >= n && equalsIgnoreCase(s, n, prefix, n);
}

// Browser lassen den Standardport mal weg, mal nicht; verglichen wird ohne ihn.
inline size_t lengthWithoutPort(const char *hostPort, size_t len, const char *defaultPort) {
    size_t portLen = strlen(defaultPort);
    if (len > portLen && equalsIgnoreCase(hostPort + len - portLen, portLen, defaultPort, portLen)) {
        return len - portLen;
    }
    return len;
}

inline bool isEmpty(const char *s) { return s == nullptr || *s == '\0'; }

}  // namespace request_origin_detail

// true = abweisen. Ohne Sec-Fetch-Site und Origin (curl, Automationen) bleibt die Anfrage erlaubt.
inline bool isCrossSiteRequest(const char *secFetchSite, const char *origin, const char *host) {
    using namespace request_origin_detail;

    if (!isEmpty(secFetchSite) &&
        !equalsIgnoreCase(secFetchSite, "same-origin") &&
        !equalsIgnoreCase(secFetchSite, "none")) {
        return true;
    }

    if (isEmpty(origin)) return false;
    if (isEmpty(host)) return true;

    const char *originHost;
    const char *defaultPort;
    if (startsWithIgnoreCase(origin, "http://")) {
        originHost = origin + 7;
        defaultPort = ":80";
    } else if (startsWithIgnoreCase(origin, "https://")) {
        originHost = origin + 8;
        defaultPort = ":443";
    } else {
        return true;  // "null" aus Sandbox-Frames oder file://
    }

    size_t originLen = lengthWithoutPort(originHost, strlen(originHost), defaultPort);
    size_t hostLen = lengthWithoutPort(host, strlen(host), defaultPort);
    return !equalsIgnoreCase(originHost, originLen, host, hostLen);
}

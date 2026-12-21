// Formprüfung der Firmware-Signatur ohne Hardware; die Kryptoprüfung selbst macht mbedTLS in update_checker.cpp.
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

// ECDSA P-256 in DER: SEQUENCE aus zwei INTEGER mit je höchstens 33 Byte.
static const size_t SIGNATURE_DER_MAX = 72;
static const size_t SIGNATURE_DER_MIN = 8;

static inline int signatureBase64Value(char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

// Liefert die Länge der dekodierten Bytes, 0 bei jedem Formfehler.
static inline size_t signatureFromBase64(const char *in, uint8_t *out, size_t outCap)
{
    if (in == NULL || out == NULL) return 0;
    size_t len = strlen(in);
    if (len == 0 || len % 4 != 0) return 0;

    size_t pad = 0;
    if (in[len - 1] == '=') pad++;
    if (in[len - 2] == '=') pad++;
    size_t outLen = len / 4 * 3 - pad;
    if (outLen > outCap) return 0;

    size_t o = 0;
    for (size_t i = 0; i < len; i += 4) {
        int v[4];
        for (int k = 0; k < 4; k++) {
            char c = in[i + k];
            bool tail = (i + 4 == len) && (k >= 4 - (int)pad);
            if (c == '=') {
                if (!tail) return 0;
                v[k] = 0;
            } else {
                v[k] = signatureBase64Value(c);
                if (v[k] < 0) return 0;
            }
        }
        uint32_t n = ((uint32_t)v[0] << 18) | ((uint32_t)v[1] << 12) |
                     ((uint32_t)v[2] << 6) | (uint32_t)v[3];
        if (o < outLen) out[o++] = (uint8_t)(n >> 16);
        if (o < outLen) out[o++] = (uint8_t)(n >> 8);
        if (o < outLen) out[o++] = (uint8_t)n;
    }
    return outLen;
}

static inline bool signatureDerInteger(const uint8_t *p, size_t avail, size_t *used)
{
    if (avail < 3 || p[0] != 0x02) return false;
    size_t n = p[1];
    if (n == 0 || n > 33 || n + 2 > avail) return false;
    *used = n + 2;
    return true;
}

static inline bool isEcdsaDerSignature(const uint8_t *sig, size_t len)
{
    if (sig == NULL || len < SIGNATURE_DER_MIN || len > SIGNATURE_DER_MAX) return false;
    if (sig[0] != 0x30 || (size_t)sig[1] != len - 2) return false;

    size_t r = 0, s = 0;
    if (!signatureDerInteger(sig + 2, len - 2, &r)) return false;
    if (!signatureDerInteger(sig + 2 + r, len - 2 - r, &s)) return false;
    return 2 + r + s == len;
}

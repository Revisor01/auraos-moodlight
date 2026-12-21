// Öffentlicher Schlüssel (ECDSA P-256) für Online-Updates; muss firmware/signing/firmware-signing-public.pem entsprechen, die Release-CI prüft das.
#pragma once

static const char FIRMWARE_SIGNING_PUBLIC_KEY[] =
    "-----BEGIN PUBLIC KEY-----\n"
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAELLKH0GEcZgB0hO38QWCw+qEWpSAq\n"
    "mB/42l12XmBiDW70KA6SuYNxm98rYkWApqz0/K6v4AovAPg60INNdicGnQ==\n"
    "-----END PUBLIC KEY-----\n";

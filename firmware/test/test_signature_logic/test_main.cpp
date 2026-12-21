// Native Tests fuer die Formpruefung der Firmware-Signatur: pio test -e native
#include <unity.h>
#include <string.h>
#include "../../src/signature_logic.h"

void setUp() {}
void tearDown() {}

// Mit openssl dgst -sha256 -sign erzeugt, 72 Byte DER.
static const char *ECHTE_SIGNATUR =
    "MEYCIQCj/cFI5MtSpLFBqop1NUX+YFjTs02zn6QHvC2bHPV6GwIhAJecFKjKe85Bwt8+6A268XV7RglBmj9s4wPmMximiDSR";

void test_echte_signatur_wird_dekodiert_und_erkannt() {
    uint8_t sig[SIGNATURE_DER_MAX];
    size_t len = signatureFromBase64(ECHTE_SIGNATUR, sig, sizeof(sig));
    TEST_ASSERT_EQUAL_UINT32(72, len);
    TEST_ASSERT_EQUAL_HEX8(0x30, sig[0]);
    TEST_ASSERT_EQUAL_HEX8(0x46, sig[1]);
    TEST_ASSERT_EQUAL_HEX8(0x91, sig[71]);
    TEST_ASSERT_TRUE(isEcdsaDerSignature(sig, len));
}

void test_base64_mit_auffuellung() {
    uint8_t out[8];
    TEST_ASSERT_EQUAL_UINT32(1, signatureFromBase64("QQ==", out, sizeof(out)));
    TEST_ASSERT_EQUAL_HEX8('A', out[0]);
    TEST_ASSERT_EQUAL_UINT32(2, signatureFromBase64("QUI=", out, sizeof(out)));
    TEST_ASSERT_EQUAL_HEX8('B', out[1]);
    TEST_ASSERT_EQUAL_UINT32(3, signatureFromBase64("QUJD", out, sizeof(out)));
    TEST_ASSERT_EQUAL_HEX8('C', out[2]);
}

void test_kaputtes_base64_ergibt_null() {
    uint8_t out[SIGNATURE_DER_MAX];
    TEST_ASSERT_EQUAL_UINT32(0, signatureFromBase64("", out, sizeof(out)));
    TEST_ASSERT_EQUAL_UINT32(0, signatureFromBase64("QUJ", out, sizeof(out)));
    TEST_ASSERT_EQUAL_UINT32(0, signatureFromBase64("QU*D", out, sizeof(out)));
    TEST_ASSERT_EQUAL_UINT32(0, signatureFromBase64("Q=JD", out, sizeof(out)));
    TEST_ASSERT_EQUAL_UINT32(0, signatureFromBase64(NULL, out, sizeof(out)));
}

void test_zu_lange_signatur_passt_nicht_in_den_puffer() {
    uint8_t out[4];
    TEST_ASSERT_EQUAL_UINT32(0, signatureFromBase64(ECHTE_SIGNATUR, out, sizeof(out)));
}

void test_kurze_gueltige_der_struktur() {
    // r und s mit je 32 Byte ohne fuehrende Null: 70 Byte
    uint8_t sig[70];
    memset(sig, 0x11, sizeof(sig));
    sig[0] = 0x30; sig[1] = 68;
    sig[2] = 0x02; sig[3] = 32;
    sig[36] = 0x02; sig[37] = 32;
    TEST_ASSERT_TRUE(isEcdsaDerSignature(sig, sizeof(sig)));
}

void test_falsche_der_struktur_wird_abgelehnt() {
    uint8_t sig[SIGNATURE_DER_MAX];
    size_t len = signatureFromBase64(ECHTE_SIGNATUR, sig, sizeof(sig));

    uint8_t kaputt[SIGNATURE_DER_MAX];
    memcpy(kaputt, sig, len);
    kaputt[0] = 0x31;
    TEST_ASSERT_FALSE(isEcdsaDerSignature(kaputt, len));

    memcpy(kaputt, sig, len);
    kaputt[1] = 0x45;
    TEST_ASSERT_FALSE(isEcdsaDerSignature(kaputt, len));

    memcpy(kaputt, sig, len);
    kaputt[3] = 0x22;
    TEST_ASSERT_FALSE(isEcdsaDerSignature(kaputt, len));

    TEST_ASSERT_FALSE(isEcdsaDerSignature(sig, len - 1));
    TEST_ASSERT_FALSE(isEcdsaDerSignature(NULL, len));
}

void test_sha256_hex_statt_signatur_wird_abgelehnt() {
    // Verwechslung mit firmware_sha256 darf nicht als Signatur durchgehen.
    uint8_t out[SIGNATURE_DER_MAX];
    size_t len = signatureFromBase64(
        "ZTNiMGM0NDI5OGZjMWMxNDlhZmJmNGM4OTk2ZmI5MjQyN2FlNDFlNDY0OWI5MzRj", out, sizeof(out));
    TEST_ASSERT_EQUAL_UINT32(48, len);
    TEST_ASSERT_FALSE(isEcdsaDerSignature(out, len));
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_echte_signatur_wird_dekodiert_und_erkannt);
    RUN_TEST(test_base64_mit_auffuellung);
    RUN_TEST(test_kaputtes_base64_ergibt_null);
    RUN_TEST(test_zu_lange_signatur_passt_nicht_in_den_puffer);
    RUN_TEST(test_kurze_gueltige_der_struktur);
    RUN_TEST(test_falsche_der_struktur_wird_abgelehnt);
    RUN_TEST(test_sha256_hex_statt_signatur_wird_abgelehnt);
    return UNITY_END();
}

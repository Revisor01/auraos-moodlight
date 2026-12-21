// Native Tests fuer das Verhalten bei Ausfall des Stimmungs-Backends: pio test -e native
#include <unity.h>
#include "../../src/sentiment_fallback_logic.h"

static const unsigned long MIN = 60000UL;
static const unsigned long INTERVALL = 30 * MIN;  // DEFAULT_MOOD_UPDATE_INTERVAL

void setUp() {}
void tearDown() {}

// --- sentimentRetryDelayMs ---

void test_erster_fehlschlag_wartet_eine_minute_nicht_das_intervall() {
    // Ein verpasster Abruf darf nicht das ganze Intervall kosten
    TEST_ASSERT_EQUAL_UINT32(1 * MIN, sentimentRetryDelayMs(1, INTERVALL));
}

void test_wiederholung_staffelt_1_2_5_minuten() {
    TEST_ASSERT_EQUAL_UINT32(2 * MIN, sentimentRetryDelayMs(2, INTERVALL));
    TEST_ASSERT_EQUAL_UINT32(5 * MIN, sentimentRetryDelayMs(3, INTERVALL));
}

void test_danach_alle_fuenf_minuten() {
    TEST_ASSERT_EQUAL_UINT32(5 * MIN, sentimentRetryDelayMs(4, INTERVALL));
    TEST_ASSERT_EQUAL_UINT32(5 * MIN, sentimentRetryDelayMs(50, INTERVALL));
    TEST_ASSERT_EQUAL_UINT32(5 * MIN, sentimentRetryDelayMs(100000, INTERVALL));
}

void test_nie_laenger_als_das_intervall() {
    TEST_ASSERT_EQUAL_UINT32(2 * MIN, sentimentRetryDelayMs(3, 2 * MIN));
    TEST_ASSERT_EQUAL_UINT32(90000UL, sentimentRetryDelayMs(2, 90000UL));
    TEST_ASSERT_EQUAL_UINT32(1 * MIN, sentimentRetryDelayMs(1, 1 * MIN));
}

void test_ohne_fehlschlag_gilt_das_intervall() {
    TEST_ASSERT_EQUAL_UINT32(INTERVALL, sentimentRetryDelayMs(0, INTERVALL));
}

// --- sentimentPollDue ---

void test_erster_abruf_nach_dem_start_sofort() {
    TEST_ASSERT_TRUE(sentimentPollDue(0, INTERVALL, false, 0));
}

void test_ohne_ersten_wert_nach_fehlschlag_nicht_in_jeder_schleife() {
    // Bei totem Backend sonst ein Abruf je loop()-Durchlauf
    TEST_ASSERT_FALSE(sentimentPollDue(5000, 1 * MIN, false, 1));
    TEST_ASSERT_TRUE(sentimentPollDue(1 * MIN, 1 * MIN, false, 1));
}

void test_nach_erfolg_erst_wenn_die_wartezeit_um_ist() {
    TEST_ASSERT_FALSE(sentimentPollDue(INTERVALL - 1, INTERVALL, true, 0));
    TEST_ASSERT_TRUE(sentimentPollDue(INTERVALL, INTERVALL, true, 0));
}

// --- sentimentOutageDetected ---

static const int MAX_FEHL = 5;              // MAX_SENTIMENT_FAILURES
static const unsigned long STUNDE = 60 * MIN; // SENTIMENT_FALLBACK_TIMEOUT

void test_fuenf_fehlschlaege_sind_ausfall() {
    TEST_ASSERT_FALSE(sentimentOutageDetected(4, MAX_FEHL, 1000, 1000 + 10 * MIN, STUNDE));
    TEST_ASSERT_TRUE(sentimentOutageDetected(5, MAX_FEHL, 1000, 1000 + 10 * MIN, STUNDE));
}

void test_eine_stunde_ohne_erfolg_ist_ausfall() {
    TEST_ASSERT_FALSE(sentimentOutageDetected(0, MAX_FEHL, 1000, 1000 + STUNDE, STUNDE));
    TEST_ASSERT_TRUE(sentimentOutageDetected(0, MAX_FEHL, 1000, 1000 + STUNDE + 1, STUNDE));
}

void test_ohne_jeden_erfolg_zaehlt_nur_die_fehlschlagzahl() {
    TEST_ASSERT_FALSE(sentimentOutageDetected(1, MAX_FEHL, 0, 5 * STUNDE, STUNDE));
    TEST_ASSERT_TRUE(sentimentOutageDetected(5, MAX_FEHL, 0, 5 * STUNDE, STUNDE));
}

void test_millis_ueberlauf_ist_kein_falscher_ausfall() {
    unsigned long kurzVorUeberlauf = 0xFFFFFFFFUL - 1000UL;
    TEST_ASSERT_FALSE(sentimentOutageDetected(0, MAX_FEHL, kurzVorUeberlauf, 5000UL, STUNDE));
}

// --- outageShowsNeutral ---

void test_ausfall_mit_echtem_wert_haelt_die_farbe() {
    // Neutral saehe aus wie eine echte neutrale Lage
    TEST_ASSERT_FALSE(outageShowsNeutral(true));
}

void test_ausfall_ohne_je_einen_wert_zeigt_neutral() {
    TEST_ASSERT_TRUE(outageShowsNeutral(false));
}

// --- sentimentLedIndexFromScore (nur ohne led_index vom Backend) ---

void test_schwellen_wie_im_backend() {
    // Backend: >=0.30 sehr positiv, >=0.10 positiv, >=-0.20 neutral, >=-0.50 negativ
    TEST_ASSERT_EQUAL_INT(4, sentimentLedIndexFromScore(0.30f));
    TEST_ASSERT_EQUAL_INT(3, sentimentLedIndexFromScore(0.10f));
    TEST_ASSERT_EQUAL_INT(2, sentimentLedIndexFromScore(-0.20f));
    TEST_ASSERT_EQUAL_INT(1, sentimentLedIndexFromScore(-0.50f));
    TEST_ASSERT_EQUAL_INT(0, sentimentLedIndexFromScore(-0.51f));
}

void test_score_0_25_ist_positiv_nicht_sehr_positiv() {
    // Backend: "sehr positiv" erst ab 0.30
    TEST_ASSERT_EQUAL_INT(3, sentimentLedIndexFromScore(0.25f));
    TEST_ASSERT_EQUAL_INT(3, sentimentLedIndexFromScore(0.20f));
    TEST_ASSERT_EQUAL_INT(3, sentimentLedIndexFromScore(0.29f));
}

void test_raender_des_wertebereichs() {
    TEST_ASSERT_EQUAL_INT(4, sentimentLedIndexFromScore(1.0f));
    TEST_ASSERT_EQUAL_INT(0, sentimentLedIndexFromScore(-1.0f));
    TEST_ASSERT_EQUAL_INT(2, sentimentLedIndexFromScore(0.0f));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_erster_fehlschlag_wartet_eine_minute_nicht_das_intervall);
    RUN_TEST(test_wiederholung_staffelt_1_2_5_minuten);
    RUN_TEST(test_danach_alle_fuenf_minuten);
    RUN_TEST(test_nie_laenger_als_das_intervall);
    RUN_TEST(test_ohne_fehlschlag_gilt_das_intervall);
    RUN_TEST(test_erster_abruf_nach_dem_start_sofort);
    RUN_TEST(test_ohne_ersten_wert_nach_fehlschlag_nicht_in_jeder_schleife);
    RUN_TEST(test_nach_erfolg_erst_wenn_die_wartezeit_um_ist);
    RUN_TEST(test_fuenf_fehlschlaege_sind_ausfall);
    RUN_TEST(test_eine_stunde_ohne_erfolg_ist_ausfall);
    RUN_TEST(test_ohne_jeden_erfolg_zaehlt_nur_die_fehlschlagzahl);
    RUN_TEST(test_millis_ueberlauf_ist_kein_falscher_ausfall);
    RUN_TEST(test_ausfall_mit_echtem_wert_haelt_die_farbe);
    RUN_TEST(test_ausfall_ohne_je_einen_wert_zeigt_neutral);
    RUN_TEST(test_schwellen_wie_im_backend);
    RUN_TEST(test_score_0_25_ist_positiv_nicht_sehr_positiv);
    RUN_TEST(test_raender_des_wertebereichs);
    return UNITY_END();
}

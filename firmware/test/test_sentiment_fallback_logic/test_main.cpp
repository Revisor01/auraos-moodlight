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
    return UNITY_END();
}

// Native Tests fuer die Abwehr webseitenuebergreifender Anfragen: pio test -e native
#include <unity.h>
#include "../../src/request_origin_logic.h"

void setUp() {}
void tearDown() {}

// --- abgewiesen ---

void test_fremde_seite_laut_sec_fetch_site_wird_abgewiesen() {
    TEST_ASSERT_TRUE(isCrossSiteRequest("cross-site", "", "192.168.1.50"));
}

void test_same_site_wird_abgewiesen() {
    // Nachbarrechner unter derselben Domain sind nicht die Lampe selbst
    TEST_ASSERT_TRUE(isCrossSiteRequest("same-site", "", "moodlight.fritz.box"));
}

void test_fremder_origin_ohne_sec_fetch_site_wird_abgewiesen() {
    // Aeltere Browser senden bei POST nur Origin
    TEST_ASSERT_TRUE(isCrossSiteRequest("", "http://evil.example", "192.168.1.50"));
}

void test_origin_null_wird_abgewiesen() {
    TEST_ASSERT_TRUE(isCrossSiteRequest("", "null", "192.168.1.50"));
}

void test_origin_mit_anderem_port_wird_abgewiesen() {
    TEST_ASSERT_TRUE(isCrossSiteRequest("", "http://192.168.1.50:8080", "192.168.1.50"));
}

void test_origin_mit_host_als_praefix_wird_abgewiesen() {
    TEST_ASSERT_TRUE(isCrossSiteRequest("", "http://192.168.1.50.evil.example", "192.168.1.50"));
}

void test_origin_ohne_host_header_wird_abgewiesen() {
    TEST_ASSERT_TRUE(isCrossSiteRequest("", "http://192.168.1.50", ""));
    TEST_ASSERT_TRUE(isCrossSiteRequest("", "http://192.168.1.50", nullptr));
}

void test_same_origin_mit_fremdem_origin_wird_abgewiesen() {
    TEST_ASSERT_TRUE(isCrossSiteRequest("same-origin", "http://evil.example", "192.168.1.50"));
}

// --- erlaubt ---

void test_eigene_oberflaeche_ist_erlaubt() {
    TEST_ASSERT_FALSE(isCrossSiteRequest("same-origin", "http://192.168.1.50", "192.168.1.50"));
}

void test_eigene_oberflaeche_per_mdns_ist_erlaubt() {
    TEST_ASSERT_FALSE(isCrossSiteRequest("same-origin", "http://moodlight.local", "moodlight.local"));
}

void test_einrichtung_im_setup_netz_ist_erlaubt() {
    TEST_ASSERT_FALSE(isCrossSiteRequest("same-origin", "http://192.168.4.1", "192.168.4.1"));
}

void test_getippte_adresse_ist_erlaubt() {
    // Adresszeile oder Lesezeichen: Sec-Fetch-Site none, kein Origin bei GET
    TEST_ASSERT_FALSE(isCrossSiteRequest("none", "", "192.168.1.50"));
}

void test_ohne_browser_header_ist_erlaubt() {
    // curl, Home-Assistant-Automationen
    TEST_ASSERT_FALSE(isCrossSiteRequest("", "", "192.168.1.50"));
    TEST_ASSERT_FALSE(isCrossSiteRequest(nullptr, nullptr, nullptr));
}

void test_standardport_im_origin_oder_host_ist_egal() {
    TEST_ASSERT_FALSE(isCrossSiteRequest("", "http://192.168.1.50:80", "192.168.1.50"));
    TEST_ASSERT_FALSE(isCrossSiteRequest("", "http://192.168.1.50", "192.168.1.50:80"));
}

void test_gleicher_nicht_standardport_ist_erlaubt() {
    TEST_ASSERT_FALSE(isCrossSiteRequest("", "http://192.168.1.50:8080", "192.168.1.50:8080"));
}

void test_gross_kleinschreibung_ist_egal() {
    TEST_ASSERT_FALSE(isCrossSiteRequest("Same-Origin", "HTTP://MoodLight.local", "moodlight.LOCAL"));
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_fremde_seite_laut_sec_fetch_site_wird_abgewiesen);
    RUN_TEST(test_same_site_wird_abgewiesen);
    RUN_TEST(test_fremder_origin_ohne_sec_fetch_site_wird_abgewiesen);
    RUN_TEST(test_origin_null_wird_abgewiesen);
    RUN_TEST(test_origin_mit_anderem_port_wird_abgewiesen);
    RUN_TEST(test_origin_mit_host_als_praefix_wird_abgewiesen);
    RUN_TEST(test_origin_ohne_host_header_wird_abgewiesen);
    RUN_TEST(test_same_origin_mit_fremdem_origin_wird_abgewiesen);
    RUN_TEST(test_eigene_oberflaeche_ist_erlaubt);
    RUN_TEST(test_eigene_oberflaeche_per_mdns_ist_erlaubt);
    RUN_TEST(test_einrichtung_im_setup_netz_ist_erlaubt);
    RUN_TEST(test_getippte_adresse_ist_erlaubt);
    RUN_TEST(test_ohne_browser_header_ist_erlaubt);
    RUN_TEST(test_standardport_im_origin_oder_host_ist_egal);
    RUN_TEST(test_gleicher_nicht_standardport_ist_erlaubt);
    RUN_TEST(test_gross_kleinschreibung_ist_egal);
    return UNITY_END();
}

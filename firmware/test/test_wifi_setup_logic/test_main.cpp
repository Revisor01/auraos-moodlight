// Native Tests fuer Setup-AP und verzoegerten Dienststart: pio test -e native
#include <unity.h>
#include "../../src/wifi_setup_logic.h"

static const unsigned long FALLBACK_MS = 900000UL;  // 15 Minuten
static const unsigned long SETTLE_MS = 3000UL;

void setUp() {}
void tearDown() {}

// --- shouldOpenSetupAp ---

void test_unkonfigurierte_lampe_oeffnet_den_ap_sofort() {
    TEST_ASSERT_TRUE(shouldOpenSetupAp(false, false, 0, FALLBACK_MS));
}

void test_konfigurierte_lampe_oeffnet_nach_bootfehler_keinen_ap() {
    // Router nach Stromausfall noch nicht oben: 20 s nach dem Boot kein offener AP
    TEST_ASSERT_FALSE(shouldOpenSetupAp(true, false, 20000UL, FALLBACK_MS));
}

void test_konfigurierte_lampe_kurz_vor_der_frist_oeffnet_keinen_ap() {
    TEST_ASSERT_FALSE(shouldOpenSetupAp(true, false, FALLBACK_MS - 1, FALLBACK_MS));
}

void test_konfigurierte_lampe_ohne_jede_verbindung_oeffnet_den_ap_nach_der_frist() {
    TEST_ASSERT_TRUE(shouldOpenSetupAp(true, false, FALLBACK_MS, FALLBACK_MS));
    TEST_ASSERT_TRUE(shouldOpenSetupAp(true, false, FALLBACK_MS + 60000UL, FALLBACK_MS));
}

void test_einmal_verbundene_lampe_oeffnet_nie_den_ap() {
    // Spaeterer WLAN-Ausfall: weiter verbinden, kein offener AP
    TEST_ASSERT_FALSE(shouldOpenSetupAp(true, true, FALLBACK_MS * 10, FALLBACK_MS));
}

void test_wlan_reset_im_betrieb_oeffnet_den_ap_erst_nach_dem_neustart() {
    // /resetwifi setzt wifiConfigured=false und plant den Neustart; vorher erst speichern
    TEST_ASSERT_FALSE(shouldOpenSetupAp(false, true, 60000UL, FALLBACK_MS));
}

// --- shouldStartNetworkServices ---

void test_dienste_starten_nach_der_hysterese() {
    TEST_ASSERT_TRUE(shouldStartNetworkServices(false, true, 100000UL, 103000UL, SETTLE_MS));
}

void test_dienste_starten_nicht_vor_ablauf_der_hysterese() {
    TEST_ASSERT_FALSE(shouldStartNetworkServices(false, true, 100000UL, 102999UL, SETTLE_MS));
}

void test_dienste_starten_nur_einmal() {
    TEST_ASSERT_FALSE(shouldStartNetworkServices(true, true, 100000UL, 200000UL, SETTLE_MS));
}

void test_dienste_starten_nicht_ohne_wlan() {
    TEST_ASSERT_FALSE(shouldStartNetworkServices(false, false, 100000UL, 200000UL, SETTLE_MS));
}

void test_dienste_starten_nicht_ohne_verbindungszeitpunkt() {
    TEST_ASSERT_FALSE(shouldStartNetworkServices(false, true, 0, 200000UL, SETTLE_MS));
}

void test_hysterese_ueberlebt_den_millis_ueberlauf() {
    // 1024 ms vor dem Ueberlauf verbunden, 2048 ms danach: 3072 ms vergangen
    TEST_ASSERT_TRUE(shouldStartNetworkServices(false, true, 0xFFFFFC00UL, 0x00000800UL, SETTLE_MS));
    TEST_ASSERT_FALSE(shouldStartNetworkServices(false, true, 0xFFFFFC00UL, 0x00000100UL, SETTLE_MS));
}

int main(int argc, char **argv) {
    UNITY_BEGIN();
    RUN_TEST(test_unkonfigurierte_lampe_oeffnet_den_ap_sofort);
    RUN_TEST(test_konfigurierte_lampe_oeffnet_nach_bootfehler_keinen_ap);
    RUN_TEST(test_konfigurierte_lampe_kurz_vor_der_frist_oeffnet_keinen_ap);
    RUN_TEST(test_konfigurierte_lampe_ohne_jede_verbindung_oeffnet_den_ap_nach_der_frist);
    RUN_TEST(test_einmal_verbundene_lampe_oeffnet_nie_den_ap);
    RUN_TEST(test_wlan_reset_im_betrieb_oeffnet_den_ap_erst_nach_dem_neustart);
    RUN_TEST(test_dienste_starten_nach_der_hysterese);
    RUN_TEST(test_dienste_starten_nicht_vor_ablauf_der_hysterese);
    RUN_TEST(test_dienste_starten_nur_einmal);
    RUN_TEST(test_dienste_starten_nicht_ohne_wlan);
    RUN_TEST(test_dienste_starten_nicht_ohne_verbindungszeitpunkt);
    RUN_TEST(test_hysterese_ueberlebt_den_millis_ueberlauf);
    return UNITY_END();
}

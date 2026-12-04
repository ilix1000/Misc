#pragma once
// Each feature takes over the screen until the user long-presses SELECT (BACK).
void wifiScanUI();        // list nearby APs
void deauthDetectUI();    // passive: count deauth/disassoc frames (defensive)
void deauthAttackUI();    // targeted: pick an AP then deauth it (authorized testing only)
void bleScanUI();         // list nearby BLE devices
void nrfDetectUI();       // show which of the 1-3 nRF24 modules are present
void nrfScanUI();         // 2.4GHz channel activity across the band
void nrfSniffUI();        // promiscuous-ish address discovery (research)

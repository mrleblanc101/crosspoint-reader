#pragma once
#include <GfxRenderer.h>
#include <I18n.h>

#include <cstddef>
#include <string>

// Screens of a running transfer on themes with ThemeMetrics::messagePages.
namespace transfer_ui {
// 0..4 bars from RSSI (dBm), with 3 dBm hysteresis on currentBars to suppress flicker.
int signalBars(int rssi, int currentBars);
// Bars of the Wi-Fi symbol for a network in range, 1 to 4.
int signalLevel(int rssi);

// Line under the header: signal (0 = connection lost), network and one fact about it.
void drawNetworkLine(const GfxRenderer& renderer, int level, const char* network, const char* note);

// Address of the web page as text and as a QR code.
void drawWebAddress(const GfxRenderer& renderer, const std::string& url, const std::string& alternativeUrl);

// Two steps, each with its own code: join the reader's network, open its page.
void drawHotspot(const GfxRenderer& renderer, const std::string& network, const std::string& joinCode,
                 const std::string& url, const std::string& alternativeUrl);

// Numbered instructions, filling the screen below the header.
void drawSteps(const GfxRenderer& renderer, const StrId* steps, size_t count);

void drawCalibreSetup(const GfxRenderer& renderer);

struct CalibreStatus {
  const char* heading = nullptr;
  const char* text = nullptr;
  size_t received = 0;
  size_t total = 0;  // 0 = no progress bar
};
// Top of the part drawCalibreStatus() clears and draws again.
int calibreStatusTop(const GfxRenderer& renderer);
void drawCalibreStatus(const GfxRenderer& renderer, const CalibreStatus& status);
}  // namespace transfer_ui

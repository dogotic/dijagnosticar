#pragma once

// Keeps the display on (Android FLAG_KEEP_SCREEN_ON) while live data is
// being monitored. No-op on other platforms.
void setKeepScreenOn(bool on);

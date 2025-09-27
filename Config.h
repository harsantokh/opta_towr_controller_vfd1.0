#pragma once

// ====== PROJECT CONFIG ======

#ifndef NUM_TOWERS
  #define NUM_TOWERS 8
#endif

// Number of OPTA digital I/O expansion modules in use (AFX00005)
#ifndef NUM_EXPANSIONS
  #define NUM_EXPANSIONS 1   // first module to the right of the controller
#endif

// Debounce time for reed signal edges (ms)
static const unsigned long REED_DEBOUNCE_MS = 25;

// Allowed late margin before we declare a fault: if no pulse for
// expected_interval_ms * (1 + LATE_TOLERANCE), we fault & stop
static const float LATE_TOLERANCE = 0.35f; // 35% late window

// Time (ms) to inhibit fault-checking after a start/config-change
// to avoid judging new speed with old interval
static const unsigned long CHANGE_INHIBIT_MS = 5000; // 5s

// Reed electrical behavior (expansion DI are 24 V-rated; just pick the active level)
static const bool REED_ACTIVE_HIGH = true;   // 24 V present = active

// Some relay boards are active-LOW. Expansion relays are usually active-HIGH.
static const bool RELAY_ACTIVE_HIGH = true;

// Networking (Ethernet via OPTA RJ45)
static byte ETH_MAC[6] = { 0x02, 0x12, 0x34, 0x56, 0x78, 0x9A };

// ====== PRESETS ======
struct Preset { float speed; unsigned long interval_ms; const char* name; };

static const Preset PRESETS[3] = {
  {  30.0f, 1800, "Slow"  },
  {  45.0f, 1200, "Med"   },
  {  60.0f,  900, "Fast"  }
};

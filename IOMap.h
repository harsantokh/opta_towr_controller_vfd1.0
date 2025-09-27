#pragma once
#include "Config.h"

// AFX00001 + first AFX00005 Digital I/O expansion (index 0)
// EXACT mapping per your wiring:
// Tower 1 → I1 & O1, Tower 2 → I2 & O2, ... Tower 8 → I8 & O8
// Channels here are 0-based, so I1/O1 = ch 0, I2/O2 = ch 1, ... I8/O8 = ch 7

struct Chan { uint8_t exp; uint8_t ch; }; // exp = expansion index, ch = channel 0..7

static const Chan REED_CH[NUM_TOWERS] = {
  {0,0},{0,1},{0,2},{0,3},{0,4},{0,5},{0,6},{0,7}
};

static const Chan OUT_CH[NUM_TOWERS] = {
  {0,0},{0,1},{0,2},{0,3},{0,4},{0,5},{0,6},{0,7}
};

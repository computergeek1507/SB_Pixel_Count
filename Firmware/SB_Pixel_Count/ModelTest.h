// Static color bars mapped onto xLights custom models, to check that a prop
// was pixeled in the right order. The models are compiled in: ModelData.h is
// generated from Firmware/Models/*.xmodel by Firmware/tools/xmodel2header.py.
#pragma once

#include <Adafruit_NeoPixel.h>
#include <Adafruit_SSD1306.h>

enum class BarPattern { VERTICAL, HORIZONTAL };

// Must be called once from setup() before any other modelTest* call.
void modelTestInit(Adafruit_NeoPixel &pixels, Adafruit_SSD1306 &oled);

int modelTestCount();

// Lights model `index` with static red/green/blue bars. Pixels past the end
// of the model are off.
void modelTestShowBars(int index, BarPattern pattern);

// Draws the model list. selectedIndex == modelTestCount() is the Exit entry.
void modelTestDrawMenu(int selectedIndex);

void modelTestDrawStatus(int index, BarPattern pattern, uint32_t countedPixels,
                         float volts, float amps);

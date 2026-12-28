// Static color bars mapped onto xLights custom models, to check that a prop
// was pixeled in the right order. Models come from the SD card on boards that
// have one (see CardModels.h), followed by the ones in the firmware. Those are
// added by the web builder (see FlashModels.h) or compiled in: ModelData.h is
// generated from Firmware/Models/*.xmodel by Firmware/tools/xmodel2header.py.
#pragma once

#include <Adafruit_NeoPixel.h>
#include <Adafruit_SSD1306.h>

enum class BarPattern { VERTICAL, HORIZONTAL };

// Must be called once from setup() before any other modelTest* call.
void modelTestInit(Adafruit_NeoPixel &pixels, Adafruit_SSD1306 &oled);

int modelTestCount();

// Makes entry `index` of the list the current model, reading it from the SD
// card if that is where it is. If that fails there is no current model, and
// modelTestDrawStatus() shows the reason.
void modelTestSelect(int index);

// Lights the current model with static red/green/blue bars. Pixels past the
// end of the model are off.
void modelTestShowBars(BarPattern pattern);

// Draws the model list. selectedIndex == modelTestCount() is the Exit entry.
void modelTestDrawMenu(int selectedIndex);

void modelTestDrawStatus(BarPattern pattern, uint32_t countedPixels,
                         float volts, float amps);

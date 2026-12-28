// xLights custom models (.xmodel) in the root of the SD card, for the model
// test mode. Only used on VERSION3 (Pro) boards, which have a microSD slot.
#pragma once

#include "BoardConfig.h"

#if defined(HAS_SD_CARD)

#include "TestModel.h"

#define CARD_MAX_MODELS 64

// Lists the *.xmodel files. Call after fseqScanFiles(), which mounts the card.
// Returns the number found (0 if no card / no files).
int cardModelsScan(bool cardFound);

int cardModelsCount();

// File name without the extension.
const char *cardModelsName(int index);

// Reads a model from the card, replacing the last one loaded. Returns nullptr
// on success, otherwise an error message that fits one OLED line.
const char *cardModelsLoad(int index, uint16_t maxNodes, TestModel &model);

#endif // HAS_SD_CARD

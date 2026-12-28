// xLights custom models (.xmodel) in the root of the SD card, for the model
// test mode. The default use of the SD card on boards that have one, unless
// built with SD_FSEQ_PLAYER (see BoardConfig.h).
#pragma once

#include "BoardConfig.h"

#if defined(SD_XMODEL_TESTER)

#include "TestModel.h"

#define CARD_MAX_MODELS 200

// Re-mounts the SD card and lists the *.xmodel files. Returns the number found
// (0 if no card / no files).
int cardModelsScan(int csPin);

int cardModelsCount();

// File name without the extension.
const char *cardModelsName(int index);

// Reads a model from the card, replacing the last one loaded. Returns nullptr
// on success, otherwise an error message that fits one OLED line.
const char *cardModelsLoad(int index, uint16_t maxNodes, TestModel &model);

#endif // SD_XMODEL_TESTER

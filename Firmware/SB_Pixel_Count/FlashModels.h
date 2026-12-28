// xLights custom models that the web model builder (model-builder/) adds to a
// prebuilt .uf2, so nobody needs a compiler to put their own models on a board.
//
// They sit in a reserved part of flash, far above the firmware. When a valid
// set is there it replaces the models compiled in from ModelData.h. Flashing a
// plain .uf2 leaves the area alone, so uploaded models survive an update.
//
// Layout, all little endian (model-builder/builder.js writes the same):
//   header  char magic[8] "SBPXMDL1", uint32 size of the whole set,
//           uint32 CRC-32 of everything after this field, uint32 model count
//   models  char name[32], uint16 nodes, width, height, 0, uint32 data offset
//   data    uint16 column, row for each node; 0xFFFF, 0xFFFF if unused
#pragma once

#include "TestModel.h"

#define FLASH_MODELS_ADDR 0x10100000   // 1 MB into the 2 MB flash
#define FLASH_MODELS_MAX  0x000FF000   // up to the EEPROM sector at the end

// Checks the flash area. Call once from setup().
void flashModelsInit();

// 0 if there is no valid set in flash.
int flashModelsCount();

TestModel flashModelsGet(int index);

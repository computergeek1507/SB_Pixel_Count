#include "FlashModels.h"

#include <stddef.h>
#include <string.h>

struct FlashHeader {
  char magic[8];
  uint32_t size;
  uint32_t crc;
  uint32_t count;
};

struct FlashModel {
  char name[32];
  uint16_t nodeCount;
  uint16_t width;
  uint16_t height;
  uint16_t reserved;
  uint32_t dataOffset;
};

static_assert(sizeof(FlashHeader) == 20, "must match model-builder/builder.js");
static_assert(sizeof(FlashModel) == 44, "must match model-builder/builder.js");

// The builder looks for this text in a .uf2 to tell if it supports uploads.
static const char kMagic[] = "SBPXMDL1";

static const uint8_t *const sBase = (const uint8_t *)FLASH_MODELS_ADDR;
static const FlashModel *const sModels =
    (const FlashModel *)(FLASH_MODELS_ADDR + sizeof(FlashHeader));
static int sCount = 0;

static uint32_t crc32(const uint8_t *data, uint32_t len) {
  uint32_t crc = 0xFFFFFFFF;
  while (len--) {
    crc ^= *data++;
    for (int bit = 0; bit < 8; bit++) {
      crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320 : 0);
    }
  }
  return ~crc;
}

void flashModelsInit() {
  sCount = 0;
  const FlashHeader &header = *(const FlashHeader *)sBase;
  if (memcmp(header.magic, kMagic, sizeof(header.magic)) != 0) return;
  if (header.size < sizeof(FlashHeader) || header.size > FLASH_MODELS_MAX) return;
  if (header.count > (header.size - sizeof(FlashHeader)) / sizeof(FlashModel)) return;
  const uint32_t checkedFrom = offsetof(FlashHeader, count);
  if (crc32(sBase + checkedFrom, header.size - checkedFrom) != header.crc) return;

  for (uint32_t i = 0; i < header.count; i++) {
    const FlashModel &m = sModels[i];
    if (m.name[sizeof(m.name) - 1] != '\0' || m.width == 0 || m.height == 0 ||
        m.dataOffset % 4 != 0 || m.dataOffset > header.size ||
        m.nodeCount * 4u > header.size - m.dataOffset) {
      return;
    }
  }
  sCount = header.count;
}

int flashModelsCount() { return sCount; }

TestModel flashModelsGet(int index) {
  const FlashModel &m = sModels[index];
  return {m.name, m.nodeCount, m.width, m.height,
          (const uint16_t (*)[2])(sBase + m.dataOffset)};
}

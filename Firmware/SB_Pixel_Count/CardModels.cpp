#include "CardModels.h"

#if defined(SD_XMODEL_TESTER)

#include <SD.h>
#include <SPI.h>
#include <algorithm>
#include <strings.h>
#include "XModelParser.h"

static const char kExtension[] = ".xmodel";

static String sNames[CARD_MAX_MODELS];  // without the extension
static int sCount = 0;

static uint16_t (*sXy)[2] = nullptr;
static uint16_t sXySize = 0;

int cardModelsScan(int csPin) {
  sCount = 0;
  // Once mounted, SD.begin() keeps succeeding after the card is pulled.
  // Unmount first so this really looks for a card.
  SD.end();
  if (!SD.begin(csPin)) return 0;
  File dir = SD.open("/");
  if (!dir) return 0;

  const size_t extLen = sizeof(kExtension) - 1;
  while (sCount < CARD_MAX_MODELS) {
    File entry = dir.openNextFile();
    if (!entry) break;
    const char *name = entry.name();
    const size_t len = strlen(name);
    // Names starting with a dot are hidden files, such as macOS "._" copies.
    if (!entry.isDirectory() && name[0] != '.' && len > extLen &&
        strcasecmp(name + len - extLen, kExtension) == 0) {
      sNames[sCount] = name;
      sCount++;
    }
    entry.close();
  }
  dir.close();

  std::sort(sNames, sNames + sCount, [](const String &a, const String &b) {
    return strcasecmp(a.c_str(), b.c_str()) < 0;
  });
  for (int i = 0; i < sCount; i++) {
    sNames[i] = sNames[i].substring(0, sNames[i].length() - extLen);
  }
  return sCount;
}

int cardModelsCount() { return sCount; }

const char *cardModelsName(int index) {
  if (index < 0 || index >= sCount) return "";
  return sNames[index].c_str();
}

const char *cardModelsLoad(int index, uint16_t maxNodes, TestModel &model) {
  if (index < 0 || index >= sCount) return "Bad index";
  if (sXySize < maxNodes) {
    delete[] sXy;
    sXy = new uint16_t[maxNodes][2];
    sXySize = maxNodes;
  }

  // FAT names are not case sensitive, so .XMODEL files open too.
  const String path = String("/") + sNames[index] + kExtension;
  File file = SD.open(path.c_str());
  if (!file) return "Can't open file";

  XModelParser parser(sXy, maxNodes);
  static uint8_t buf[512];
  bool more = true;
  while (more) {
    const int got = file.read(buf, sizeof(buf));
    if (got <= 0) break;
    for (int i = 0; i < got && more; i++) {
      more = parser.feed((char)buf[i]);
    }
  }
  file.close();

  model.name = sNames[index].c_str();
  return parser.finish(model);
}

#endif // SD_XMODEL_TESTER

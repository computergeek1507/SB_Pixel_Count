#include "ModelTest.h"

#include "CardModels.h"
#include "FlashModels.h"
#include "TestModel.h"
#include "ModelData.h"

#define MAX_BARS 6          // two red/green/blue repeats across the model
#define MENU_ROWS 5
#define LINE_CHARS 21       // characters per OLED line at text size 1

static const int kCompiledCount = sizeof(kTestModels) / sizeof(kTestModels[0]);

static Adafruit_NeoPixel *sPixels = nullptr;
static Adafruit_SSD1306 *sOled = nullptr;

static TestModel sCurrent;
static const char *sError = "No model";  // nullptr while sCurrent is valid

void modelTestInit(Adafruit_NeoPixel &pixels, Adafruit_SSD1306 &oled) {
  sPixels = &pixels;
  sOled = &oled;
  flashModelsInit();
}

// Models in the firmware: the ones added by the web builder if there are any,
// otherwise the ones compiled in.
static int builtInCount() {
  return flashModelsCount() > 0 ? flashModelsCount() : kCompiledCount;
}

static TestModel builtInModel(int index) {
  return flashModelsCount() > 0 ? flashModelsGet(index) : kTestModels[index];
}

// Models on the SD card are listed before the built-in ones.
static int cardCount() {
#if defined(SD_XMODEL_TESTER)
  return cardModelsCount();
#else
  return 0;
#endif
}

int modelTestCount() { return cardCount() + builtInCount(); }

static const char *entryName(int index) {
#if defined(SD_XMODEL_TESTER)
  if (index < cardCount()) return cardModelsName(index);
#endif
  index -= cardCount();
  return index < builtInCount() ? builtInModel(index).name : "Exit";
}

void modelTestSelect(int index) {
  sCurrent.name = entryName(index);
#if defined(SD_XMODEL_TESTER)
  if (index < cardCount()) {
    sError = cardModelsLoad(index, sPixels->numPixels(), sCurrent);
    return;
  }
#endif
  sCurrent = builtInModel(index - cardCount());
  sError = nullptr;
}

void modelTestShowBars(BarPattern pattern) {
  if (sError != nullptr) return;
  const TestModel &model = sCurrent;
  const uint32_t colors[3] = {
    Adafruit_NeoPixel::Color(255, 0, 0),
    Adafruit_NeoPixel::Color(0, 255, 0),
    Adafruit_NeoPixel::Color(0, 0, 255)
  };
  const int axis = pattern == BarPattern::VERTICAL ? 0 : 1;
  const uint32_t size = axis == 0 ? model.width : model.height;
  const uint32_t bars = size < MAX_BARS ? size : MAX_BARS;

  sPixels->clear();
  for (uint16_t n = 0; n < model.nodeCount && n < sPixels->numPixels(); n++) {
    const uint16_t pos = model.xy[n][axis];
    if (pos == NO_PIXEL) continue;
    sPixels->setPixelColor(n, colors[(pos * bars / size) % 3]);
  }
  sPixels->show();
}

// Prints at most maxChars characters so long names can't wrap.
static void printClipped(const char *text, int maxChars) {
  for (int i = 0; i < maxChars && text[i] != '\0'; i++) {
    sOled->print(text[i]);
  }
}

static void beginScreen() {
  sOled->clearDisplay();
  sOled->setTextSize(1);
  sOled->setCursor(0, 0);
}

static void endScreen(const char *help) {
  sOled->setCursor(0, 56);
  sOled->print(help);
  sOled->display();
  sOled->setTextSize(2);  // size used by the normal screens
}

void modelTestDrawMenu(int selectedIndex) {
  const int entries = modelTestCount() + 1;  // + Exit
  // Keep the selected line in the middle of the list where possible.
  int first = selectedIndex - MENU_ROWS / 2;
  if (first > entries - MENU_ROWS) first = entries - MENU_ROWS;
  if (first < 0) first = 0;

  beginScreen();
  for (int row = 0; row < MENU_ROWS && first + row < entries; row++) {
    const int entry = first + row;
    sOled->setCursor(0, row * 10);
    sOled->print(entry == selectedIndex ? '>' : ' ');
    printClipped(entryName(entry), LINE_CHARS - 1);
  }
  endScreen("Tap=Next Hold=Select");
}

void modelTestDrawStatus(BarPattern pattern, uint32_t countedPixels,
                         float volts, float amps) {
  beginScreen();
  printClipped(sCurrent.name, LINE_CHARS);
  sOled->setCursor(0, 12);
  if (sError != nullptr) {
    sOled->print(sError);
    endScreen("Hold=Back");
    return;
  }
  sOled->print("Model:");
  sOled->print(sCurrent.nodeCount);
  sOled->print(" Count:");
  sOled->print(countedPixels);
  sOled->setCursor(0, 24);
  sOled->print(pattern == BarPattern::VERTICAL ? "Vertical bars" : "Horizontal bars");
  sOled->setCursor(0, 36);
  sOled->print(volts, 2);
  sOled->print("V  ");
  sOled->print(amps, 2);
  sOled->print("A");
  endScreen("Tap=Bars Hold=Back");
}

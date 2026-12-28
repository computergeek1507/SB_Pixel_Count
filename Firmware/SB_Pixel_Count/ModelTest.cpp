#include "ModelTest.h"

struct TestModel {
  const char *name;
  uint16_t nodeCount;
  uint16_t width;
  uint16_t height;
  const uint16_t (*xy)[2];  // column, row (0,0 = top left) of each node
};

#include "ModelData.h"

#define NO_PIXEL 0xFFFF     // node number not used in the model's grid
#define MAX_BARS 6          // two red/green/blue repeats across the model
#define MENU_ROWS 5
#define LINE_CHARS 21       // characters per OLED line at text size 1

static const int kModelCount = sizeof(kTestModels) / sizeof(kTestModels[0]);

static Adafruit_NeoPixel *sPixels = nullptr;
static Adafruit_SSD1306 *sOled = nullptr;

void modelTestInit(Adafruit_NeoPixel &pixels, Adafruit_SSD1306 &oled) {
  sPixels = &pixels;
  sOled = &oled;
}

int modelTestCount() { return kModelCount; }

void modelTestShowBars(int index, BarPattern pattern) {
  if (index < 0 || index >= kModelCount) return;
  const TestModel &model = kTestModels[index];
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
  const int entries = kModelCount + 1;  // + Exit
  // Keep the selected line in the middle of the list where possible.
  int first = selectedIndex - MENU_ROWS / 2;
  if (first > entries - MENU_ROWS) first = entries - MENU_ROWS;
  if (first < 0) first = 0;

  beginScreen();
  for (int row = 0; row < MENU_ROWS && first + row < entries; row++) {
    const int entry = first + row;
    sOled->setCursor(0, row * 10);
    sOled->print(entry == selectedIndex ? '>' : ' ');
    printClipped(entry < kModelCount ? kTestModels[entry].name : "Exit", LINE_CHARS - 1);
  }
  endScreen("Tap=Next Hold=Select");
}

void modelTestDrawStatus(int index, BarPattern pattern, uint32_t countedPixels,
                         float volts, float amps) {
  if (index < 0 || index >= kModelCount) return;
  beginScreen();
  printClipped(kTestModels[index].name, LINE_CHARS);
  sOled->setCursor(0, 12);
  sOled->print("Model:");
  sOled->print(kTestModels[index].nodeCount);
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

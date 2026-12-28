#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_INA219.h>
#include <Adafruit_NeoPixel.h>
#include <OneButton.h>
#include "BoardConfig.h"
#include "FseqPlayer.h"
#include "CardModels.h"
#include "ModelTest.h"

#if defined(VERSION2)
int PIXEL2_Power = 11;
#endif

#define PIXEL_COUNT 801  // Number of NeoPixels
#define PIXEL2_COUNT 1  // Number of NeoPixels
#define PIXEL_CURRENT_DIFF1 10
#define PIXEL_CURRENT_DIFF2 5
#define PIXEL_CURRENT_DIFF3 3
#define CURRENT_READ_DELAY 10
#define CURRENT_REREAD_DELAY 3

#define MODEL_MENU_HOLD_MS 2000    // Hold this long to open the model test list
#define MODEL_TEST_REFRESH_MS 250  // Redraw interval while a model test is shown

#define NUM_OFF_READING 5
#define NUM_SINGLE_READING 3

#define SCREEN_WIDTH 128 // OLED display width, in pixels
#define SCREEN_HEIGHT 64 // OLED display height, in pixels
#define OLED_RESET     -1 // Reset pin # (or -1 if sharing Arduino reset pin)
#define SCREEN_ADDRESS 0x3C  // Address 0x3C default

Adafruit_SSD1306 display = Adafruit_SSD1306(SCREEN_WIDTH, SCREEN_HEIGHT, &WIRE_DEVICE, OLED_RESET);
Adafruit_INA219 ina219;


Adafruit_NeoPixel strip(PIXEL_COUNT, PIXEL_PIN, NEO_RGB + NEO_KHZ800);
#if defined(ON_BOARD_LED)
Adafruit_NeoPixel strip2(PIXEL2_COUNT, PIXEL2_PIN, NEO_GRB + NEO_KHZ800);
#endif

OneButton button = OneButton(
  BUTTON_A_PIN,  // Input pin for the button
  true,        // Button is active LOW
  true         // Enable internal pull-up resistor
);

#if defined(HAS_SD_CARD)
OneButton button2 = OneButton(
  BUTTON_B_PIN,  // Input pin for the SD card menu button
  true,        // Button is active LOW
  true         // Enable internal pull-up resistor
);
#endif

#if defined(SD_FSEQ_PLAYER)
int fseqMenuIndex = 0;
#endif

enum class AppState { NORMAL, FSEQ_MENU, FSEQ_PLAYING, MODEL_MENU, MODEL_TEST };
AppState appState = AppState::NORMAL;
int modelMenuIndex = 0;
BarPattern modelBars = BarPattern::VERTICAL;
unsigned long modelTestDrawnMs = 0;
bool modelTestDirty = false;
#if defined(MODEL_MENU_ON_HOLD)
bool holdPending = false;  // held past a long press, not yet a count or the menu
#endif

uint32_t pixel_count = 0;
uint16_t color = 0;
volatile int     mode     = 0;

void setup() {
  Serial.begin(115200);
  //delay(3000);//serial debug doesnt work without this
  Serial.println("Starting Pixel Tester");
  WIRE_DEVICE.setSDA(I2C_SDA_PIN);
  WIRE_DEVICE.setSCL(I2C_SCL_PIN);
  Serial.println("INA219 begin");
  if (!ina219.begin(&WIRE_DEVICE)) {
    Serial.println("Failed to find INA219 chip");
    while (1) { delay(10); }
  }
#if defined(ON_BOARD_LED)
#if defined(VERSION2)
  pinMode(PIXEL2_Power,OUTPUT);
  digitalWrite(PIXEL2_Power, HIGH);
#endif
#endif
  strip.begin(); // Initialize NeoPixel strip object (REQUIRED)
  strip.show();  // Initialize all pixels to 'off'

#if defined(ON_BOARD_LED) 
  strip2.begin();
  strip2.show(); 
#endif

  Serial.println("OLED begin");
  delay(250); // wait for the OLED to power up
  display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS); // Address 0x3C default

  display.setRotation(2);
  // Show image buffer on the display hardware.
  // Since the buffer is intialized with an Adafruit splashscreen
  // internally, this will display the splashscreen.
  //display.display();
  //delay(1000);

  // Clear the buffer.
  display.clearDisplay();
  display.display();

  // text display tests
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0,0);

  display.display(); // actually display all of the above

  button.attachPress(ShortPress, &button);
  button.attachClick(Click, &button);
  button.attachLongPressStart(LongPress, &button);
#if defined(MODEL_MENU_ON_HOLD)
  button.attachDuringLongPress(DuringLongPress, &button);
  button.attachLongPressStop(LongPressStop, &button);
#endif
  button.setDebounceMs(20);
  button.setPressMs(800);

  modelTestInit(strip, display);

#if defined(HAS_SD_CARD)
  button2.attachClick(Button2Click, &button2);
  button2.attachLongPressStart(Button2LongPress, &button2);
  button2.setDebounceMs(20);
  button2.setLongPressIntervalMs(800);
#endif

#if defined(SD_FSEQ_PLAYER)
  Serial.println("SD card init");
  fseqInit(SD_CS_PIN, strip, display, PIXEL_COUNT);
  fseqScanFiles();
  Serial.print("FSEQ files found: ");
  Serial.println(fseqFileCount());
#endif

  delay(100);
  countPixels();
}

void loop() {
  button.tick();

#if defined(MODEL_MENU_ON_HOLD)
  if (holdPending) {
    drawHoldPrompt();
    delay(10);
    yield();
    return;
  }
#endif

#if defined(HAS_SD_CARD)
  button2.tick();
#endif

  if (appState == AppState::MODEL_MENU) {
    modelTestDrawMenu(modelMenuIndex);
    delay(10);
    yield();
    return;
  }

  if (appState == AppState::MODEL_TEST) {
    updateModelTest();
    delay(10);
    yield();
    return;
  }

#if defined(SD_FSEQ_PLAYER)
  if (appState == AppState::FSEQ_MENU) {
    fseqDrawMenu(fseqMenuIndex);
    delay(10);
    yield();
    return;
  }

  if (appState == AppState::FSEQ_PLAYING) {
    if (!fseqUpdate()) {
      fseqStop();
      appState = AppState::FSEQ_MENU;
    } else {
      fseqDrawPlaying(fseqMenuIndex);
    }
    yield();
    return;
  }
#endif

  //loop color for ranbow
  color++;
  if(color > 255) {
    color = 0;
  }
  //rainbowCycle(color);
  String mode_str;
  switch(mode) {           // Start the new animation...
    case 0:
        rainbowCycle(color);
        mode_str ="Rainbow";
      break;    
    case 1:
      set_color(strip.Color(255,0,0));// Red
      mode_str ="Red";
      break;
    case 2:
      set_color(strip.Color(0,255,0));    // Green
      mode_str ="Green";
      break;
    case 3:
      set_color(strip.Color(0,0,255));    // Blue
      mode_str ="Blue";
      break;
    case 4:
      set_color(strip.Color(255,255,0));    // Yellow
      mode_str ="Yellow";
      break;
    case 5:
      set_color(strip.Color(127,127,127));    // 50% White
      mode_str ="50% White";
      break;
    case 6:
      set_color(strip.Color(255,255,255));    // 100% White
      mode_str ="100% White";
      break;
    case 7:
        set_color_blocks(10);
        mode_str ="Every 10";
        //setFirstToWhite();
        //mode_str ="1st White";
      break;
    case 8:
        set_color_blocks(25);
        mode_str ="Every 25";
        //setFirstToWhite();
        //mode_str ="1st White";
      break;
    case 9:
        set_color_blocks(50);
        mode_str ="Every 50";
        //setFirstToWhite();
        //mode_str ="1st White";
      break;
    case 10:
      set_color(strip.Color(0,0,0));    // black
      mode_str ="Off";
      break;
  }

  delay(10);
  yield();
  update_power_display(pixel_count, mode_str);
  display.display();
}

// Called as soon as the button goes down, so it also fires at the start of a
// hold. The model test uses Click instead, otherwise holding to select a model
// would first move to the next one.
void ShortPress(void *oneButton)
{
  if (appState == AppState::MODEL_MENU || appState == AppState::MODEL_TEST) {
    return;
  }
#if defined(SD_FSEQ_PLAYER)
  // Button A cancels out of the FSEQ menu/playback back to normal mode.
  if (appState != AppState::NORMAL) {
    if (appState == AppState::FSEQ_PLAYING) {
      fseqStop();
    }
    appState = AppState::NORMAL;
    return;
  }
#endif
  // Advance to next test mode, wrap around after 10
  if(++mode > 10) {
    mode = 0;
  }
}

// Called when the button is released after a tap, never after a hold.
void Click(void *oneButton)
{
  if (appState == AppState::MODEL_MENU) {
    modelMenuIndex = (modelMenuIndex + 1) % (modelTestCount() + 1);  // + Exit
  } else if (appState == AppState::MODEL_TEST) {
    modelBars = modelBars == BarPattern::VERTICAL ? BarPattern::HORIZONTAL : BarPattern::VERTICAL;
    modelTestDirty = true;
  }
}

// Called once the button has been held for the long press time.
void LongPress(void *oneButton)
{
  switch (appState) {
    case AppState::NORMAL:
#if defined(MODEL_MENU_ON_HOLD)
      // Release now to count, or keep holding for the model list.
      holdPending = true;
#else
      countPixels();
#endif
      break;
    case AppState::MODEL_MENU:
      if (modelMenuIndex < modelTestCount()) {
        drawMessage("Loading", "model...");
        modelTestSelect(modelMenuIndex);
        modelBars = BarPattern::VERTICAL;
        modelTestDirty = true;
        appState = AppState::MODEL_TEST;
      } else {
        appState = AppState::NORMAL;
      }
      break;
    case AppState::MODEL_TEST:
      openModelMenu();
      break;
    default:
      break;
  }
}

#if defined(MODEL_MENU_ON_HOLD)
// Called repeatedly while the button stays held after a long press.
void DuringLongPress(void *oneButton)
{
  if (holdPending && button.getPressedMs() >= MODEL_MENU_HOLD_MS) {
    holdPending = false;
    startModelTest();
  }
}

// Called when the button is released after a long press.
void LongPressStop(void *oneButton)
{
  if (holdPending) {
    holdPending = false;
    countPixels();
  }
}

void drawHoldPrompt()
{
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(0, 0);
  display.print("Release:");
  display.setCursor(0, 16);
  display.print(" Count");
  display.setCursor(0, 32);
  display.print("Hold:");
  display.setCursor(0, 48);
  display.print(" Models");
  display.display();
}
#endif

void startModelTest()
{
#if defined(SD_XMODEL_TESTER)
  // Looking for a missing card can take a few seconds.
  drawMessage("Checking", "SD card...");
  cardModelsScan(SD_CS_PIN);
#endif
  modelMenuIndex = 0;
  openModelMenu();
}

void openModelMenu()
{
  strip.clear();
  strip.show();
  appState = AppState::MODEL_MENU;
}

void updateModelTest()
{
  if (!modelTestDirty && millis() - modelTestDrawnMs < MODEL_TEST_REFRESH_MS) {
    return;
  }
  modelTestDirty = false;
  modelTestDrawnMs = millis();
  // Resend the static pattern too, so a prop plugged in mid-test lights up.
  modelTestShowBars(modelBars);
  float volts = ina219.getBusVoltage_V() + ina219.getShuntVoltage_mV() / 1000;
  modelTestDrawStatus(modelBars, pixel_count, volts,
                      ina219.getCurrent_mA() / 1000);
}

void drawMessage(const char *line1, const char *line2)
{
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(0, 0);
  display.print(line1);
  display.setCursor(0, 16);
  display.print(line2);
  display.display();
}

#if defined(HAS_SD_CARD)
// Button B. Called on release, so a hold doesn't also count as a tap.
void Button2Click(void *oneButton)
{
  switch (appState) {
    case AppState::NORMAL:
      openCardMenu();
      break;
    case AppState::MODEL_MENU:
    case AppState::MODEL_TEST:
      Click(oneButton);  // same as button A
      break;
#if defined(SD_FSEQ_PLAYER)
    case AppState::FSEQ_MENU:
      if (fseqFileCount() > 0) {
        fseqMenuIndex = (fseqMenuIndex + 1) % fseqFileCount();
      }
      break;
    case AppState::FSEQ_PLAYING:
      fseqStop();
      appState = AppState::FSEQ_MENU;
      break;
#endif
    default:
      break;
  }
}

// Called once button B has been held for the long press time.
void Button2LongPress(void *oneButton)
{
  if (appState == AppState::MODEL_MENU || appState == AppState::MODEL_TEST) {
    LongPress(oneButton);  // same as button A
    return;
  }
#if defined(SD_FSEQ_PLAYER)
  if (appState == AppState::FSEQ_MENU && fseqFileCount() > 0) {
    if (fseqStart(fseqMenuIndex)) {
      appState = AppState::FSEQ_PLAYING;
    }
  }
#endif
}

// Opens what the SD card is used for in this build (see BoardConfig.h).
void openCardMenu()
{
#if defined(SD_FSEQ_PLAYER)
  // Looking for a missing card can take a few seconds.
  drawMessage("Checking", "SD card...");
  fseqScanFiles();
  if (fseqCardFound()) {
    fseqMenuIndex = 0;
    appState = AppState::FSEQ_MENU;
    return;
  }
#endif
  startModelTest();
}
#endif

void countPixels()
{
  for(int i = 0; i< strip.numPixels(); i++) {
    strip.setPixelColor(i, strip.Color(0,0,0));  
  }
  strip.show();  

#if defined(ON_BOARD_LED)
  for(int i=0; i<strip2.numPixels(); i++) { 
    strip2.setPixelColor(i, strip2.Color(0,0,0)); 
  }
  strip2.show();
#endif
  delay(50);

  float off_current_sum {0.0F};
  float off_current {0.0F};
  //float off_current = ina219.getCurrent_mA(); //55ma on a 50pix bullet string all off

  for (int i = 0; i < NUM_OFF_READING; i++) {
    off_current_sum += ina219.getCurrent_mA();
    delay(CURRENT_REREAD_DELAY); // Small delay between readings for stability
  }

  // Calculate the average
  off_current = off_current_sum / (float)NUM_OFF_READING;

  float current_diffs[3] = 
  { PIXEL_CURRENT_DIFF1, PIXEL_CURRENT_DIFF2, PIXEL_CURRENT_DIFF3};

  for(auto const& cur_diff : current_diffs ) {
    int count = findTransitionPoint(strip.numPixels(),off_current, cur_diff);
    if(0 < count)
    {
      pixel_count = count;
      break;
    }
  }
}

void TurnOnLED(int ledidx) 
{
  for(int dot = 0; dot < strip.numPixels(); dot++) {
    if(dot == ledidx) {
      strip.setPixelColor(dot, strip.Color(255,255,255));
    }
    else {
      strip.setPixelColor(dot, strip.Color(0,0,0));
    }
  }
  strip.show();
  delay(CURRENT_READ_DELAY);
  yield();
}

bool IsLEDOn(int ledidx, float off_current , float current_diff) 
{
  TurnOnLED(ledidx);

  float on_current_sum {0.0F};
  float on_current {0.0F};
  //float off_current = ina219.getCurrent_mA(); //55ma on a 50pix bullet string all off

  for (int i = 0; i < NUM_SINGLE_READING; i++) {
    on_current_sum += ina219.getCurrent_mA();
    delay(CURRENT_REREAD_DELAY); // Small delay between readings for stability
  }

  // Calculate the average
  on_current = on_current_sum / (float)NUM_SINGLE_READING;
  //float on_current = ina219.getCurrent_mA(); //100ma on on 50pix bullet string with one on
  if((on_current - off_current) < current_diff) {
    return false;
  }
  return true;
}

bool IsLEDOn2(int ledidx, float off_current , float current_diff) 
{
  TurnOnLED(ledidx);
  float on_current = ina219.getCurrent_mA(); //100ma on on 50pix bullet string with one on
  if((on_current - off_current) < current_diff) {
    return false;
  }
  return true;
}

//use binary serach to find Transition Point from on to off
int findTransitionPoint(int n, float off_current, float current_diff) 
{ 
    // Initialise lower and upper bounds 
    int lb = 0;
    int ub = n-1; 

    // Perform Binary search 
    while (lb <= ub) 
    { 
        // Find mid 
        int mid = (lb + ub) / 2; 
        update_power_display(mid, "Counting " + String(current_diff));
        display.display();

        // update lower_bound to mid if mid is on
        if (IsLEDOn(mid, off_current, current_diff)) {
            lb = mid + 1; 
        }
        else {// If mid is off 
            // Check if it is the left most 1 
            // Return mid, if yes 
            if (mid == 0 || (mid > 0 &&  
              IsLEDOn(mid - 1, off_current, current_diff))) {
                return mid; 
            }

            // Else update upper_bound 
            ub = mid-1; 
        } 
    } 
    return -1; 
} 


void update_power_display(int pixelNum, String const& mode_str  ) {
  // Read voltage and current from INA219.
  float shuntvoltage = ina219.getShuntVoltage_mV();
  float busvoltage = ina219.getBusVoltage_V();
  float current_mA = ina219.getCurrent_mA();

  // Compute load voltage
  float loadvoltage = busvoltage + (shuntvoltage / 1000);
  
  // Update display.
  display.clearDisplay();
  display.setTextSize(2);  // the FSEQ screens leave it at 1
  display.setCursor(0, 0);
  display.print("Pixels:");
  display.print(pixelNum);

  display.setCursor(0, 16);

  // Mode 0, display volts and amps.
  printSIValue(loadvoltage, "V:", 2, 10);
  display.setCursor(0, 32);
  printSIValue(current_mA/1000.0, "A:", 5, 10);

  display.setCursor(0, 47);
  display.print(mode_str);

  display.display();
}

void printSIValue(float value, const char* units, int precision, int maxWidth) {
  // Print a value in SI units with the units left justified and value right justified.
  // Will switch to milli prefix if value is below 1.

  // Add milli prefix if low value.
  if (fabs(value) < 1.0) {
    display.print('m');
    maxWidth -= 1;
    value *= 1000.0;
    precision = max(0, precision-3);
  }

  // Print units.
  display.print(units);
  maxWidth -= strlen(units);

  // Leave room for negative sign if value is negative.
  if (value < 0.0) {
    maxWidth -= 1;
  }

  // Find how many digits are in value.
  int digits = ceil(log10(fabs(value)));
  if (fabs(value) < 1.0) {
    digits = 1; // Leave room for 0 when value is below 0.
  }

  // Handle if not enough width to display value, just print dashes.
  if (digits > maxWidth) {
    // Fill width with dashes (and add extra dash for negative values);
    for (int i=0; i < maxWidth; ++i) {
      display.print('-');
    }
    if (value < 0.0) {
      display.print('-');
    }
    return;
  }

  // Compute actual precision for printed value based on space left after
  // printing digits and decimal point.  Clamp within 0 to desired precision.
  int actualPrecision = constrain(maxWidth-digits-1, 0, precision);

  // Compute how much padding to add to right justify.
  int padding = maxWidth-digits-1-actualPrecision;
  for (int i=0; i < padding; ++i) {
    display.print(' ');
  }

  // Finally, print the value!
  display.print(value, actualPrecision);
}

void set_color(uint32_t color) {
  for(int i=0; i<strip.numPixels(); i++) { // For each pixel in strip...
    strip.setPixelColor(i, color);         //  Set pixel's color (in RAM)

  }
  strip.show();
#if defined(ON_BOARD_LED)
  for(int i=0; i<strip2.numPixels(); i++) { 
    strip2.setPixelColor(i, color); 
  }
  strip2.show();
#endif
}

void rainbowCycle(uint16_t color) {
    for(uint16_t i=0; i< strip.numPixels(); i++) {
      strip.setPixelColor(i, Wheel(((i * 256 / strip.numPixels()) + color) & 255));
    }
    strip.show();
#if defined(ON_BOARD_LED)
    for(uint16_t i=0; i< strip2.numPixels(); i++) {
      strip2.setPixelColor(i, Wheel(((i * 256 / strip.numPixels()) + color) & 255));
    }
    strip2.show();
#endif
}
void set_color_blocks(uint16_t block_size ) {
    uint32_t block_colors[3] = { strip.Color(255,0,0), strip.Color(0,255,0), strip.Color(0,0,255) };
    for(int i=0; i<strip.numPixels(); i++) {
      uint32_t color = block_colors[(i / block_size) % 3];
      strip.setPixelColor(i, color);
    }
    strip.show();
#if defined(ON_BOARD_LED)
    for(uint16_t i=0; i< strip2.numPixels(); i++) {
      uint32_t color = block_colors[(i / block_size) % 3];
      strip2.setPixelColor(i, color);
    }
    strip2.show();
#endif
}

void setFirstToWhite() {
    for(int i=0; i<strip.numPixels(); i++) {
      strip.setPixelColor(i, strip.Color(0,0,0));
    }
    strip.setPixelColor(0, strip.Color(255,255,255));
    strip.show();
#if defined(ON_BOARD_LED)
    for(uint16_t i=0; i< strip2.numPixels(); i++) {
      strip2.setPixelColor(i, strip2.Color(0,0,0));
    }
    strip2.show();
#endif
}

// Input a value 0 to 255 to get a color value.
// The colours are a transition r - g - b - back to r.
uint32_t Wheel(byte WheelPos) {
  WheelPos = 255 - WheelPos;
  if(WheelPos < 85) {
    return strip.Color(255 - WheelPos * 3, 0, WheelPos * 3);
  }
  if(WheelPos < 170) {
    WheelPos -= 85;
    return strip.Color(0, WheelPos * 3, 255 - WheelPos * 3);
  }
  WheelPos -= 170;
  return strip.Color(WheelPos * 3, 255 - WheelPos * 3, 0);
}

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Encoder.h>
#include <esp_now.h>
#include <WiFi.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

//-----------------------------
// Joystick Pins
//-----------------------------
const int LEFT_X = 4;
const int LEFT_Y = 5;
const int LEFT_SW = 6;

const int RIGHT_X = 1;
const int RIGHT_Y = 2;
const int RIGHT_SW = 21;

//-----------------------------
// OLED
//-----------------------------
const int SDA_PIN = 8;
const int SCL_PIN = 9;

//-----------------------------
// Rotary Encoder
//-----------------------------
const int ENC_CLK = 38;
const int ENC_DT = 39;
const int ENC_SW = 40;

Encoder encoder(ENC_CLK, ENC_DT);

long oldPosition = -999;
long position = 0;

//-----------------------------
// ESP-NOW setup
//-----------------------------
uint8_t receiverMAC[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

typedef struct ControllerData {
  int LX;
  int LY;
  int RX;
  int RY;
  bool LButton;
  bool RButton;
  long encoderPos;
  bool encoderButton;
} ControllerData;

ControllerData controllerData;
esp_now_peer_info_t peerInfo;
bool lastSendOK = true;

void onDataSent(const wifi_tx_info_t *tx_info, esp_now_send_status_t status) {
  lastSendOK = (status == ESP_NOW_SEND_SUCCESS);
}

//-----------------------------
// UI / Menu system
//-----------------------------
enum Screen {
  SCREEN_HOME,
  SCREEN_FLIGHT_MODE,
  SCREEN_TELEMETRY,
  SCREEN_CALIBRATE,
  SCREEN_ARM_CONTROL,
  SCREEN_SETTINGS
};

Screen currentScreen = SCREEN_HOME;

const char* menuItems[] = {
  "Flight Mode",
  "Telemetry",
  "Calibrate Sticks",
  "Arm Control",
  "Settings"
};
const int NUM_MENU_ITEMS = 5;
const int VISIBLE_ROWS = 5;   // how many rows fit on screen at once
const int ROW_HEIGHT = 10;
const int LIST_TOP_Y = 13;

int selectedIndex = 0;
int scrollOffset = 0;

bool isArmed = false; // placeholder until Arm Control page manages this for real

//-----------------------------
// Encoder button edge detection
//-----------------------------
bool lastEncBtnState = false;

bool encoderButtonPressedEdge(bool currentState) {
  bool edge = currentState && !lastEncBtnState;
  lastEncBtnState = currentState;
  return edge;
}

void setup() {
  Serial.begin(115200);
  Wire.begin(SDA_PIN, SCL_PIN);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED Failed");
    while (1);
  }

  pinMode(LEFT_SW, INPUT_PULLUP);
  pinMode(RIGHT_SW, INPUT_PULLUP);
  pinMode(ENC_SW, INPUT_PULLUP);

  analogReadResolution(12);

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  WiFi.mode(WIFI_STA);

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed");
    return;
  }

  esp_now_register_send_cb(onDataSent);

  memcpy(peerInfo.peer_addr, receiverMAC, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Failed to add peer");
    return;
  }
}

void loop() {
  //-----------------------------
  // Read Joysticks
  //-----------------------------
  int LX = analogRead(LEFT_X);
  int LY = analogRead(LEFT_Y);
  int RX = analogRead(RIGHT_X);
  int RY = analogRead(RIGHT_Y);

  bool LButton = !digitalRead(LEFT_SW);
  bool RButton = !digitalRead(RIGHT_SW);

  //-----------------------------
  // Rotary Encoder - raw position (still sent as channel data)
  //-----------------------------
  long newPosition = encoder.read() / 4;
  long delta = newPosition - oldPosition;

  if (newPosition != oldPosition) {
    position = newPosition;
    oldPosition = newPosition;
  }

  bool encoderButtonRaw = !digitalRead(ENC_SW);
  bool encoderPressed = encoderButtonPressedEdge(encoderButtonRaw);

  //-----------------------------
  // Menu navigation logic
  //-----------------------------
  if (currentScreen == SCREEN_HOME) {
    // Rotating encoder moves selection up/down
    if (delta > 0) {
      selectedIndex = (selectedIndex + 1) % NUM_MENU_ITEMS;
    } else if (delta < 0) {
      selectedIndex = (selectedIndex - 1 + NUM_MENU_ITEMS) % NUM_MENU_ITEMS;
    }

    // Keep selected item within visible scroll window
    if (selectedIndex < scrollOffset) {
      scrollOffset = selectedIndex;
    } else if (selectedIndex >= scrollOffset + VISIBLE_ROWS) {
      scrollOffset = selectedIndex - VISIBLE_ROWS + 1;
    }

    // Press = enter selected function
    if (encoderPressed) {
      switch (selectedIndex) {
        case 0: currentScreen = SCREEN_FLIGHT_MODE; break;
        case 1: currentScreen = SCREEN_TELEMETRY; break;
        case 2: currentScreen = SCREEN_CALIBRATE; break;
        case 3: currentScreen = SCREEN_ARM_CONTROL; break;
        case 4: currentScreen = SCREEN_SETTINGS; break;
      }
    }
  } else {
    // Any sub-page: press = back to Home
    if (encoderPressed) {
      currentScreen = SCREEN_HOME;
    }
  }

  //-----------------------------
  // Package + Send via ESP-NOW
  //-----------------------------
  controllerData.LX = LX;
  controllerData.LY = LY;
  controllerData.RX = RX;
  controllerData.RY = RY;
  controllerData.LButton = LButton;
  controllerData.RButton = RButton;
  controllerData.encoderPos = position;
  controllerData.encoderButton = encoderButtonRaw;

  esp_now_send(receiverMAC, (uint8_t *) &controllerData, sizeof(controllerData));

  //-----------------------------
  // Draw current screen
  //-----------------------------
  display.clearDisplay();

  switch (currentScreen) {
    case SCREEN_HOME:        drawHomeScreen(); break;
    case SCREEN_FLIGHT_MODE: drawPlaceholderPage("Flight Mode"); break;
    case SCREEN_TELEMETRY:   drawPlaceholderPage("Telemetry"); break;
    case SCREEN_CALIBRATE:   drawPlaceholderPage("Calibrate Sticks"); break;
    case SCREEN_ARM_CONTROL: drawPlaceholderPage("Arm Control"); break;
    case SCREEN_SETTINGS:    drawPlaceholderPage("Settings"); break;
  }

  display.display();

  delay(40);
}

//-----------------------------
// Home screen: status bar + scrollable menu
//-----------------------------
void drawHomeScreen() {
  // Status bar
  display.setCursor(0, 0);
  display.print("ARM:");
  display.print(isArmed ? "ON" : "OFF");

  display.setCursor(80, 0);
  display.print("TX:");
  display.print(lastSendOK ? "OK" : "FAIL");

  // Divider line
  display.drawLine(0, 10, SCREEN_WIDTH, 10, SSD1306_WHITE);

  // Menu list (only draw visible window)
  for (int row = 0; row < VISIBLE_ROWS; row++) {
    int itemIndex = scrollOffset + row;
    if (itemIndex >= NUM_MENU_ITEMS) break;

    int y = LIST_TOP_Y + (row * ROW_HEIGHT);
    bool isSelected = (itemIndex == selectedIndex);

    if (isSelected) {
      display.fillRect(0, y, SCREEN_WIDTH, ROW_HEIGHT, SSD1306_WHITE);
      display.setTextColor(SSD1306_BLACK);
    } else {
      display.setTextColor(SSD1306_WHITE);
    }

    display.setCursor(4, y + 1);
    display.print(menuItems[itemIndex]);
  }

  display.setTextColor(SSD1306_WHITE); // reset for next frame
}

//-----------------------------
// Placeholder for sub-pages (build these out individually next)
//-----------------------------
void drawPlaceholderPage(const char* title) {
  display.setCursor(0, 0);
  display.print(title);
  display.drawLine(0, 10, SCREEN_WIDTH, 10, SSD1306_WHITE);

  display.setCursor(0, 25);
  display.print("Coming soon...");

  display.setCursor(0, 55);
  display.print("Press encoder = Back");
}
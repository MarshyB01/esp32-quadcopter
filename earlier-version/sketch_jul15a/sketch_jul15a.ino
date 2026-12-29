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
// PASTE YOUR RECEIVER'S MAC ADDRESS HERE (from Step 0 sketch)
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

void onDataSent(const wifi_tx_info_t *tx_info, esp_now_send_status_t status) {
  Serial.print("Send status: ");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Success" : "Fail");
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

  //-----------------------------
  // ESP-NOW init
  //-----------------------------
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
  // Rotary Encoder
  //-----------------------------
  long newPosition = encoder.read() / 4;

  if (newPosition != oldPosition) {
    position = newPosition;
    oldPosition = newPosition;
  }

  bool encoderButton = !digitalRead(ENC_SW);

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
  controllerData.encoderButton = encoderButton;

  esp_err_t result = esp_now_send(receiverMAC, (uint8_t *) &controllerData, sizeof(controllerData));

  //-----------------------------
  // Serial Output (debug)
  //-----------------------------
  Serial.print("LX:");
  Serial.print(LX);
  Serial.print("  LY:");
  Serial.print(LY);
  Serial.print("  RX:");
  Serial.print(RX);
  Serial.print("  RY:");
  Serial.print(RY);
  Serial.print("  LSW:");
  Serial.print(LButton);
  Serial.print("  RSW:");
  Serial.print(RButton);
  Serial.print("  ENC:");
  Serial.print(position);
  Serial.print("  ESW:");
  Serial.print(encoderButton);
  Serial.print("  SendResult:");
  Serial.println(result == ESP_OK ? "OK" : "FAIL");

  //-----------------------------
  // OLED
  //-----------------------------
  display.clearDisplay();

  display.setCursor(0,0);
  display.print("Left");

  display.setCursor(0,10);
  display.print("X:");
  display.print(LX);

  display.setCursor(64,10);
  display.print("Y:");
  display.print(LY);

  display.setCursor(0,20);
  display.print("Btn:");
  display.print(LButton ? "ON":"OFF");

  display.setCursor(0,35);
  display.print("Right");

  display.setCursor(0,45);
  display.print("X:");
  display.print(RX);

  display.setCursor(64,45);
  display.print("Y:");
  display.print(RY);

  display.setCursor(0,55);
  display.print("B:");
  display.print(RButton ? "ON":"OFF");

  display.setCursor(70,55);
  display.print("E:");
  display.print(position);

  display.display();

  delay(40);
}
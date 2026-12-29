#include <esp_now.h>
#include <WiFi.h>

//-----------------------------
// CRSF protocol constants
//-----------------------------
#define CRSF_CHANNEL_VALUE_MIN 172
#define CRSF_CHANNEL_VALUE_MID 992
#define CRSF_CHANNEL_VALUE_MAX 1811
#define CRSF_SYNC_BYTE 0xC8
#define CRSF_FRAMETYPE_RC_CHANNELS_PACKED 0x16
#define CRSF_FRAME_SIZE 26

HardwareSerial CRSFSerial(1); // ESP32 UART1

uint16_t crsfChannels[16];
uint8_t crc8tab[256];

//-----------------------------
// CRC8 (DVB-S2, poly 0xD5) - required by CRSF spec
//-----------------------------
void crc8_init() {
  const uint8_t poly = 0xD5;
  for (int i = 0; i < 256; i++) {
    uint8_t crc = i;
    for (int j = 0; j < 8; j++) {
      crc = (crc & 0x80) ? ((crc << 1) ^ poly) : (crc << 1);
    }
    crc8tab[i] = crc;
  }
}

uint8_t crc8(const uint8_t *data, uint8_t len) {
  uint8_t crc = 0;
  for (uint8_t i = 0; i < len; i++) crc = crc8tab[crc ^ data[i]];
  return crc;
}

//-----------------------------
// Pack 16 channels (11 bits each) into 22 bytes
// (identical bit layout to SBUS payload)
//-----------------------------
void packCrsfChannels(uint16_t *ch, uint8_t *p) {
  p[0]  = (uint8_t)(ch[0] & 0x07FF);
  p[1]  = (uint8_t)((ch[0] & 0x07FF)>>8 | (ch[1] & 0x07FF)<<3);
  p[2]  = (uint8_t)((ch[1] & 0x07FF)>>5 | (ch[2] & 0x07FF)<<6);
  p[3]  = (uint8_t)((ch[2] & 0x07FF)>>2);
  p[4]  = (uint8_t)((ch[2] & 0x07FF)>>10 | (ch[3] & 0x07FF)<<1);
  p[5]  = (uint8_t)((ch[3] & 0x07FF)>>7 | (ch[4] & 0x07FF)<<4);
  p[6]  = (uint8_t)((ch[4] & 0x07FF)>>4 | (ch[5] & 0x07FF)<<7);
  p[7]  = (uint8_t)((ch[5] & 0x07FF)>>1);
  p[8]  = (uint8_t)((ch[5] & 0x07FF)>>9 | (ch[6] & 0x07FF)<<2);
  p[9]  = (uint8_t)((ch[6] & 0x07FF)>>6 | (ch[7] & 0x07FF)<<5);
  p[10] = (uint8_t)((ch[7] & 0x07FF)>>3);
  p[11] = (uint8_t)((ch[8] & 0x07FF));
  p[12] = (uint8_t)((ch[8] & 0x07FF)>>8 | (ch[9] & 0x07FF)<<3);
  p[13] = (uint8_t)((ch[9] & 0x07FF)>>5 | (ch[10] & 0x07FF)<<6);
  p[14] = (uint8_t)((ch[10] & 0x07FF)>>2);
  p[15] = (uint8_t)((ch[10] & 0x07FF)>>10 | (ch[11] & 0x07FF)<<1);
  p[16] = (uint8_t)((ch[11] & 0x07FF)>>7 | (ch[12] & 0x07FF)<<4);
  p[17] = (uint8_t)((ch[12] & 0x07FF)>>4 | (ch[13] & 0x07FF)<<7);
  p[18] = (uint8_t)((ch[13] & 0x07FF)>>1);
  p[19] = (uint8_t)((ch[13] & 0x07FF)>>9 | (ch[14] & 0x07FF)<<2);
  p[20] = (uint8_t)((ch[14] & 0x07FF)>>6 | (ch[15] & 0x07FF)<<5);
  p[21] = (uint8_t)((ch[15] & 0x07FF)>>3);
}

void sendCrsfChannels() {
  uint8_t frame[CRSF_FRAME_SIZE];
  frame[0] = CRSF_SYNC_BYTE;
  frame[1] = 24; // length = type(1) + payload(22) + crc(1)
  frame[2] = CRSF_FRAMETYPE_RC_CHANNELS_PACKED;
  packCrsfChannels(crsfChannels, &frame[3]);
  frame[25] = crc8(&frame[2], 23); // CRC over type+payload

  CRSFSerial.write(frame, CRSF_FRAME_SIZE);
}

//-----------------------------
// ESP-NOW struct (unchanged)
//-----------------------------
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

ControllerData receivedData;

unsigned long lastPacketTime = 0;
const unsigned long FAILSAFE_TIMEOUT = 500;

uint16_t mapToChannel(int value, int inMin, int inMax) {
  long mapped = map(value, inMin, inMax, CRSF_CHANNEL_VALUE_MIN, CRSF_CHANNEL_VALUE_MAX);
  return constrain(mapped, CRSF_CHANNEL_VALUE_MIN, CRSF_CHANNEL_VALUE_MAX);
}

void onDataRecv(const esp_now_recv_info *info, const uint8_t *incomingData, int len) {
  memcpy(&receivedData, incomingData, sizeof(receivedData));
  lastPacketTime = millis();

  crsfChannels[0] = mapToChannel(receivedData.RX, 0, 4095); // Roll
  crsfChannels[1] = mapToChannel(receivedData.RY, 0, 4095); // Pitch
  crsfChannels[2] = mapToChannel(receivedData.LY, 0, 4095); // Throttle
  crsfChannels[3] = mapToChannel(receivedData.LX, 0, 4095); // Yaw

  crsfChannels[4] = receivedData.LButton ? CRSF_CHANNEL_VALUE_MAX : CRSF_CHANNEL_VALUE_MIN;
  crsfChannels[5] = receivedData.RButton ? CRSF_CHANNEL_VALUE_MAX : CRSF_CHANNEL_VALUE_MIN;
  crsfChannels[6] = receivedData.encoderButton ? CRSF_CHANNEL_VALUE_MAX : CRSF_CHANNEL_VALUE_MIN;

  long encClamped = constrain(receivedData.encoderPos, -50, 50);
  crsfChannels[7] = map(encClamped, -50, 50, CRSF_CHANNEL_VALUE_MIN, CRSF_CHANNEL_VALUE_MAX);

  for (int i = 8; i < 16; i++) crsfChannels[i] = CRSF_CHANNEL_VALUE_MID;

  Serial.print("CH1:"); Serial.print(crsfChannels[0]);
  Serial.print(" CH2:"); Serial.print(crsfChannels[1]);
  Serial.print(" CH3:"); Serial.print(crsfChannels[2]);
  Serial.print(" CH4:"); Serial.println(crsfChannels[3]);
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  crc8_init();

  // CRSF: 420000 baud, 8N1, non-inverted
  CRSFSerial.begin(420000, SERIAL_8N1, D7, D6); // RX=D7, TX=D6

  for (int i = 0; i < 16; i++) crsfChannels[i] = CRSF_CHANNEL_VALUE_MID;

  WiFi.mode(WIFI_STA);
  delay(100);

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed");
    return;
  }

  esp_now_register_recv_cb(onDataRecv);

  Serial.print("Receiver MAC: ");
  Serial.println(WiFi.macAddress());
}

void loop() {
  if (millis() - lastPacketTime > FAILSAFE_TIMEOUT) {
    crsfChannels[0] = CRSF_CHANNEL_VALUE_MID;
    crsfChannels[1] = CRSF_CHANNEL_VALUE_MID;
    crsfChannels[2] = CRSF_CHANNEL_VALUE_MIN; // throttle to minimum
    crsfChannels[3] = CRSF_CHANNEL_VALUE_MID;
  }

  sendCrsfChannels();
  delay(10); // ~100Hz update rate — plenty for bench testing
}
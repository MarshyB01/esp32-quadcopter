# Custom 3D-Printed Quadcopter

A 5-inch quadcopter with a 3D-printed frame and a handheld transmitter I built. The transmitter sends stick positions over ESP-NOW to a XIAO ESP32-S3 on the drone, which passes them to the Betaflight flight controller as CRSF.

![Quadcopter](images/drone1.jpg)

![Quadcopter, second view](images/drone2.jpg)

![Quadcopter, third view](images/drone3.jpg)

![Transmitter](images/control1.jpg)

![Transmitter, second view](images/control2.jpg)

![Transmitter, third view](images/control3.jpg)

## Code
- `Esp32Controller/`: transmitter with two joysticks, a rotary encoder and an OLED menu
- `Esp32Reciever/`: ESP-NOW to CRSF bridge on the drone
- `earlier-version/sketch_jul15a/`: first transmitter version, which shows raw stick values

The menu pages other than the home screen are placeholders.

## Hardware
ESP32-S3 (transmitter), XIAO ESP32-S3 (receiver), CORVON F405 NC 50A flight controller, RS2205 2300KV motors, SSD1306 OLED

## Channels
| Channel | Control |
|---|---|
| 1, 2, 3, 4 | Roll, pitch, throttle, yaw |
| 5, 6 | Left and right stick buttons |
| 7, 8 | Encoder button, encoder position |

## Setup
1. Install the ESP32 board package and the Adafruit GFX, Adafruit SSD1306 and Encoder libraries.
2. Upload the receiver and copy the MAC address it prints into `receiverMAC` in the transmitter.
3. In Betaflight, set the receiver to serial CRSF on the UART wired to the XIAO.

**Safety:** test with the propellers off. If the link drops for 0.5 s, the receiver sets throttle to minimum but leaves the button channels as they were, so also set up Betaflight's own failsafe.

Part of [my portfolio](https://marshyb01.github.io/).

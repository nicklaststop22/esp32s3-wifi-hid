# ESP32-S3 Wi-Fi HID Console (BadUSB / Remote Macro)

Wi-Fi Access Point + native TinyUSB HID remote keyboard, mouse, consumer media control, and Ducky-style script runner for **ESP32-S3** boards (such as the Adafruit Qualia ESP32-S3 RGB666 or any ESP32-S3 with USB-OTG).

## Features

- **Native TinyUSB HID**: Emulates a USB Keyboard, Mouse, and Consumer Control (media keys) directly over ESP32-S3 USB-OTG (`USBHIDKeyboard`, `USBHIDMouse`, `USBHIDConsumerControl`).
- **Built-in Wi-Fi AP & Captive Portal**:
  - **SSID:** `ESP32-HID`
  - **Password:** `hidpassword1`
  - **Web Console:** `http://192.168.4.1` (auto-redirects via DNS captive portal)
- **Script Runner & Persistent Macro Slots**:
  - Run multi-line keystroke/macro scripts asynchronously with live line progress and an abort (`/api/stop`) endpoint.
  - Save and load up to **5 persistent macro slots** stored in NVS (`Preferences`).
- **Live Remote Control**:
  - Type text strings (`/api/text`), send quick keys (`/api/key`), or move/click/scroll the mouse (`/api/mouse`) from your phone or browser.

## Flashing (Arduino IDE)

1. Install the **esp32** board package (v3.x) in Arduino IDE.
2. Select your ESP32-S3 board and set **USB Mode** to **`USB-OTG (TinyUSB)`**.
3. Open `esp32s3_wifi_hid.ino` and upload.
4. Connect to Wi-Fi **`ESP32-HID`** (password: `hidpassword1`) and open **`http://192.168.4.1`**.

> **Note:** Intended for authorized testing, personal automation, and educational use.

## License

[MIT](LICENSE)

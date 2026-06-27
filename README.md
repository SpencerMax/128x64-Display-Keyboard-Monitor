# 128x64-Display-Keyboard-Monitor

Testing 128x64 Display for ESP32

A real-time keyboard visualizer: every key you press on your PC lights up on a 128×64 OLED display connected to an ESP32. A Python script captures keystrokes system-wide and streams them over USB serial; the ESP32 renders a QWERTY layout and highlights the active key.


---

## File Overview

```
esp32_keyboard_display.ino   ← Arduino sketch (flash to ESP32)
keyboard_sender.py           ← Python script (run on your PC)
```

---

## Setup

### 1 — Arduino IDE (ESP32 sketch)



**Install libraries** via *Tools → Manage Libraries*:

- `Adafruit SSD1306`
- `Adafruit GFX Library`

Open `esp32_keyboard_display.ino`, select the correct COM/tty port, and click **Upload**.

---

### 2 — Python script (PC side)

**Requires Python 3.7+.**

Install dependencies:

```bash
pip install pynput pyserial
```

Run the script:

```bash
# Auto-detect the ESP32 port (works on most systems)
python keyboard_sender.py

# Specify the port manually if auto-detect fails
python keyboard_sender.py COM5            # Windows
python keyboard_sender.py /dev/ttyUSB0   # Linux
python keyboard_sender.py /dev/cu.usbserial-0001  # macOS
```

The script will print detected key events to the terminal and stream them to the ESP32. Press **Esc** in any window to quit cleanly.

---

## Troubleshooting

| Symptom | Fix |
|---------|-----|
| Display stays blank / ESP32 LED blinks rapidly | Wrong I²C address — try changing `OLED_ADDRESS` to `0x3D` in the sketch |
| `Could not find ESP32 serial port` | Pass the port explicitly: `python keyboard_sender.py COM3` |
| Keys captured in one app only (macOS) | Grant **Input Monitoring** + **Accessibility** access to Terminal in *System Settings → Privacy & Security* |
| Keys not captured at all (Linux) | Run with `sudo`, or add your user to the `input` group: `sudo usermod -aG input $USER` then log out/in |
| Display shows garbage | Check SDA/SCL aren't swapped; ensure 3.3V power |
| Highlight too short / too long | Change `HIGHLIGHT_MS` at the top of the `.ino` file (default: 200 ms) |

---

## Configuration

### ESP32 sketch (`esp32_keyboard_display.ino`)

| Constant | Default | Description |
|----------|---------|-------------|
| `HIGHLIGHT_MS` | `200` | How long a key stays lit after a press (ms) |
| `OLED_ADDRESS` | `0x3C` | I²C address of the display (`0x3C` or `0x3D`) |
| `OLED_RESET` | `-1` | Reset pin (-1 = not connected) |

### Python script (`keyboard_sender.py`)

| Argument | Example | Description |
|----------|---------|-------------|
| (none) | | Auto-detect ESP32 serial port |
| port | `COM5` | Explicitly specify the serial port |

Baud rate is fixed at **115200** on both sides and must match.

---

## License

MIT — use freely, modify as needed.

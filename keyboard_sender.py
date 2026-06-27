#!/usr/bin/env python3
"""
keyboard_sender.py — PC companion for the ESP32 Keyboard Monitor
=================================================================
Captures every key press/release on this PC and forwards the events
over the USB serial port to the ESP32.

Requirements:
    pip install pynput pyserial

Usage:
    python keyboard_sender.py                  # auto-detect port
    python keyboard_sender.py COM3             # Windows
    python keyboard_sender.py /dev/ttyUSB0     # Linux
    python keyboard_sender.py /dev/cu.usbserial-0001  # macOS

The script sends lines of the form:
    PRESS:<keyname>
    RELEASE:<keyname>

Key names for special keys:
    space, backspace, enter, shift, ctrl, alt, tab, esc,
    caps_lock, minus, grave, etc.

Press Ctrl+C in the terminal to quit.
"""

import sys
import time
import threading
import serial
import serial.tools.list_ports
from pynput import keyboard


# ── Serial port auto-detection ────────────────────────────────

def find_esp32_port():
    """Heuristically find an ESP32 / CH340 / CP210x serial port."""
    KNOWN_VIDS = {
        0x10C4,  # Silicon Labs CP210x
        0x1A86,  # QinHeng CH340/CH341
        0x0403,  # FTDI
        0x303A,  # Espressif USB (native ESP32-S2/S3)
    }
    candidates = []
    for p in serial.tools.list_ports.comports():
        if p.vid in KNOWN_VIDS:
            candidates.append(p.device)
        elif p.description and any(
            kw in p.description.upper()
            for kw in ("ESP", "CH340", "CP210", "UART", "USB SERIAL")
        ):
            candidates.append(p.device)

    if candidates:
        return candidates[0]
    return None


def open_serial(port=None, baud=115200, timeout=2):
    if port is None:
        port = find_esp32_port()
    if port is None:
        print("ERROR: Could not find ESP32 serial port.")
        print("Available ports:")
        for p in serial.tools.list_ports.comports():
            print(f"  {p.device}  {p.description}")
        print("\nSpecify the port as a command-line argument, e.g.:")
        print("  python keyboard_sender.py COM3")
        sys.exit(1)

    print(f"Connecting to {port} at {baud} baud …", end=" ", flush=True)
    ser = serial.Serial(port, baud, timeout=timeout)
    time.sleep(1.5)   # let ESP32 boot after DTR toggle
    ser.reset_input_buffer()
    print("OK")
    return ser


# ── Key name normalisation ────────────────────────────────────

def key_name(key):
    """Return a clean string name for any pynput Key or KeyCode."""
    if isinstance(key, keyboard.KeyCode):
        # Regular character key
        if key.char is not None:
            return key.char.lower()
        return str(key)

    # Special / modifier key
    name = str(key).replace("Key.", "")

    ALIASES = {
        "space":        "space",
        "backspace":    "backspace",
        "enter":        "enter",
        "return":       "enter",
        "tab":          "tab",
        "esc":          "esc",
        "escape":       "esc",
        "caps_lock":    "caps",
        "shift":        "shift",
        "shift_l":      "shift",
        "shift_r":      "shift",
        "ctrl":         "ctrl",
        "ctrl_l":       "ctrl",
        "ctrl_r":       "ctrl",
        "alt":          "alt",
        "alt_l":        "alt",
        "alt_r":        "alt",
        "alt_gr":       "altgr",
        "cmd":          "win",
        "cmd_l":        "win",
        "cmd_r":        "win",
        "delete":       "del",
        "insert":       "ins",
        "home":         "home",
        "end":          "end",
        "page_up":      "pgup",
        "page_down":    "pgdn",
        "up":           "up",
        "down":         "down",
        "left":         "left",
        "right":        "right",
        "f1":  "f1",  "f2":  "f2",  "f3":  "f3",  "f4": "f4",
        "f5":  "f5",  "f6":  "f6",  "f7":  "f7",  "f8": "f8",
        "f9":  "f9",  "f10":"f10",  "f11":"f11", "f12":"f12",
        "num_lock":     "numlk",
        "scroll_lock":  "scrlk",
        "print_screen": "prtsc",
        "pause":        "pause",
        "menu":         "menu",
    }
    return ALIASES.get(name.lower(), name.lower())


# ── Main ──────────────────────────────────────────────────────

def main():
    port_arg = sys.argv[1] if len(sys.argv) > 1 else None
    ser = open_serial(port=port_arg)

    send_lock = threading.Lock()

    def send(line):
        try:
            with send_lock:
                ser.write((line + "\n").encode("utf-8"))
        except serial.SerialException as e:
            print(f"\nSerial error: {e}")

    def on_press(key):
        name = key_name(key)
        print(f"  ↓ {name}")
        send(f"PRESS:{name}")

    def on_release(key):
        name = key_name(key)
        print(f"  ↑ {name}")
        send(f"RELEASE:{name}")

        # Quit on Escape
        if key == keyboard.Key.esc:
            print("\nEsc pressed — exiting.")
            ser.close()
            return False   # stops the listener

    print("Listening for key events. Press Esc to quit.\n")
    with keyboard.Listener(on_press=on_press, on_release=on_release) as listener:
        listener.join()


if __name__ == "__main__":
    main()

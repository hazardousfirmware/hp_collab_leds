# hp-collab-leds

A Linux kernel module (`led_classdev`) that enables userspace control of the three collaboration keyboard indicator LEDs (**Answer**, **Decline**, and **Share**) on HP EliteBook laptops (verified on the **HP EliteBook x360 1030 G2**).

## Overview

On HP EliteBook models equipped with a collaboration keyboard, the top-row **Answer** (green), **Decline** (red), and **Share / Present** (white) keys send standard input scancodes out of the box on Linux, while their status LEDs remain uninitialized. Even on modern Windows 10/11 installations using HP's current UWP/Fusion driver stack, these LEDs remain inactive because HP retired the legacy Win32 CASL (`LED.State`) provider that controlled them.

This driver exposes all three LEDs as standard Linux LED class devices under `/sys/class/leds/`:

* `/sys/class/leds/hp::call_answer` — Green **Answer** key LED
* `/sys/class/leds/hp::call_decline` — Red **Decline / End Call** key LED
* `/sys/class/leds/hp::share_present` — White **Share / Present** key LED

![Answer, Decline, and Share LEDs lit on HP EliteBook x360 1030 G2](images/leds-working.jpg)

## How It Works

The driver communicates directly with the system firmware via the HP BIOS WMI interface (`5FB7F034-2C63-45E9-BE91-3D44E2C707E4`).

When an LED's `brightness` attribute is updated in `/sys/class/leds/`, the module evaluates ACPI WMI method `0x01` (`hpqBIOSInt0`) with a standard `"SECU"` (`0x55434553`) command header:

| Field | Value | Description |
| :--- | :--- | :--- |
| `signature` | `0x55434553` | `"SECU"` header signature |
| `command` | `0x0002000E` | `HPQWMI_CMD_LED` BIOS command |
| `commandtype` | `0x00000002` | `LED_SET_STATE_CMD` subtype (`dwType = 2`) |
| `datasize` | `3` | 3-byte payload length |

The 3-byte payload (`data[0..2]`) encodes the target LED bitmask and state:

* **`data[0]` (LED Bitmask):**
  * `0x01` — Call Answer (Green LED)
  * `0x02` — Call Decline (Red LED)
  * `0x04` — Share / Presentation (White LED)
  * `0x07` — All three LEDs combined
* **`data[1]` (State):**
  * `0x00` — Off
  * `0x01` — On
* **`data[2]` (Frequency):**
  * `0x00` — Default (software blinking is supported natively via Linux's `timer` LED trigger)

## Requirements

* Linux kernel headers for your running kernel (`kernel-devel` on Fedora/RHEL, `linux-headers-$(uname -r)` on Debian/Ubuntu)
* `gcc` and `make`

## Build & Usage

1. Clone this repository and build the module:
   ```bash
   make
   ```

2. Load the module:
   ```bash
   sudo insmod hp_collab_leds.ko
   ```

3. Toggle the LEDs:
   ```bash
   # Turn on all three LEDs
   echo 1 | sudo tee /sys/class/leds/hp::call_answer/brightness
   echo 1 | sudo tee /sys/class/leds/hp::call_decline/brightness
   echo 1 | sudo tee /sys/class/leds/hp::share_present/brightness

   # Blink an LED using Linux's built-in timer trigger
   echo timer | sudo tee /sys/class/leds/hp::call_answer/trigger

   # Turn off all three LEDs
   echo 0 | sudo tee /sys/class/leds/hp::call_answer/brightness
   echo 0 | sudo tee /sys/class/leds/hp::call_decline/brightness
   echo 0 | sudo tee /sys/class/leds/hp::share_present/brightness
   ```

4. Unload the module (also turns off all three LEDs):
   ```bash
   sudo rmmod hp_collab_leds
   ```

## Acknowledgments

AI assistance was used during the reverse engineering of HP's legacy CASL WMI interface and the development of this kernel module and documentation.

## License

BSD-3-Clause


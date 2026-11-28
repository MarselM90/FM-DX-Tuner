# FM-DX Tuner — Extreme DX & Live DSP LAB Edition (`v3.0.0`)

[![Release](https://img.shields.io/github/v/release/MarselM90/FM-DX-Tuner?style=flat-square&color=00d4ff)](https://github.com/MarselM90/FM-DX-Tuner/releases)
[![License: GPL-3.0](https://img.shields.io/badge/License-GPL--3.0-28f78d?style=flat-square)](LICENSE)
[![Silicon](https://img.shields.io/badge/NXP-TEF668x%20V102%20%2F%20V205%20p5.14-ffb703?style=flat-square)](#2-v205-p514-patch-support)
[![Platforms](https://img.shields.io/badge/Hardware-ESP32%20(PE5PVB)%20%7C%20STM32%20Headless%20(Konrad)-9d4edd?style=flat-square)](#pre-compiled-flashing-esp32--stm32-headless-v11)
[![Companion](https://img.shields.io/badge/Companion-FM--DX%20NextGen-38f5ff?style=flat-square)](https://github.com/MarselM90/fm-dx-nextgen)

Multi-platform microcontroller firmware for NXP radio tuners (**TEF6686 / TEF6687 / TEF6688 / TEF6689 / SAF7730 / SAF775X**), forked from **[kkonradpl/FM-DX-Tuner](https://github.com/kkonradpl/FM-DX-Tuner)** and extended for **extreme urban FM-DX**, live hardware register telemetry, **V205 `p5.14`** patch support, native **18-char RAW RDS**, and real-time **`DSP LAB`** control — 100% backward-compatible with **XDR-GTK** and **[FM-DX // NEXTGEN](https://github.com/MarselM90/fm-dx-nextgen)**.

### Verified Hardware Compatibility (Both Platforms Supported Out of the Box)
- **ESP32 TEF668X receivers (Sjef Verhoeven / PE5PVB & ESP32 DevKit V1)** — serial USB @ 115200 baud, supports both `/V102` (`p2.24`) and `/V205` (`p5.14`) automatically.
- **STM32F072 TEF668X Headless USB Tuner v1.1 (Konrad Kosmatka / FMDX.org)** — `STM32F072CBT6` + `TEF6687/V205` (`p5.14`), 55.46667 MHz crystal, native 48 kHz 16-bit digital USB I²S audio (UAC2), dual SMA antenna switch (`FM-A`/`FM-B`), rotator & LEDs.
- **AVR (`ATmega328P`)** — classic upstream target remains supported from source.

> **Copyright (C) 2023–2025 Konrad Kosmatka** — Extended DX & STM32 v3 modifications (2026) by **MarselM90**.  
> Licensed under the **GNU General Public License v3.0 or later (`GPL-3.0-or-later`)** — see [LICENSE](LICENSE).

---

## Summary of All Modifications vs Upstream (`kkonradpl/FM-DX-Tuner`)

### 1. TEF668x Silicon Compatibility & Parameter Fixes
Commands and DSP register ranges were refined and verified across both `/V102` and `/V205` tuners:

- **`/V205`-only silicon guards (fixes `/V102` degradation):**
  - `FM_Set_NoiseBlanker_Options` (Cmd 24) and `FM_Set_HighCut_Options` (Cmd 56) are now sent **exclusively on `version >= 205`**, preventing Noise Blanker performance degradation on `/V102` silicon.
  - `FM_Set_Antenna` (Cmd 12 / `V` attenuator) is guarded on `MODE_FM` for `version >= 205` — on `/V102` silicon, Cmd 12 applies only in AM mode, preventing false FM attenuation states on V102 tuners.
- **Parameter range refinements:**
  - `FM_Set_LowCut_Max` / `FM_Set_LowCut_Min`: corrected from `(1, 1)` to `(0, 120)` / `(0, 20)`.
  - `FM_Set_HighCut_Level`: adjusted from `40` to `200` (`20.0 dBµV`).
  - `LITHIO_CONFIG_FMSI` (`TEF6687`/`TEF6689`): corrected `FM_Set_Stereo_Max` to `1` and `StBandBlend_Gain` band 4 to `500`.
- **Register mask, mode callback & serial buffer fixes:**
  - `TEF668X::readQuality()`: masked status timestamp properly to 10 bits (`data.status & 0x3FF`).
  - `Tuner::cbMode()`: fixed upstream `prevStep = getStep()` typo.
  - `Dispatcher::buff_len`: increased serial command buffer from `16` to `32` bytes so multi-parameter DSP commands (such as `Jp1500,1500,236,400`) never truncate.

### 2. `V205 p5.14` Patch Support
- Added **`src/Controllers/Tuner/TEF668X/Lithio_V205_p514.hpp`** providing the newer `5.00 - p5.14` initialization patch for `/V205` tuners (`6096 B` patch + `118 B` LUT).
- Enabled by default for `/V205` chips via `#define TUNER_TEF668X_PATCH_V205_P514 1` in `ConfigTEF668X.hpp` (set to `0` to revert to `p5.12`).
- `/V102` chips continue using `Lithio_V102_p224.hpp` (`p2.24`) automatically with zero manual changes.

### 3. Live Extended Hardware Telemetry (`K` Stream) & Auto Chip Identity (`H`)
- **Extended `K` telemetry frame** (read directly from NXP `FM_Get_Quality_Data` Cmd 128 & `FM_Get_Processing_Status` Cmd 134):
  ```text
  K<usn_01>,<wam_01>,<offset_01khz>,<bw_khz>,<mod_01>,<softmute_01>,<highcut_01>,<stereo_01>,<sthiblend_01>
  ```
  Streams real **USN**, **WAM (Multipath)**, **IF Carrier Offset** (`0.1 kHz`), **Live IF Bandwidth** (`56–311 kHz`), **FM Modulation / Deviation** (`0.1%`), **SoftMute %**, **HighCut %**, **Stereo Attenuation %**, and **Stereo HiBlend %**.
- **Automatic Hardware Identity (`H`):** emitted automatically on startup (`x`) and queryable anytime with `H\n`:
  ```text
  H<name>,<version>,<fmsi>,<patch>,<minKhz>,<maxKhz>,<caps>
  ```
  - Example on `/V102`: `HTEF6686/V102,102,0,p2.24,65000,108000,4`
  - Example on `/V205` + `p5.14`: `HTEF6686/V205,205,0,p5.14,64000,108000,5`
  - `<caps>` bitmask: `bit 0 (1)` = `/V205` (`64 MHz`, FM `ATT`, `FIR HighCut`, `LowCut Fix`); `bit 1 (2)` = `FMSI` (`6687/6689`); `bit 2 (4)` = `18-char RAW RDS`.

### 4. Native 18-Char RAW RDS + Fast First-PI DX Mode
- Set `TUNER_LEGACY_RDS_MSG false` in `Config.hpp`: sends full raw 4-block RDS frames (`R<A><B><C><D><err>`) with true 2-bit per-block hardware error indicators (`A/B/C/D`), natively supported by **FM-DX NextGen** and **XDR-GTK v1.2+**.
- Added **`Fast First-PI` (`Jr1`)**: forwards first-PI RDS groups (status bit 13) immediately for faster PI lock during short tropospheric / Es DX fades.

### 5. Live Urban DX Engine (`A`, `N`, `L`, `J*` Serial Commands)
Full real-time control over TEF668x RF front-end and weak-signal DSP registers without reflashing:

| Command | Description | Response |
| :--- | :--- | :--- |
| **`H`** | Query hardware chip identity, patch, tuning bounds & capabilities | `H<name>,<ver>,<fmsi>,<patch>,<minKhz>,<maxKhz>,<caps>` |
| **`K`** | Query / stream extended hardware telemetry registers | `K<usn>,<wam>,<off>,<bw>,<mod>,<sm>,<hc>,<st>,<shb>` |
| **`A<0..3>`** *(or `A83..A92`)* | `FM_Set_RFAGC` start threshold (`0=92`, `1=89`, `2=87`, `3=84 dBµV`) — works on **both `/V102` and `/V205`** | `A<val>` + `J...` |
| **`N<0..3>`** | `FM_Set_NoiseBlanker` (`0=OFF`, `1=LOW 50%`, `2=STD 100%`, `3=MAX 150%`) | `N<mode>` + `J...` |
| **`L<0..2>`** | Apply complete DX Profile preset (`L0=STD`, `L1=URBAN`, `L2=EXTREME`) | `L<profile>` + `J...` |
| **`J`** / **`Jq`** | Read full 14-parameter DSP LAB state | `J<prof>,<agc>,<nb>,<adj>,<low>,<nom>,<atk>,<mod>,<sm>,<hc>,<hcOpt>,<lcFix>,<sthb>,<firstPi>` |
| **`Jp<adj>,<low>,<nom>,<atk>`** | `FM_Set_Bandwidth` PACS Auto-BW (`500..1500`, `500..1500`, `56..311 kHz`, `100..400`) | `J...` |
| **`Jm<400..1330>`** | `FM_Set_Bandwidth_Options` Cmd 86 modulation boost (`1280..1330` for narrow-IF DX) | `J...` |
| **`Js<0..2>`** | `FM_Set_Softmute_Max` (`0=OFF 0 dB`, `1=DX 6 dB`, `2=STD 20 dB`) | `J...` |
| **`Jh<0..4>`** | `FM_Set_Highcut_Max/Min` (`0=AUTO`, `1=OFF 15k`, `2=4.0 kHz`, `3=3.0 kHz`, `4=2.2 kHz`) | `J...` |
| **`Jf<1..3>`** *(`/V205` only)* | `FM_Set_HighCut_Options` (`1=IIR`, `2=DeEmph`, `3=FIR`) | `J...` |
| **`Jl<0..300>`** *(`/V205` only)* | `FM_Set_Lowcut_Fix` (`0=OFF`, `20..300 Hz`) | `J...` |
| **`Jb<0..1>`** | `FM_Set_StHiBlend` (`0=OFF`, `1=ON`) | `J...` |
| **`Jr<0..1>`** | `RDS Fast First-PI` (`0=OFF`, `1=ON`) | `J...` |

#### Built-in DX Profile Presets (`L0` / `L1` / `L2`)

| Profile | RF AGC | Noise Blanker | PACS (`Adj / Low / NomBW / Atk`) | Mod Boost | SoftMute | HighCut | StHiBlend | 1st-PI | V205 HC Opt |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **`L0` (`STD`)** | `92 dBµV` | `STD (100%)` | `1000 / 1000 / 236 kHz / 300` | `950` | `6 dB` | `AUTO` | `ON` | `OFF` | `IIR` |
| **`L1` (`URBAN`)** | `84 dBµV` | `OFF` | `1350 / 1350 / 151 kHz / 150` | `1280` | `OFF (0 dB)` | `AUTO` | `ON` | `ON` | `IIR` |
| **`L2` (`EXTREME`)** | `84 dBµV` | `OFF` | `1500 / 1500 / 114 kHz / 100` | `1330` | `OFF (0 dB)` | `3.0 kHz` | `OFF` | `ON` | `FIR` |

### 6. STM32F072 TEF668X Headless USB Tuner v1.1 Support (Konrad / FMDX.org)
- **Explicit `PB8` (SCL) / `PB9` (SDA) I²C pin mapping:** `presets/tef-headless/Config.hpp` defines `TUNER_I2C_SCL PB8` / `TUNER_I2C_SDA PB9` and `I2cWire.cpp` applies `Wire.setSDA()` / `Wire.setSCL()` on STM32 so Generic `STM32F072CBTx` builds never collide with `PB6` (Antenna switch) or `PB7` (RDS `DAVN`).
- **Expanded TinyUSB CDC buffers (`tusb_config.h`):** increased `CFG_TUD_CDC_TX_BUFSIZE` (`64 -> 256 B`) and `CFG_TUD_CDC_RX_BUFSIZE` (`64 -> 128 B`) so startup (`OK`/`H`/`J`) and `S`+`K`+`U` telemetry bursts never drop bytes in a single USB frame.
- **STM32duino 3.x compatibility:** switched `#include <pgmspace.h>` guards to `#if defined(ARDUINO_ARCH_AVR) || defined(ARDUINO_ARCH_STM32)` (`<avr/pgmspace.h>`).
- **Updated `presets/tef-headless/`:** enabled `TUNER_TEF668X_PATCH_V205_P514 1` (`p5.14`) and `TUNER_LEGACY_RDS_MSG false` (`18-char RAW RDS`) while preserving all Headless v1.1 hardware settings (`8 MHz HSE`, `55.46667 MHz`, `48 kHz I²S` UAC2 `+5.0 dB`, `-7.5 dB` FM offset, `FM-A`/`FM-B` on `PB6`, Rotator `PB4/PB5`, LEDs `PA15/PA8`).

---

## Pre-Compiled Flashing (ESP32 & STM32 Headless v1.1)

Ready-to-flash binaries for **both** hardware platforms are published on **[GitHub Releases](https://github.com/MarselM90/FM-DX-Tuner/releases)** as separate packages:

| Release Package | Target Hardware | Included Tools |
| :--- | :--- | :--- |
| **`FM-DX-Tuner-v3.0.0-ESP32.zip`** | **ESP32 TEF668X (Sjef Verhoeven / PE5PVB & ESP32 DevKit V1)** — V102 (`p2.24`) & V205 (`p5.14`), 9.216 MHz, 18-char RAW RDS | `FM-DX-Tuner.ino.merged.bin`, `esptool.exe`, `flash.bat`, `flash.sh` |
| **`FM-DX-Tuner-v3.0.0-STM32-Headless-v1.1.zip`** | **TEF668X Headless USB Tuner v1.1 (Konrad Kosmatka / FMDX.org)** — `STM32F072CBT6`, `TEF6687/V205` (`p5.14`), 55.46667 MHz, 48 kHz USB I²S audio, 18-char RAW RDS | `FM-DX-Tuner.ino.bin`, `FM-DX-Tuner.ino.hex`, `flash.cmd`, `flash.sh`, `tef-bootloader.exe`, `dfu-util.exe`, `README_FLASH.txt` |

### Flashing ESP32 (PE5PVB / DevKit V1)
1. Download and extract **`FM-DX-Tuner-v3.0.0-ESP32.zip`** from [Releases](https://github.com/MarselM90/FM-DX-Tuner/releases).
2. Connect your ESP32 via USB and run **`flash.bat`** (Windows) or **`./flash.sh`** (Linux) — writes `FM-DX-Tuner.ino.merged.bin` at `0x0` via `esptool`.
3. If `esptool` waits at `Connecting.....`, hold the ESP32 `BOOT` button for 1–2 seconds until flashing begins.

### Flashing STM32F072 TEF668X Headless USB Tuner v1.1 (Konrad / FMDX.org)
1. Download and extract **`FM-DX-Tuner-v3.0.0-STM32-Headless-v1.1.zip`** from [Releases](https://github.com/MarselM90/FM-DX-Tuner/releases).
2. Close any tuner software (`XDR-GTK`, `xdrd`, `FM-DX Webserver / NextGen`) and connect the tuner via USB-C.
3. **Windows:** Run **`flash.cmd`** and enter the tuner's COM port (switches to DFU automatically via `tef-bootloader.exe`, saves a full 128 KB backup, flashes, verifies byte-for-byte, and reboots).
   - *Manual DFU fallback:* unplug USB, short **`BOOT` ↔ `3V3`**, plug USB, release the short, and press **ENTER** in `flash.cmd`.
   - *Note for Intel USB 3.x xHCI on Windows:* if DFU erase/download stalls or runs very slowly, plug through a simple **USB 2.0 hub** or flash from **Linux / Raspberry Pi** using **`./flash.sh`** (~13 seconds total).
4. **Linux / Raspberry Pi:** Run `sudo ./flash.sh /dev/ttyACM0` (or `dfu-util -d 0483:df11 -a 0 -s 0x08000000:leave -D FM-DX-Tuner.ino.bin` when in DFU mode).

---

## Supported Microcontrollers & Tuners (Upstream Base)

- **Microcontrollers:** ESP32 (**Sjef Verhoeven / PE5PVB** & DevKit V1), STM32 (**Konrad Kosmatka / FMDX.org `STM32F072` Headless USB Tuner v1.1**), AVR (`ATmega328P`)
- **Tuners:**
  - **TEF668X driver:** `TEF6686`, `TEF6687` (`V102` and `V205`), `TEF6688`, `TEF6689`, `TEA685X` (not recommended)
  - **SAF7730 driver:** `XDR-F1HD` (extended modification)
  - **SAF775X driver:** Mini `SAF775X` Radio (experimental)

## Building from Source & Hardware Configuration

- Review `Config.hpp` and `ConfigTEF668X.hpp` (or predefined templates in `presets/`).
- Verify `TUNER_TEF668X_REF_CLOCK` matches your tuner crystal (e.g., `9216000` Hz for 9.216 MHz, `4000000` Hz for 4 MHz, `55466670` Hz for Headless v1.1 V205, or `0` for PE5PVB boards with a hardware clock jumper).
- Some boards require lowering `TUNER_I2C_CLOCK` from `400 kHz` to `100 kHz` if the tuner fails to initialize.
- **AVR boards (5V logic):** keep `TUNER_AVR_PULLUP false` and ensure 3.3V 10 kΩ pull-ups exist on SDA/SCL.
- **STM32 Headless USB Tuner v1.1:** copy `presets/tef-headless/Config*.hpp` into the sketch root and compile with [STM32duino](https://github.com/stm32duino) (`GENERIC_F072CBTX`, `usb=none`, `xserial=disabled`, `-Os`) + [TinyUSB 0.17.0](https://github.com/hathach/tinyusb) (see [tef-bootloader](https://github.com/kkonradpl/tef-bootloader)).

## License

GNU General Public License v3.0 or later — see [LICENSE](LICENSE).

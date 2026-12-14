# Portable Digital Gaussmeter

A compact, low-cost magnetic flux density meter built around an **ESP32-WROOM-32**, an **AH49H** linear Hall-effect sensor, a 16-bit **ADS1115** I²C ADC, and a 0.96" **SSD1306** OLED display on a custom KiCad PCB.

<p align="center">
  <img src="images/prototype-board.jpg" alt="Portable Digital Gaussmeter PCB Prototype" width="48%" />
  <img src="images/prototype-magnet-test.jpg" alt="Close-up measuring a magnet with the Hall sensor and ADS1115" width="48%" />
</p>

## How It Works

### 1. Magnetic Field Sensing (Hall Effect)
- The **AH49H** linear Hall-effect sensor (`U3`) outputs an analog voltage proportional to the magnetic flux density perpendicular to its sensing face (`V_H ∝ I · B`).
  *(Note: the KiCad schematic symbol uses the `DRV5055A2QLPGM` 3-pin Hall-sensor footprint for `U3`.)*
- On a 3.3 V supply, the AH49H sits at a quiescent zero-field voltage (`V_zero`) near **1.71 V**.
- Bringing a magnetic **South pole** near the sensor raises the output above `V_zero` (up to `V_max ≈ 2.4 V` at `+3000 G`); a **North pole** pulls it below `V_zero` (down to `V_min ≈ 1.0 V` at `-3000 G`).

### 2. Power Regulation & Signal Conditioning
- Power enters via **USB-C** (`J4`) or an external battery header (`J3`, up to 12 V) through ferrite beads (`Fe1`, `Fe2`) and decoupling capacitors into an **HT7533-1** 3.3 V linear regulator (`U1`), with `LED2` indicating a stable 3.3 V rail.
- The analog output of `U3` feeds channel `AIN0` of the **ADS1115** 16-bit ADC (`U4`), configured at `GAIN_ONE` (`±4.096 V` full-scale, `0.125 mV` per bit). Using a dedicated 16-bit I²C ADC avoids the non-linearity and noise of the ESP32's internal 12-bit ADC.

### 3. Startup Voltage Stability Check & Dynamic Zero-Field Calibration
At boot (`performVoltageStabilityCheck()` in `DigitalGaussMeter_Firmware.ino`), the ESP32 does not hardcode a fixed zero-field offset:
1. It takes **10 ADC samples** spaced `100 ms` apart (1 second total) and computes `min`, `max`, and average voltage.
2. If the peak-to-peak variation is under **1 mV** (`variation < 0.001 V`), it locks in that average as **`V_zero`**. Otherwise, it retries up to 5 times before halting with `"Supply Unstable"` on the OLED.
3. This compensates for unit-to-unit sensor tolerances and supply drift (assuming no magnet is near the sensor at power-on).

### 4. Real-Time Sampling & Gauss Conversion
In the main loop (`readAndDisplay()`):
1. The ESP32 averages **3 consecutive ADS1115 samples** (`10 ms` apart) and converts the raw count to volts (`adc_avg * 0.125 / 1000.0`).
2. Magnetic flux density is computed linearly from the AH49H transfer slope:
   ```text
   slope = (3000 - (-3000)) / (2.4 - 1.0) ≈ 4285.71 G/V
   gauss = (voltage - V_zero) * slope
   ```
3. If `voltage` exceeds `[1.0 V, 2.4 V]`, the display latches `"Voltage Out of Range!"` and turns off the indicator LED.

### 5. OLED Readout & Hysteresis Indicator LED
- The **SSD1306** OLED (`0x3C` over I²C) displays live sensor **Volts** and **Gauss** values alongside a custom magnet icon.
- **`LED1`** (on `IO19`) lights up whenever a field exceeds `V_zero ± 5 mV` (`±21.4 G`), using a **2.5 mV hysteresis band** (`V_zero ± 2.5 mV` reset threshold) so the LED does not flicker near the detection edge.

<p align="center">
  <img src="images/prototype-negative-pole.png" alt="Negative magnetic pole reading (-326.1 Gauss) with detection LED active" width="38%" />
  <img src="images/prototype-positive-pole.png" alt="Positive magnetic pole reading (+378.2 Gauss) with detection LED active" width="38%" />
</p>

## Repository Structure

- `firmware/DigitalGaussMeter_Firmware/` — ESP32 Arduino sketch (`DigitalGaussMeter_Firmware.ino`)
- `hardware/` — KiCad schematic & PCB (`emagz_new_schem.*`), USB-C symbol (`USBC_F.kicad_sym`), 3D STEP/WRL models (`packages3D/`), fabrication Gerbers (`gerber_to_order/`), and layer/assembly PDFs (`pdf/`)
- `docs/` — Case study paper (`Case Study_Portable Digital Gaussmeter.pdf`) and Bill of Materials (`emagz_new_schem_bom.xlsx`)

## Firmware Dependencies

- `Wire`
- `Adafruit_ADS1X15`
- `Adafruit_GFX`
- `Adafruit_SSD1306`

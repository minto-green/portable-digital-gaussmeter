# Portable Digital Gaussmeter

Portable magnetic flux density meter built with a linear Hall-effect sensor, 16-bit ADS1115 I²C ADC, and 128×32 SSD1306 OLED display, with custom KiCad PCB schematics, fabrication Gerbers, and Arduino/ESP32 firmware.

## Repository Structure

- `firmware/DigitalGaussMeter_Firmware/` — Arduino firmware (`DigitalGaussMeter_Firmware.ino`) using `Adafruit_ADS1X15`, `Adafruit_GFX`, and `Adafruit_SSD1306`:
  - Boot-time supply voltage stability check and dynamic zero-field baseline calibration
  - Magnetic flux density readout in Gauss (±3000 G range) on the 128×32 OLED display
  - Hysteresis-controlled threshold LED indicator on `IO19`
- `hardware/` — KiCad schematic and PCB layout (`emagz_new_schem.*`), custom USB-C symbol (`USBC_F.kicad_sym`), 3D STEP/WRL packages (`packages3D/`), fabrication Gerbers (`gerber_to_order/`), and exported layer/assembly PDFs (`pdf/`)
- `docs/` — Case study paper (`Case Study_Portable Digital Gaussmeter.pdf`) and Bill of Materials (`emagz_new_schem_bom.xlsx`)

## Firmware Dependencies

- `Wire`
- `Adafruit_ADS1X15`
- `Adafruit_GFX`
- `Adafruit_SSD1306`

---
group: Build
order: 40
---
# Room sensors for the Tab5: research

What the M5Stack Tab5 offers for plugging in air-quality and humidity sensors, which sensors fit, the published guidance for turning readings into plain words, and what a driver needs. This is research only: no driver exists yet, and nothing here has been tried on a Tab5. Every fact carries a source tag such as [S1]; the Sources section gives the exact URL or file and the date it was read (all on 6 December 2026). Anything that could not be confirmed is also listed under Unverified.

## Bottom line

- The Tab5 has one Grove style port (Port A, HY2.0-4P) on its own pins, GPIO 53 (SDA) and GPIO 54 (SCL), 5 V supply, 3.3 V logic. It does not touch the internal I2C bus, so it cannot disturb the touch panel, camera, audio codec, clock or power chips. Use it first [S1] [S2] [S5].
- The 5 V on that port is switched. It needs the IO expander at address 0x43, pin P2 ("EXT5V_EN"), set high. The board package in this repo has no feature switch for it, so a driver must set that pin itself [S1] [S4].
- The internal bus (GPIO 31 SDA, GPIO 32 SCL) already holds nine devices, including one at 0x44. That is also the default address of every SHT30 and SHT40 humidity chip, so a humidity unit on the internal bus would collide [S1] [S3] [S4].
- Smallest useful first set: one CO2 unit (Unit CO2L, Sensirion SCD41, address 0x62), which also reports temperature and humidity. Add the ENV-III unit (SHT30 plus QMP6988) when better humidity is wanted, and a PMSA003 particle sensor (serial, not I2C) after that. Details in Recommended first set.

## Connectors

All pin facts come from M5Stack's pin map [S1] checked against the schematic [S2] (pages 1 and 4 of revision B08).

| Connector | Signals | Voltage and current | Pull-ups | Clashes |
|---|---|---|---|---|
| Port A, HY2.0-4P (black, red, yellow, white) | GND, 5 V, GPIO 53, GPIO 54. M5Unified treats 53 as SDA and 54 as SCL, matching the yellow and white wires of every M5Stack I2C unit [S1] [S5] [S8] | 5 V comes from the EXT5V rail. M5Stack states no current limit. The rail is a LPW5209AB5F load switch with a 5.1 kOhm resistor on its current-set pin [S2]; the datasheet table lists 750 mA at 10 kOhm, 1050 mA at 6.8 kOhm and 2000 mA at 3.3 kOhm [S20], so about 1.4 A is a rough guess, shared with the M5-Bus and the 2.54 mm header. Signals are 3.3 V logic straight from the chip (the I/O supply pin beside them ties to 3.3 V on the schematic) [S2] | None on the board. Only an ESD array sits on the lines [S2]. The unit, or the chip's internal pull-up, must provide them | None. GPIO 53 and 54 are used by nothing else in this firmware (no match in tab5/main) and the pin map assigns them to nothing else [S1] |
| Ext.Port, 2.54 mm 10 pin header | Pin 1, 3, 4 GND; 2 SYS_VIN; 5 EXT5V; 6 3.3 V; 7 GPIO 0; 8 GPIO 1; 9 GPIO 49; 10 GPIO 50 [S2] | 5 V from the same EXT5V rail. 3.3 V from the board's main 3.3 V rail; no current figure stated. SYS_VIN is the raw input rail: do not power sensors from it | None [S2] | None found. GPIO 0 and 1 are the chip's 32 kHz crystal pins but nothing is fitted on them [S2] |
| M5-Bus, 30 pin, back | 5 V (pin 28), 3.3 V (pin 12), GPIO 16, 17, 45, 18, 19, 5, 38, 37, 7, 6, 3, 4, 2, 48, 47, 35, 51, 52 and the internal I2C on pins 17 and 18 (GPIO 31 and 32) [S1] | 5 V from EXT5V | The internal bus pull-ups | The internal I2C pins are here. GPIO 37 and 38 are the debug serial port, GPIO 35 is a boot strap pin [S1] [S2] |
| RS-485, HC1.25-6P | Pin 1 GND, pin 2 SYS_VIN, pins 3 and 4 the RS-485 pair (through 100 mA fuses), pins 5 and 6 GPIO 31 and 32 (the internal I2C) [S2] | Input rail up to 24 V | n/a | Do not plug a sensor in: the pin order is read from the schematic image, and a 24 V rail sits next to the I2C pins |
| USB Type-A host | USB data pair, 5 V switched by expander 0x44 pin P3 (USB5V_EN, BSP_USB_EN) [S1] [S4] | 5 V | n/a | The board package names the pair GPIO 20 and 19 (BSP_USB_POS, BSP_USB_NEG), but M5Stack's map gives GPIO 19 to the M5-Bus (MISO) and GPIO 20 to RS-485. The schematic labels the Type-A pair USB_HOST_DM and USB_HOST_DP on the chip's own USB pins. Treat the board package macros as unreliable [S1] [S2] [S4] |
| USB Type-C, MX1.25-4P USB, Stamp pads | Charging and flashing; Stamp pads TP4 and TP5 are the internal I2C again [S1] [S2] | n/a | n/a | Not for sensors |

Pins already taken, so a sensor must stay off them:

| Function | GPIO | Source |
|---|---|---|
| Internal I2C (touch, codec, clock, power monitor, IO expanders, IMU, camera control) | 31 SDA, 32 SCL | [S1] [S4] |
| Audio I2S | 26, 27, 28, 29, 30 | [S1] [S4] |
| Display backlight, touch interrupt | 22, 23 | [S1] [S4] |
| microSD | 39, 40, 41, 42, 43, 44 | [S1] [S4] |
| ESP32-C6 link (SDIO) | 8, 9, 10, 11, 12, 13, 14, 15 | [S1] |
| RS-485 | 20, 21, 34 | [S1] |
| Camera clock, debug serial, boot | 36, 37 and 38, 35 | [S1] [S2] |
| Free for sensors | 53, 54 (Port A); 0, 1, 49, 50 (header) | [S1] [S2] |

## I2C buses already in use

The Tab5 has one external-facing I2C bus (Port A, GPIO 53 and 54) and one internal bus. The ESP32-P4 has two general I2C controllers (SOC_HP_I2C_NUM is 2 in ESP-IDF v5.5.4, the version this firmware builds with) [S25]. The board package uses controller 1 for the internal bus (`CONFIG_BSP_I2C_NUM=1` in `tab5/sdkconfig`) [S4], so controller 0 is free for Port A.

| Bus | Pins | Devices (7-bit address) | Notes |
|---|---|---|---|
| Internal, controller 1 | SDA GPIO 31, SCL GPIO 32 | ES8388 audio codec 0x10; touch ST7123 or ST7121 0x55, or GT911 0x14 (the board package probes 0x55 first, then 0x14); RX8130CE clock 0x32; camera SC2356 0x36 (this firmware enables the sc202cs driver, also 0x36); ES7210 microphone front end 0x40; INA226 power monitor 0x41; PI4IOE5V6408 expanders 0x43 and 0x44; BMI270 motion sensor 0x68 [S1] [S3] [S4] | 2.2 kOhm pull-ups to 3.3 V (R76, R93) plus the internal pull-ups the board package turns on [S2] [S4]. The camera control lines reach the camera through a 1.8 V level shifter on the same bus; the board package hands the shared bus to the video driver (400 kHz) [S2] [S4]. The BMI270 sits behind two small transistors on the bus lines [S2]. The ES8388 and ES7210 appear as 0x20 and 0x80 in the board package because it writes the address with the read/write bit included [S4] |
| Port A, controller 0 (proposed) | SDA GPIO 53, SCL GPIO 54 | Nothing | New bus, created by the sensor code. Start at 100 kHz |

Two cautions for the internal bus. M5Stack warns that the LCD reset line on the first expander must be push-pull or open-drain while low and an input with pull-up while high, or I2C stability suffers [S1]. And 0x44 is taken by the second expander, which collides with SHT30, SHT40 and every unit built on them [S3].

How to scan without disturbing anything: create a new master bus on Port A only and probe 0x08 to 0x77 with `i2c_master_probe` (the board package itself uses that call to tell touch chips apart [S4]). Never probe the internal bus for this.

## Sensors that fit

M5Stack sells these as Grove (HY2.0-4P, PORT.A: black GND, red 5 V, yellow SDA, white SCL) or stacking units. A plain Grove cable from any of the units plugs into Port A. "Output" is what a driver would hand to the app.

| M5Stack product (SKU) | Chip | Interface | Supply | Output | Notes from M5Stack |
|---|---|---|---|---|---|
| Unit CO2 (U103) [S8] | Sensirion SCD40 | I2C 0x62 | 5 V in, 5 to 3.3 V converter on the unit | CO2 ppm, temperature, humidity | CO2 400 to 2000 ppm, accuracy +/-(50 ppm + 5% of reading); humidity 0 to 95 %RH; no interval or warm-up stated by M5Stack |
| Unit CO2L (U104) [S9] | Sensirion SCD41 | I2C 0x62 | 5 V in, LDO on the unit | CO2 ppm, temperature, humidity | CO2 400 to 5000 ppm, +/-(40 ppm + 5% of reading); supports single-shot mode; no interval or warm-up stated |
| Unit ENV-III (U001-C) [S6] | Sensirion SHT30 and QMP6988 | I2C: SHT30 0x44, QMP6988 0x70 | Not stated (Grove 5 V) | Temperature, humidity %RH, pressure Pa | SHT30 +/-0.2 C typical (0 to 65 C), +/-2 %RH; pressure 300 to 1100 hPa |
| Unit ENV-IV (U001-D) [S7] | Sensirion SHT40 and Bosch BMP280 | I2C: SHT40 0x44, BMP280 0x76 | Not stated | Temperature, humidity, pressure | +/-0.2 C, +/-1.8 %RH typical. M5Stack's store marks it end of life and points to ENV-III |
| Unit ENV-II (U001-B) [S3] | SHT30 and BMP280 | I2C 0x44 and 0x76 | Not stated | Temperature, humidity, pressure | Address list only |
| Unit Mini BPS (U090) and v1.1 (U090-B) [S3] | BMP280 (0x76); QMP6988 (0x56) in v1.1 | I2C | Not stated | Pressure | Address list only |
| Unit Mini TVOC/eCO2 (U088) [S10] | Sensirion SGP30 | I2C 0x58 | Not stated | TVOC ppb (0 to 60000), eCO2 ppm (400 to 60000); this is an estimate from hydrogen and ethanol, not measured CO2 | 1 Hz sampling; accuracy listed as 15% |
| Unit ENV-Pro (U169) [S11] | Bosch BME688 | I2C 0x77 | Not stated | Temperature, humidity, pressure, gas resistance; M5Stack names VOC, CO2 equivalent and IAQ as supported measurements | Gas scan 10.8 s standard speed; how to turn the gas reading into an index is not on the page |
| Module Air Quality (M134) [S12] and PM2.5 Kit (K023, with an SHT20 base) [S12] | Plantower PMSA003 | M5Stack's pages name no interface. M5Stack's own ESPHome page reads it as a serial device at 9600 baud [S12]; Plantower's manual documents serial only [S18] | 5 V | PM1.0, PM2.5, PM10 in ug/m3 (and particle counts) | A stacking module for the M5-Bus, not a Grove unit. 0.3 um smallest particle; PM2.5 effective range 0 to 500 ug/m3 |

Not a fit: Air Quality v1.1 (K131-V11) is a whole device with a Sensirion SEN55 and SCD40 inside, not a unit you plug in [S13].

Not found on M5Stack's docs: any M5Stack unit built on the Sensirion SGP40 or on the ScioSense ENS160 (with or without an AHT21). A search of docs.m5stack.com, M5Stack's I2C table [S3] and its store turned up neither. Third-party Grove or breakout boards exist (for example Seeed's Grove VOC sensor with the SGP40), but their exact product pages were not fetched, so treat them as unverified. The SGP40 and ENS160 are still covered below because the owner asked for their guidance bands.

### Vendor limits for each chip

All of these are the chip makers' numbers for the bare chip, not the M5Stack unit.

| Chip | Address | Supply (chip) | Update or conversion time | Warm-up | Checksum | Clock stretching | Source |
|---|---|---|---|---|---|---|---|
| SCD40, SCD41 | 0x62 | 2.4 to 5.5 V. Peak 205 mA at 3.3 V, 137 mA at 5 V; 15 mA average at 3.3 V, 5 s mode | New value every 5 s; low-power mode about 30 s; SCD41 single shot 5 s per measurement. A read with no new data gets a NACK | Ready 30 ms after power-up. Datasheet gives no separate warm-up time | CRC-8, polynomial 0x31, start 0xFF | Not mentioned in the datasheet | [S14] |
| SHT30 (SHT3x-DIS) | 0x44 (0x45 with the other pin setting) | 2.15 to 5.5 V | Measurement 15.5 ms maximum at high repeatability | Ready 1 ms after power-up | Same CRC-8 | Supported, but only when you pick a clock-stretching command (0x2C06). The no-stretch command 0x2400 returns NACK until ready | [S15] |
| SHT40 (SHT4x) | 0x44 (0x45 or 0x46 on other part numbers) | 1.08 to 3.6 V | 8.3 ms maximum at high repeatability, 1.6 ms low | Ready 1 ms after power-up | Same CRC-8 | Not supported; NACK while busy | [S16] |
| SGP30 | 0x58 | 1.62 to 1.98 V on the chip (the unit must regulate; not stated by M5Stack) | One read per second, 12 ms maximum | 15 s after init returns fixed values (400 ppm, 0 ppb) | CRC-8, same settings | Not mentioned | [S17] |
| SGP40 | 0x59 | 1.7 V power-up threshold; 2.6 mA at 3.3 V | One raw read per second, result after 30 ms | VOC algorithm: fast adaptation for the first 1.5 h, starts at "typical" | CRC-8, same settings | Not mentioned | [S19] [S21] |
| ENS160 | 0x52 (address pin low) or 0x53 (high) | Core 1.71 to 1.98 V, I/O 1.71 to 3.6 V (a breakout board needs its own regulator) | Not checked | 3 minutes warm-up after power-on; first hour of use is "initial start-up" with weaker readings | Not checked | Not checked | [S22] |
| BMP280 | 0x76 (SDO low) or 0x77 (SDO high) | 1.71 to 3.6 V | 6.4 ms maximum at 1x oversampling | 2 ms start-up | None | Not mentioned | [S23] |
| BME280 | 0x76 or 0x77, chip id 0x60 | 1.71 to 3.6 V | See datasheet table | Not checked | None | Not checked | [S24] |
| PMSA003 | UART, no address | 4.5 to 5.5 V, 5 V typical. Active current 100 mA maximum, standby 200 uA maximum. Data pins are 3.3 V | Stable mode one frame per 2.3 s; fast mode 200 to 800 ms when readings change. Total response time 10 s or less | Stable data at least 30 s after waking from sleep (fan spin-up) | 16-bit sum of the first 30 bytes | n/a | [S18] |

## Published guidance for plain-words bands

These are the numbers behind the bands. The "suggested wording" column is a proposal made for this page, not text any agency published.

| Measure | Published band | Source | Suggested wording |
|---|---|---|---|
| CO2 | ScioSense (the ENS160 maker) rates CO2 or eCO2: 400 to 600 excellent, 600 to 800 good, 800 to 1000 fair, 1000 to 1500 poor, above 1500 bad (ventilation required) [S22] | [S22] | Fresh, Good, Fair, Stuffy, Poor |
| CO2 | German Federal Environment Agency (UBA) guide values of 2008, still in its list dated 4 July 2022: under 1000 ppm harmless, 1000 to 2000 conspicuous (ventilate, check airing habits), over 2000 unacceptable [S28] | [S28] | Use the 1000 and 2000 lines as the "Stuffy" and "Poor" edges |
| PM2.5 | WHO 2021 guideline: 5 ug/m3 yearly average and 15 ug/m3 for a 24-hour average. Interim targets for the 24-hour value: 75, 50, 37.5, 25 [S26]. UBA applies the 15 ug/m3 daily value to home interiors without indoor dust sources [S28] | [S26] [S28] | Under 15: Good |
| PM2.5 | US EPA Air Quality Index, breakpoints from 2024, in ug/m3: 0.0 to 9.0 Good; 9.1 to 35.4 Moderate; 35.5 to 55.4 Unhealthy for Sensitive Groups; 55.5 to 125.4 Unhealthy; 125.5 to 225.4 Very Unhealthy; 225.5 and above Hazardous [S27] | [S27] | Good, Moderate, Unhealthy for some, Unhealthy, Very unhealthy, Hazardous |
| VOC index (SGP40) | Sensirion defines a 1 to 500 scale. 100 is the average gas mix of the last 24 hours in that room. Above 100 is a deterioration, below 100 an improvement. It is relative, not a concentration. The algorithm starts at 100 ("typical") and adapts for the first 1.5 h [S19] [S21] | [S19] [S21] | Below 100: Fresher than usual. Near 100: Normal. Above 100: Worse than usual. Sensirion publishes no finer numeric bands, so any split above 100 is a Paddy choice |
| VOC (ENS160) | The ENS160 gives a 1 to 5 index based on the German UBA rating (Table 6 of its datasheet). The table is an image and could not be read as text [S22] | [S22] | Unverified |
| Relative humidity | US EPA: keep indoor humidity below 60 %RH, ideally 30 to 50 %RH [S29] | [S29] | Dry below 30, Comfortable 30 to 50, Humid 50 to 60, Too humid above 60 |

Two cautions. The EPA AQI breakpoints are for 24-hour averages and the WHO value is a 24-hour value, so a live reading needs a rolling average before it gets an AQI word. And the CO2 bands are written for ventilation decisions in occupied rooms; the SCD40 data sheet specifies accuracy only from 400 ppm up [S14].

## Notes for a driver on a board with little free RAM

About 26 KB of internal RAM is free in this firmware. None of these chips needs a big buffer. The largest read is 9 bytes (SCD4x) or 32 bytes (PMSA003). The shared helper for the I2C chips is one CRC-8 function and a "send a 16-bit command, wait, read N words" routine.

| Chip | Smallest sequence | Buffer |
|---|---|---|
| SCD41 and SCD40 | Once: write 0x21B1 (start periodic). Then every 5 s: write 0xE4B8 (data ready), wait 1 ms, read 3 bytes (data is ready when the low 11 bits are not zero), then write 0xEC05, wait 1 ms, read 9 bytes: CO2 word, temperature word, humidity word, each followed by a CRC byte. CO2 ppm = word 0. Temperature C = -45 + 175 x word1 / 65535. Humidity %RH = 100 x word2 / 65535. To stop: 0x3F86, then wait 500 ms before any other command [S14] | 9 bytes |
| SHT40 | Write 0xFD, wait 10 ms, read 6 bytes: temperature word, CRC, humidity word, CRC. Temperature C = -45 + 175 x t / 65535. Humidity %RH = -6 + 125 x rh / 65535, limited to 0 to 100 [S16] | 6 bytes |
| SHT30 | Write 0x24 0x00 (high repeatability, no clock stretching), wait 16 ms, read 6 bytes. The conversion formula is drawn as an image in the datasheet and was not read; it is believed to match the SHT40 scale for temperature and 100 x rh / 65535 for humidity [S15] | 6 bytes |
| BMP280 | Once: read 24 bytes of calibration from 0x88. Each time: write 0x25 to register 0xF4 (temperature 1x, pressure 1x, forced mode), wait 7 ms, burst read 6 bytes from 0xF7. Compensation uses the datasheet's integer formulas. Check the chip id register 0xD0 reads 0x58. No CRC [S23] | 24 plus 6 bytes |
| SGP30 | Once: write 0x2003. Then every 1 s: write 0x2008, wait 12 ms, read 6 bytes (CO2 equivalent then TVOC, each with CRC). Save the baseline (0x2015) now and then if it should survive a power cycle [S17] | 6 bytes |
| SGP40 | Every 1 s: write 0x26 0x0F plus the humidity and temperature words with CRC (0x80 0x00 0xA2 0x66 0x66 0x93 for the defaults), wait 30 ms, read 3 bytes. Feed the raw value and the humidity and temperature from the SHT to Sensirion's Gas Index Algorithm (open source C code on Sensirion's GitHub) [S19] [S21] | 3 bytes plus the algorithm's state (size not measured here) |
| ENS160 | Write operating-mode register 0x10 to standard, then read DEVICE_STATUS 0x20, DATA_AQI 0x21, TVOC 0x22 (2 bytes) and eCO2 0x24 (2 bytes). Check the validity bits in the status register before trusting values [S22] | Under 8 bytes |
| PMSA003 | UART 9600 baud, 8N1. Active mode needs no command: read the 32-byte frame that starts 0x42 0x4D; the length field is 28; the last two bytes equal the sum of the first 30. PM2.5 is the word at bytes 6 and 7 (standard particle, CF=1) and bytes 12 and 13 (atmospheric). The manual says CF=1 values are for the factory, so use the atmospheric ones in a room. Passive mode: 0x42 0x4D 0xE2 0x00 0x00 0x01 0x71 asks for a frame; sleep is 0x42 0x4D 0xE4 0x00 0x00 0x01 0x73 and wake is 0x42 0x4D 0xE4 0x00 0x01 0x01 0x74 (check bytes worked out from the manual's "add all bytes" rule) [S18] | 32 bytes |

PMSA003 and the UART. The ESP-IDF UART driver in v5.5.4 refuses to install unless the receive buffer is larger than the hardware FIFO, and the ESP32-P4 FIFO is 128 bytes, so the driver needs at least a 129 byte ring buffer in internal RAM (in practice 256) [S25]. A frame takes about 33 ms to arrive at 9600 baud, and a 256 byte ring holds about eight frames, so a task that wakes every second should read all waiting bytes and keep only the newest valid frame. The sensor needs 5 V, so on this board it must be wired to Port A or the header with the EXT5V switch on, and its TX goes to a free GPIO that works as UART RX (any of 53, 54, 49, 50, 0, 1 should work through the pin matrix; not tried here).

Risks:

- Clock stretching. Avoid it: use SHT30 command 0x2400, not 0x2C06. The ESP-IDF I2C master has a `scl_wait_us` timeout for stretching [S25], but the other chips here do not stretch (SHT40) or do not say (SCD4x).
- Waiting for conversion. The SHT chips and SCD4x answer NACK when data is not ready. Do not poll in a tight loop; wait the stated time.
- Two chips at 0x44. SHT30 and SHT40 share the address and different command sets. Only fit one humidity unit per bus, and never put either on the internal bus.
- Bus sharing with the camera. The camera control lines are on the internal bus, which is why the plan above keeps all sensors on Port A. If a future design must share the internal bus, take the same bus lock the video driver uses and keep each transfer short; this was not tested.
- Power. The Port A 5 V is off until expander 0x43 pin P2 goes high. Turn it on once at start with the shared expander handle (`bsp_io_expander_init()`); the board package does not [S4]. An SCD4x draws up to 137 mA at 5 V at the chip, and a PMSA003 fan up to 100 mA, so check the rail with both fitted.
- Pull-ups. Port A has none on the board [S2]. Each M5Stack unit very likely has its own, but no unit page states it, so check on the bench. Two units on one cable double up and are fine at 100 kHz.
- Self heating. The SCD4x datasheet carries a temperature offset command for the unit's own heat. Prefer the SHT chip for room temperature and humidity when both are present [S14].

## Recommended first set

1. Unit CO2L (SCD41, U104) on Port A. One chip, one address (0x62), one 9 byte read, and it covers the two numbers the owner asked about first: CO2, plus temperature and humidity as a rough second opinion. It has the wider range (up to 5000 ppm) than the SCD40 unit [S9] [S14].
2. Unit ENV-III (SHT30 plus QMP6988, U001-C) next, because the SCD4x humidity is only +/-6 %RH typical [S14] while the SHT30 is +/-2 %RH [S6], and ENV-IV is end of life. Both fit on Port A with a Grove splitter or a second bus on header pins 9 and 10 (GPIO 49 and 50). Addresses 0x62, 0x44 and 0x70 do not collide.
3. A PMSA003 particle sensor after that. It is the only thing here that sees smoke and dust, but it is serial, needs the 5 V switch and a bigger UART buffer, and M5Stack sells it only as an M5-Bus module.

Skip VOC at first. M5Stack sells no SGP40 or ENS160 unit; its SGP30 unit gives an estimate, and the SGP40 index needs the SHT chip, a 1.5 hour learning period and a state structure. It is the largest piece of work for the least certain output.

## Unverified

- Current limit of the Port A, header and M5-Bus 5 V rail (M5Stack states none; 1.4 A is an interpolation from a datasheet table and a resistor value read from a schematic image).
- Whether the EXT5V switch is on or off after reset (no source read), and the exact pin order of the RS-485 connector (read from the schematic image).
- That each M5Stack unit has its own I2C pull-ups and a 3.3 V regulator (the CO2 and CO2L pages say they convert 5 V; the ENV, TVOC and ENV-Pro pages say nothing).
- The interface of M5Stack's PMSA003 module (inferred from M5Stack's ESPHome page and Plantower's manual; no M5Stack product page names it). The I2C variant of the part is called PMSA003I; its address was not checked.
- The SHT30 conversion formulas (drawn as images in the datasheet).
- Datasheet details not read: the QMP6988 chip itself, BME280 timing, ENS160 data register error handling, ENS160 Table 6, BME688 gas-index method, ASHRAE Standard 62.1 CO2 guidance (paywalled, not fetched).
- Third-party SGP40 and ENS160 boards: no product page was fetched.
- Size of the Sensirion gas index algorithm state in RAM.
- Whether any M5Stack unit's own SCD4x current draw fits the rail with other sensors fitted (not stated).
- The SGP30 chip needs 1.62 to 1.98 V; how the M5Stack unit powers it is not stated.
- The BSP's GPIO 19 and 20 macros for USB host and what the Type-A port really uses.

## Sources

All pages and files were read on 6 December 2026. Datasheet versions are those of the copies read.

| Tag | What | Where |
|---|---|---|
| S1 | M5Stack Tab5 product page: specifications, pin map, M5-Bus table, screen reset note | https://docs.m5stack.com/en/core/Tab5 |
| S2 | Tab5 schematic, revision B08, five page images (the PDF could not be text-extracted, so the page images were read) | https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/Tab5_Schematics_PDF.pdf and https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1132/sch_tab5_b08_page_01.webp (pages 01 to 05) |
| S3 | M5Stack product I2C address index (Tab5 bus list, unit addresses) | https://docs.m5stack.com/en/product_i2c_addr |
| S4 | Board package and firmware in this repo | `tab5/bsp_override/m5stack_tab5/include/bsp/m5stack_tab5.h`, `src/bsp_i2c.c`, `src/bsp_camera.c`, `src/bsp_display.c`, `src/bsp_feature_en.c`, `src/bsp_io_expander.c`, `src/bsp_audio.c`, `tab5/sdkconfig`, `tab5/sdkconfig.defaults`, `tab5/managed_components/espressif__esp_cam_sensor/sensors/sc202cs/include/sc202cs.h` |
| S5 | M5Unified pin table (Tab5 external I2C pins 53 and 54) | https://github.com/m5stack/M5Unified/blob/master/src/M5Unified.inl |
| S6 | Unit ENV-III | https://docs.m5stack.com/en/unit/envIII |
| S7 | Unit ENV-IV, and its store page marked end of life | https://docs.m5stack.com/en/unit/Unit_ENV-IV and https://shop.m5stack.com/products/env-iv-unit-with-temperature-humidity-air-pressure-sensor-sht40-bmp280 |
| S8 | Unit CO2 | https://docs.m5stack.com/en/unit/co2 |
| S9 | Unit CO2L | https://docs.m5stack.com/en/unit/co2L |
| S10 | Unit Mini TVOC/eCO2 | https://docs.m5stack.com/en/unit/tvoc |
| S11 | Unit ENV-Pro | https://docs.m5stack.com/en/unit/ENV%20Pro%20Unit |
| S12 | PM2.5 Kit, Module Air Quality, and the kit's ESPHome page | https://docs.m5stack.com/en/base/pm2.5 , https://docs.m5stack.com/en/module/PM2.5%20AIR%20QUALITY%20KIT%20(Excluding%20Core) , https://docs.m5stack.com/en/homeassistant/devices/pm2_5_air_quality_kit_sht30 |
| S13 | Air Quality v1.1 | https://docs.m5stack.com/en/core/Air_Quality_v1.1 |
| S14 | Sensirion SCD4x datasheet, version 1.7, April 2025 | https://sensirion.com/resource/datasheet/scd4x |
| S15 | Sensirion SHT3x-DIS datasheet, version 7, December 2022 | https://sensirion.com/file/datasheet_sht3x_digital |
| S16 | Sensirion SHT4x datasheet, version 7.3 | https://sensirion.com/media/documents/33FD6951/6A7C10A0/HT_DS_Datasheet_SHT4x_V7.3.pdf |
| S17 | Sensirion SGP30 datasheet, version 1.0, May 2020 | https://sensirion.com/file/datasheet_sgp30 |
| S18 | Plantower PMSA003 series manual V2.6, 2018 (mirror copy) | https://www.smart-prototyping.com/image/data/digikey/101962/PMSA003%20series%20data%20manua_English_V2.6.pdf |
| S19 | Sensirion SGP40 datasheet, version 1.2, February 2022 | https://sensirion.com/file/datasheet_sgp40 |
| S20 | LowPower Semiconductor LPW5209-07 datasheet, September 2021 (mirror copy) | https://uploadcdn.oneyac.com/upload/document/1693788208062_2131.pdf |
| S21 | Sensirion "SGP40 VOC Index for Experts", version 1.1, August 2020 (mirror copy) | https://cdn.sparkfun.com/assets/e/9/3/f/e/GAS_AN_SGP40_VOC_Index_for_Experts_D1.pdf |
| S22 | ScioSense ENS160 datasheet, version 1.3, 29 March 2023 | https://www.sciosense.com/wp-content/uploads/2023/12/ENS160-Datasheet.pdf |
| S23 | Bosch BMP280 datasheet, revision 1.26 | https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmp280-ds001.pdf |
| S24 | Bosch BME280 datasheet, revision 1.24 | https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bme280-ds002.pdf |
| S25 | ESP-IDF v5.5.4 source on the build machine: `components/esp_driver_uart/src/uart.c` (rx buffer check), `components/soc/esp32p4/include/soc/soc_caps.h` (UART FIFO 128, 2 general I2C controllers), `components/esp_driver_i2c/include/driver/i2c_master.h` (`scl_wait_us`) | local file, `/Users/jessetorres/esp/esp-idf` |
| S26 | WHO global air quality guidelines 2021, Table 0.1 | https://iris.who.int/server/api/core/bitstreams/551b515e-2a32-4e1a-a58c-cdaecd395b19/content |
| S27 | US EPA fact sheet on the 2024 PM NAAQS and AQI breakpoints | https://www.epa.gov/system/files/documents/2024-02/pm-naaqs-air-quality-index-fact-sheet.pdf |
| S28 | German Federal Environment Agency (UBA), hygienic guide values for indoor air, as of 4 July 2022 | https://www.umweltbundesamt.de/system/files/medien/4031/bilder/dateien/hygienische_leitwerte_0.pdf |
| S29 | US EPA mold course, chapter 9 (humidity target) | https://www.epa.gov/mold/mold-course-chapter-9 |

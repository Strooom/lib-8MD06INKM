# 8-MD-06INKM Driver

Driver for Futaba chip-in-glass VFD displays like the **8-MD-06INKM** : 8 digits of 5x7 dots, the controller is built
into the glass. Displays with the same controller and up to 16 digits work too, eg. the 16 digit modules with 5 pins
(GND, VCC, CS, SDI, CLK).

Reference : [8-MD-06INKM.pdf](../docs/8-MD-06INKM.pdf), Futaba specification. Page numbers below are those of that
document. These displays are often sold as "M66004" : that Mitsubishi chip has a different command set, its datasheet
does not apply.

To make this driver platform independent (STM32, ESP32, Arduino, etc) it has no built-in SPI driver. At initialisation
you give it a function `spiWriteBytes` from your application, which sends one message to the display.

## Usage

```cpp
#include <md06inkm.hpp>

md06inkm display;

// >= 2 ms after power on or after a reset pulse
display.initialise(spiWriteBytes, 8);
display.showString(0, "HELLO");
display.setBrightness(120);
```

Several displays : one `md06inkm` object per display, each with its own `spiWriteBytes` that drives the CS of that
display.

## API

All functions return `false`, and send nothing, when they are called before `initialise` or with an invalid argument.

| Function                                                        | What it does                                                                                   |
| --------------------------------------------------------------- | ---------------------------------------------------------------------------------------------- |
| `initialise(spiWriteBytes, nmbrOfDigits, bitOrder, digitOrder)` | Sets all registers, clears the display and the custom characters, switches it on. 1..16 digits. Brightness : 240. |
| `setNmbrOfDigits(nmbrOfDigits)`                                 | 1..16. Digits no longer used are blanked.                                                      |
| `setBrightness(brightness)`                                     | 0..240 (/ 255). The display gives 240 for anything above, so more is refused.                  |
| `setLights(mode)`                                               | `lights::normal` or `lights::allOff` (blank, eg. to blink). The RAM is kept.                   |
| `setStandby(standby)`                                           | `true` : display off, low power. `false` : normal operation.                                   |
| `showString(position, text, length)`                            | Shows `length` characters from `position` on. Position 0 is the leftmost digit.                |
| `showString(position, text)`                                    | Same, for a null terminated `text`.                                                            |
| `showCharacterCode(position, code)`                             | Shows any code of the character table (p. 4-13), eg. 0..7 for a custom character.              |
| `defineCharacter(index, columns)`                               | Custom character 0..7 : 5 bytes, `columns[0]` is the left column, bit 0 the top row, bit 6 the bottom row. |
| `clear()`                                                       | Blanks all digits.                                                                             |
| `refresh()`                                                     | Sends all settings, custom characters and text again (see below).                              |

- `showString` : text that runs past the last digit is cut off. The part that fits is shown and the result is
  `false`. Printable ASCII (`0x20..0x7E`) is shown as is, any other character as a blank : it never selects a custom
  character by accident. Use `showCharacterCode` for those, and for the other characters of the table (`0x80..0xFF`).
- `bitOrder::msbFirst` : for an SPI that can only send the MSB first. The driver then reverses the bits of each byte.
- `digitOrder::rightToLeft` : for a display where grid 1G is the rightmost digit.
- `refresh()` : the display cannot be read back, and Futaba advises to send all commands again regularly against
  noise (p. 4-15). The driver keeps a copy of what it sent (the text, the custom characters and the settings) and
  `refresh()` sends it all again : eg. once a minute. `initialise` does the same, so a display that kept its RAM while
  the MCU restarted is set completely.
- All segments on (the lamp test of other controllers) exists, but the datasheet says not to use it on this display
  (p. 4-12) : the driver does not offer it.

## The spiWriteBytes function

```cpp
void spiWriteBytes(const uint8_t* data, uint32_t length);
```

It sends one complete message, of 1 to 17 bytes, to the display. The display needs (p. 4-1, 4-3) :

1. CS low, then >= 1 µs before the first clock edge (tCS-CP)
2. the `length` bytes, **LSB first**, **SPI mode 3** (clock idles high, data read on the rising edge), clock
   **<= 500 kHz**, eg. 250 kHz
3. **>= 2 µs between two bytes** (tDOFF) : so one byte per SPI transfer, not all bytes in one transfer
4. **>= 1 µs** after the last clock edge (tCP-CS), then CS high
5. CS high >= 1 µs before the next message (tCSW)

The logic supply of the display is **3.0 .. 3.6 V** (p. 2) : CS, CLK and DA come straight from a 3.3 V MCU, no level
shifter. A high level must be >= 0.8 x VDD.

The driver cannot check any of this : verify it once per platform with a logic analyser.

### Example : Arduino (Seeed XIAO SAMD21)

Proven on an 8-MD-06INKM and a 16 digit module. CS on D7, the hardware SPI on D8 (SCK) and D10 (MOSI).

```cpp
#include <SPI.h>

constexpr uint8_t vfdCsPin{7};
const SPISettings vfdSpiSettings(250000, LSBFIRST, SPI_MODE3);

void spiWriteBytes(const uint8_t* data, uint32_t length) {
    SPI.beginTransaction(vfdSpiSettings);
    digitalWrite(vfdCsPin, LOW);
    delayMicroseconds(1);        // tCS-CP
    for (uint32_t index = 0; index < length; index++) {
        SPI.transfer(data[index]);
        delayMicroseconds(2);        // tDOFF
    }
    delayMicroseconds(1);        // tCP-CS
    digitalWrite(vfdCsPin, HIGH);
    SPI.endTransaction();
    delayMicroseconds(1);        // tCSW
}

// in setup() : CS high before the SPI starts
pinMode(vfdCsPin, OUTPUT);
digitalWrite(vfdCsPin, HIGH);
SPI.begin();
```

### Example : STM32 HAL

SPI configured as master, transmit only, `CLKPolarity = SPI_POLARITY_HIGH`, `CLKPhase = SPI_PHASE_2EDGE`,
`FirstBit = SPI_FIRSTBIT_LSB`, prescaler for <= 500 kHz. CS on a GPIO output, high at start-up. `delayMicroseconds` is
the application's own microsecond delay, eg. on the DWT cycle counter.

```cpp
void spiWriteBytes(const uint8_t* data, uint32_t length) {
    HAL_GPIO_WritePin(VFD_CS_GPIO_Port, VFD_CS_Pin, GPIO_PIN_RESET);
    delayMicroseconds(1);        // tCS-CP
    for (uint32_t index = 0; index < length; index++) {
        HAL_SPI_Transmit(&hspi1, const_cast<uint8_t*>(&data[index]), 1, HAL_MAX_DELAY);
        delayMicroseconds(2);        // tDOFF
    }
    delayMicroseconds(1);        // tCP-CS
    HAL_GPIO_WritePin(VFD_CS_GPIO_Port, VFD_CS_Pin, GPIO_PIN_SET);
    delayMicroseconds(1);        // tCSW
}
```

## Reset

Displays with a RESET pin (eg. the 8-MD-06INKM) : the pin may be tied high, the display then resets itself at power on.
When the MCU drives it : low for >= 10 µs, then wait >= 2 ms before the first message (p. 4-16). After a reset the
display is blank and all lights are off until `initialise`.

## Character set

`0x00..0x07` are the custom characters, `0x20..0x7E` ASCII, `0x7F..0xFF` other symbols and katakana (p. 4-13). The
additional outputs per digit (ADRAM) and the universal timing (URAM) are not supported : the 8-MD-06INKM uses neither.

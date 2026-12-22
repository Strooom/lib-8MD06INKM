// ###########################################################
// ### Author : Pascal Roobrouck aka. Strooom              ###
// ### License CC BY-NC-SA 4.0                             ###
// ###########################################################

#pragma once
#include <cstdint>

// Driver for a Futaba chip-in-glass VFD, eg. the 8-MD-06INKM : the controller is built into the glass. Platform
// independent : it never touches hardware, it sends every message through the spiWriteBytes function the application
// gives it at initialise. See md06inkm.md. One object per display.

class md06inkm {
  public:
    // Sends one complete message to the display : CS low, the bytes LSB first in SPI mode 3 at <= 500 kHz with >= 2 µs
    // between two bytes, >= 1 µs after the last byte, CS high. See md06inkm.md for the full contract.
    using spiWriteBytesFunction = void (*)(const uint8_t* data, uint32_t length);

    enum class bitOrder : uint8_t {
        lsbFirst,        // the SPI sends LSB first, as the display expects
        msbFirst         // the SPI can only send MSB first : the driver reverses the bits of every byte
    };

    enum class digitOrder : uint8_t {
        leftToRight,        // grid 1G is the leftmost digit
        rightToLeft         // grid 1G is the rightmost digit
    };

    enum class lights : uint8_t {
        normal,        // show the contents of the RAM
        allOff         // all segments off, eg. to blink. All segments on exists, but the datasheet forbids it.
    };

    static constexpr uint8_t maxNmbrOfDigits{16};
    static constexpr uint8_t maxBrightness{240};               // 0..240 / 255, higher values give 240 too
    static constexpr uint8_t nmbrOfCustomCharacters{8};        // character codes 0..7
    static constexpr uint8_t customCharacterWidth{5};          // 5 columns, bit 0 = top row .. bit 6 = bottom row

    bool initialise(spiWriteBytesFunction spiWriteBytes, uint8_t nmbrOfDigits, bitOrder theBitOrder = bitOrder::lsbFirst, digitOrder theDigitOrder = digitOrder::leftToRight);
    bool isInitialised() const { return spiWriteBytes != nullptr; }
    uint8_t getNmbrOfDigits() const { return nmbrOfDigits; }

    bool setNmbrOfDigits(uint8_t newNmbrOfDigits);        // 1..16
    bool setBrightness(uint8_t newBrightness);            // 0..240
    bool setLights(lights mode);
    bool setStandby(bool standby);        // true : display off, low power. false : normal operation.

    bool showString(uint8_t position, const char* text, uint8_t length);                     // position 0 = leftmost digit
    bool showString(uint8_t position, const char* text);                                     // null terminated text
    bool showCharacterCode(uint8_t position, uint8_t code);                                  // any code, eg. 0..7 for a custom character
    bool defineCharacter(uint8_t index, const uint8_t columns[customCharacterWidth]);        // index 0..7
    bool clear();
    bool refresh();        // sends all settings, custom characters and text again, eg. every minute against noise

#ifndef unitTesting
  private:
#endif
    // Opcodes : the first byte of a message, datasheet p. 4-4
    enum class command : uint8_t { dcram_data_write = 0x20, cgram_data_write = 0x40, adram_data_write = 0x60, uram_data_write = 0x80, display_timing_set = 0xE0, dimming_set = 0xE4, display_light_set = 0xE8, standby_mode_set = 0xEC };

    // The parameter in the lower bits of the first byte
    static constexpr uint8_t dcramAddressMask{0x1F};
    static constexpr uint8_t cgramAddressMask{0x07};
    static constexpr uint8_t displayTimingMask{0x0F};        // F3..F0, UV and F6..F4 stay 0 : no universal timing
    static constexpr uint8_t lightsOff{0x02};                // LS = 1, HS = 0
    static constexpr uint8_t standbyOn{0x01};                // ST = 1
    static constexpr uint8_t cgramColumnMask{0x7F};          // 7 rows, bit 7 is not used

    static constexpr uint32_t maxMessageLength{1 + maxNmbrOfDigits};        // DCRAM write : command + 16 characters
    static constexpr uint8_t blankCharacter{0x20};

    // Encoding : pure functions, no hardware
    static uint8_t dcramDataWriteCommand(uint8_t address);
    static uint8_t cgramDataWriteCommand(uint8_t index);
    static uint8_t displayTimingParameter(uint8_t nmbrOfDigits);
    static uint8_t displayLightCommand(lights mode);
    static uint8_t standbyCommand(bool standby);
    static uint8_t characterCode(char character);
    static uint8_t reverseBits(uint8_t data);
    uint8_t dcramAddress(uint8_t position) const;

    void sendCommand(uint8_t commandByte);
    void sendCommand(uint8_t commandByte, uint8_t parameter);
    void sendMessage(uint8_t* message, uint32_t length);
    void sendCustomCharacter(uint8_t index);
    void sendDcram(uint8_t firstAddress, uint8_t length);

    spiWriteBytesFunction spiWriteBytes{nullptr};
    uint8_t nmbrOfDigits{0};
    uint8_t brightness{maxBrightness};
    lights theLights{lights::normal};
    bool inStandby{false};
    bitOrder theBitOrder{bitOrder::lsbFirst};
    digitOrder theDigitOrder{digitOrder::leftToRight};

    // Copies of what is in the display's RAM, the display cannot be read back : for refresh()
    uint8_t dcram[maxNmbrOfDigits]{};        // by DCRAM address
    uint8_t cgram[nmbrOfCustomCharacters][customCharacterWidth]{};
};

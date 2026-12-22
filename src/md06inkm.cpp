// ###########################################################
// ### Author : Pascal Roobrouck aka. Strooom              ###
// ### License CC BY-NC-SA 4.0                             ###
// ###########################################################

#include "md06inkm.hpp"

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

// The display may have kept its RAM from before (eg. the MCU restarted but the display did not) : so every setting, the
// custom characters and the DCRAM are sent, through refresh().
bool md06inkm::initialise(spiWriteBytesFunction newSpiWriteBytes, uint8_t newNmbrOfDigits, bitOrder newBitOrder, digitOrder newDigitOrder) {
    if ((newSpiWriteBytes == nullptr) || (newNmbrOfDigits == 0) || (newNmbrOfDigits > maxNmbrOfDigits)) {
        return false;
    }
    spiWriteBytes = newSpiWriteBytes;
    nmbrOfDigits  = newNmbrOfDigits;
    theBitOrder   = newBitOrder;
    theDigitOrder = newDigitOrder;
    brightness    = maxBrightness;
    theLights     = lights::normal;
    inStandby     = false;
    for (uint8_t address = 0; address < maxNmbrOfDigits; address++) {
        dcram[address] = blankCharacter;
    }
    for (uint8_t index = 0; index < nmbrOfCustomCharacters; index++) {
        for (uint8_t column = 0; column < customCharacterWidth; column++) {
            cgram[index][column] = 0;
        }
    }
    return refresh();
}

// Order from the datasheet flowchart p. 4-15 : display timing, dimming, display data, then the lights on. Standby last,
// as the display may still be in standby from before the MCU restarted.
bool md06inkm::refresh() {
    if (!isInitialised()) {
        return false;
    }
    sendCommand(static_cast<uint8_t>(command::display_timing_set), displayTimingParameter(nmbrOfDigits));
    sendCommand(static_cast<uint8_t>(command::dimming_set), brightness);
    for (uint8_t index = 0; index < nmbrOfCustomCharacters; index++) {
        sendCustomCharacter(index);
    }
    sendDcram(0, maxNmbrOfDigits);
    sendCommand(displayLightCommand(theLights));
    sendCommand(standbyCommand(inStandby));
    return true;
}

// The digits that are no longer used are blanked, so they are blank again when the number of digits grows
bool md06inkm::setNmbrOfDigits(uint8_t newNmbrOfDigits) {
    if (!isInitialised() || (newNmbrOfDigits == 0) || (newNmbrOfDigits > maxNmbrOfDigits)) {
        return false;
    }
    nmbrOfDigits = newNmbrOfDigits;
    sendCommand(static_cast<uint8_t>(command::display_timing_set), displayTimingParameter(nmbrOfDigits));
    if (nmbrOfDigits < maxNmbrOfDigits) {
        for (uint8_t address = nmbrOfDigits; address < maxNmbrOfDigits; address++) {
            dcram[address] = blankCharacter;
        }
        sendDcram(nmbrOfDigits, maxNmbrOfDigits - nmbrOfDigits);
    }
    return true;
}

bool md06inkm::setBrightness(uint8_t newBrightness) {
    if (!isInitialised() || (newBrightness > maxBrightness)) {
        return false;
    }
    brightness = newBrightness;
    sendCommand(static_cast<uint8_t>(command::dimming_set), brightness);
    return true;
}

bool md06inkm::setLights(lights mode) {
    if (!isInitialised()) {
        return false;
    }
    theLights = mode;
    sendCommand(displayLightCommand(theLights));
    return true;
}

bool md06inkm::setStandby(bool standby) {
    if (!isInitialised()) {
        return false;
    }
    inStandby = standby;
    sendCommand(standbyCommand(inStandby));
    return true;
}

// One DCRAM write message : the start address, then the characters, the display increments the address itself.
// Text that does not fit is cut off : the part that fits is shown and the result is false.
bool md06inkm::showString(uint8_t position, const char* text, uint8_t length) {
    if (!isInitialised() || (text == nullptr) || (position >= nmbrOfDigits)) {
        return false;
    }
    const uint8_t available = nmbrOfDigits - position;
    const bool fits         = (length <= available);
    if (!fits) {
        length = available;
    }
    if (length == 0) {
        return true;
    }
    for (uint8_t index = 0; index < length; index++) {
        dcram[dcramAddress(position + index)] = characterCode(text[index]);
    }
    // Right to left : the last character is at the lowest address
    const uint8_t firstAddress = (theDigitOrder == digitOrder::leftToRight) ? position : static_cast<uint8_t>(nmbrOfDigits - position - length);
    sendDcram(firstAddress, length);
    return fits;
}

bool md06inkm::showString(uint8_t position, const char* text) {
    if (text == nullptr) {
        return false;
    }
    // Counting stops after maxNmbrOfDigits + 1 characters : enough to know whether the text fits
    uint8_t length{0};
    while ((length <= maxNmbrOfDigits) && (text[length] != '\0')) {
        length++;
    }
    return showString(position, text, length);
}

// Any code of the character table, datasheet p. 4-13 : 0..7 are the custom characters, 0x20.. the built-in ones
bool md06inkm::showCharacterCode(uint8_t position, uint8_t code) {
    if (!isInitialised() || (position >= nmbrOfDigits)) {
        return false;
    }
    const uint8_t address = dcramAddress(position);
    dcram[address]        = code;
    sendDcram(address, 1);
    return true;
}

// columns[0] is the leftmost column, bit 0 of a column is the top row, bit 6 the bottom row. Datasheet p. 4-6, p. 8.
bool md06inkm::defineCharacter(uint8_t index, const uint8_t columns[customCharacterWidth]) {
    if (!isInitialised() || (index >= nmbrOfCustomCharacters) || (columns == nullptr)) {
        return false;
    }
    for (uint8_t column = 0; column < customCharacterWidth; column++) {
        cgram[index][column] = columns[column] & cgramColumnMask;
    }
    sendCustomCharacter(index);
    return true;
}

// All 16 DCRAM addresses, also those beyond nmbrOfDigits
bool md06inkm::clear() {
    if (!isInitialised()) {
        return false;
    }
    for (uint8_t address = 0; address < maxNmbrOfDigits; address++) {
        dcram[address] = blankCharacter;
    }
    sendDcram(0, maxNmbrOfDigits);
    return true;
}

// ---------------------------------------------------------------------------
// Encoding, datasheet p. 4-4 .. 4-12
// ---------------------------------------------------------------------------

uint8_t md06inkm::dcramDataWriteCommand(uint8_t address) { return static_cast<uint8_t>(command::dcram_data_write) | (address & dcramAddressMask); }

uint8_t md06inkm::cgramDataWriteCommand(uint8_t index) { return static_cast<uint8_t>(command::cgram_data_write) | (index & cgramAddressMask); }

// F3..F0 = number of digits - 1 : 0 = 1G only .. 15 = 1G..16G. UV = 0 : no universal timing. Datasheet p. 4-9.
uint8_t md06inkm::displayTimingParameter(uint8_t nmbrOfDigits) { return static_cast<uint8_t>(nmbrOfDigits - 1) & displayTimingMask; }

uint8_t md06inkm::displayLightCommand(lights mode) {
    const uint8_t setting = (mode == lights::allOff) ? lightsOff : 0x00;
    return static_cast<uint8_t>(command::display_light_set) | setting;
}

uint8_t md06inkm::standbyCommand(bool standby) { return static_cast<uint8_t>(command::standby_mode_set) | (standby ? standbyOn : 0x00); }

// The printable ASCII characters are the same in the character ROM. Anything else is shown as a blank, so it never
// selects one of the custom characters 0x00..0x07 by accident : use showCharacterCode() for those.
uint8_t md06inkm::characterCode(char character) {
    const uint8_t code = static_cast<uint8_t>(character);
    if ((code < 0x20) || (code > 0x7E)) {
        return blankCharacter;
    }
    return code;
}

uint8_t md06inkm::reverseBits(uint8_t data) {
    uint8_t result{0};
    for (uint8_t bit = 0; bit < 8; bit++) {
        result = static_cast<uint8_t>(result << 1) | (data & 0x01U);
        data >>= 1;
    }
    return result;
}

uint8_t md06inkm::dcramAddress(uint8_t position) const {
    if (theDigitOrder == digitOrder::leftToRight) {
        return position;
    }
    return static_cast<uint8_t>(nmbrOfDigits - 1 - position);
}

// ---------------------------------------------------------------------------
// Transport
// ---------------------------------------------------------------------------

void md06inkm::sendCommand(uint8_t commandByte) { sendMessage(&commandByte, 1); }

void md06inkm::sendCommand(uint8_t commandByte, uint8_t parameter) {
    uint8_t message[2]{commandByte, parameter};
    sendMessage(message, sizeof(message));
}

void md06inkm::sendMessage(uint8_t* message, uint32_t length) {
    if (theBitOrder == bitOrder::msbFirst) {
        for (uint32_t index = 0; index < length; index++) {
            message[index] = reverseBits(message[index]);
        }
    }
    spiWriteBytes(message, length);
}

void md06inkm::sendCustomCharacter(uint8_t index) {
    uint8_t message[1 + customCharacterWidth];
    message[0] = cgramDataWriteCommand(index);
    for (uint8_t column = 0; column < customCharacterWidth; column++) {
        message[1 + column] = cgram[index][column];
    }
    sendMessage(message, sizeof(message));
}

// DCRAM addresses firstAddress .. firstAddress + length - 1, from the copy in dcram[]
void md06inkm::sendDcram(uint8_t firstAddress, uint8_t length) {
    uint8_t message[maxMessageLength];
    message[0] = dcramDataWriteCommand(firstAddress);
    for (uint8_t index = 0; index < length; index++) {
        message[1 + index] = dcram[firstAddress + index];
    }
    sendMessage(message, 1U + length);
}

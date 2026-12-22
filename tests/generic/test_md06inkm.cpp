#include <unity.h>
#include <cstring>
#include <md06inkm.hpp>

// ---------------------------------------------------------------------------
// Fake spiWriteBytes : records every message, and which display it was for
// ---------------------------------------------------------------------------

namespace {

struct message {
    uint8_t display;
    uint8_t data[32];
    uint32_t length;
};

constexpr uint32_t maxMessages{64};
message messages[maxMessages];
uint32_t nmbrOfMessages{0};

void record(uint8_t display, const uint8_t* data, uint32_t length) {
    TEST_ASSERT_LESS_THAN_UINT32(maxMessages, nmbrOfMessages);
    TEST_ASSERT_LESS_OR_EQUAL_UINT32(sizeof(messages[0].data), length);
    messages[nmbrOfMessages].display = display;
    messages[nmbrOfMessages].length  = length;
    memcpy(messages[nmbrOfMessages].data, data, length);
    nmbrOfMessages++;
}

void fakeSpiWriteBytesA(const uint8_t* data, uint32_t length) { record(0, data, length); }
void fakeSpiWriteBytesB(const uint8_t* data, uint32_t length) { record(1, data, length); }

void clearLog() { nmbrOfMessages = 0; }

// A single command byte
void expectCommand(uint32_t index, uint8_t expected) {
    TEST_ASSERT_LESS_THAN_UINT32(nmbrOfMessages, index);
    TEST_ASSERT_EQUAL_UINT32(1, messages[index].length);
    TEST_ASSERT_EQUAL_HEX8(expected, messages[index].data[0]);
}

// A command byte and its parameter byte
void expectCommand(uint32_t index, uint8_t expectedCommand, uint8_t expectedParameter) {
    TEST_ASSERT_LESS_THAN_UINT32(nmbrOfMessages, index);
    TEST_ASSERT_EQUAL_UINT32(2, messages[index].length);
    TEST_ASSERT_EQUAL_HEX8(expectedCommand, messages[index].data[0]);
    TEST_ASSERT_EQUAL_HEX8(expectedParameter, messages[index].data[1]);
}

// A DCRAM write : command byte with the address, then the character codes
void expectDcramWrite(uint32_t index, uint8_t address, const char* characters) {
    TEST_ASSERT_LESS_THAN_UINT32(nmbrOfMessages, index);
    const uint32_t length = static_cast<uint32_t>(strlen(characters));
    TEST_ASSERT_EQUAL_UINT32(1 + length, messages[index].length);
    TEST_ASSERT_EQUAL_HEX8(0x20 | address, messages[index].data[0]);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(reinterpret_cast<const uint8_t*>(characters), &messages[index].data[1], length);
}

// A CGRAM write : command byte with the index, then 5 columns
void expectCgramWrite(uint32_t index, uint8_t characterIndex, const uint8_t columns[5]) {
    TEST_ASSERT_LESS_THAN_UINT32(nmbrOfMessages, index);
    TEST_ASSERT_EQUAL_UINT32(6, messages[index].length);
    TEST_ASSERT_EQUAL_HEX8(0x40 | characterIndex, messages[index].data[0]);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(columns, &messages[index].data[1], 5);
}

constexpr const char* sixteenBlanks{"                "};
constexpr uint8_t emptyCharacter[5]{0, 0, 0, 0, 0};

// The 13 messages of initialise() and refresh() with all defaults
void expectRefresh(uint8_t displayTiming, uint8_t brightness, const char* dcram, uint8_t lightsCommand, uint8_t standbyCommand) {
    TEST_ASSERT_EQUAL_UINT32(13, nmbrOfMessages);
    expectCommand(0, 0xE0, displayTiming);
    expectCommand(1, 0xE4, brightness);
    for (uint8_t index = 0; index < 8; index++) {
        expectCgramWrite(2 + index, index, emptyCharacter);
    }
    expectDcramWrite(10, 0, dcram);
    expectCommand(11, lightsCommand);
    expectCommand(12, standbyCommand);
}

}        // namespace

void setUp() { clearLog(); }
void tearDown() {}

// ---------------------------------------------------------------------------
// Encoding, against the datasheet p. 4-4 .. 4-12
// ---------------------------------------------------------------------------

void test_opcodes() {
    TEST_ASSERT_EQUAL_HEX8(0x20, static_cast<uint8_t>(md06inkm::command::dcram_data_write));
    TEST_ASSERT_EQUAL_HEX8(0x40, static_cast<uint8_t>(md06inkm::command::cgram_data_write));
    TEST_ASSERT_EQUAL_HEX8(0x60, static_cast<uint8_t>(md06inkm::command::adram_data_write));
    TEST_ASSERT_EQUAL_HEX8(0x80, static_cast<uint8_t>(md06inkm::command::uram_data_write));
    TEST_ASSERT_EQUAL_HEX8(0xE0, static_cast<uint8_t>(md06inkm::command::display_timing_set));
    TEST_ASSERT_EQUAL_HEX8(0xE4, static_cast<uint8_t>(md06inkm::command::dimming_set));
    TEST_ASSERT_EQUAL_HEX8(0xE8, static_cast<uint8_t>(md06inkm::command::display_light_set));
    TEST_ASSERT_EQUAL_HEX8(0xEC, static_cast<uint8_t>(md06inkm::command::standby_mode_set));
}

void test_dcramDataWriteCommand() {
    TEST_ASSERT_EQUAL_HEX8(0x20, md06inkm::dcramDataWriteCommand(0));
    TEST_ASSERT_EQUAL_HEX8(0x25, md06inkm::dcramDataWriteCommand(5));
    TEST_ASSERT_EQUAL_HEX8(0x2F, md06inkm::dcramDataWriteCommand(15));
    TEST_ASSERT_EQUAL_HEX8(0x37, md06inkm::dcramDataWriteCommand(23));        // the DCRAM has 24 addresses
    TEST_ASSERT_EQUAL_HEX8(0x20, md06inkm::dcramDataWriteCommand(32));        // masked, never changes the opcode
}

void test_cgramDataWriteCommand() {
    TEST_ASSERT_EQUAL_HEX8(0x40, md06inkm::cgramDataWriteCommand(0));
    TEST_ASSERT_EQUAL_HEX8(0x47, md06inkm::cgramDataWriteCommand(7));
    TEST_ASSERT_EQUAL_HEX8(0x40, md06inkm::cgramDataWriteCommand(8));        // masked
}

void test_displayTimingParameter() {
    TEST_ASSERT_EQUAL_HEX8(0x00, md06inkm::displayTimingParameter(1));
    TEST_ASSERT_EQUAL_HEX8(0x07, md06inkm::displayTimingParameter(8));        // 8-MD-06INKM, datasheet p. 4-9
    TEST_ASSERT_EQUAL_HEX8(0x0F, md06inkm::displayTimingParameter(16));
}

void test_displayLightCommand() {
    TEST_ASSERT_EQUAL_HEX8(0xE8, md06inkm::displayLightCommand(md06inkm::lights::normal));
    TEST_ASSERT_EQUAL_HEX8(0xEA, md06inkm::displayLightCommand(md06inkm::lights::allOff));        // LS = 1, HS = 0
}

void test_standbyCommand() {
    TEST_ASSERT_EQUAL_HEX8(0xEC, md06inkm::standbyCommand(false));
    TEST_ASSERT_EQUAL_HEX8(0xED, md06inkm::standbyCommand(true));
}

void test_characterCode() {
    TEST_ASSERT_EQUAL_HEX8(0x20, md06inkm::characterCode(' '));
    TEST_ASSERT_EQUAL_HEX8(0x41, md06inkm::characterCode('A'));
    TEST_ASSERT_EQUAL_HEX8(0x7E, md06inkm::characterCode('~'));
    // Not printable ASCII : blank, never one of the custom characters 0..7
    TEST_ASSERT_EQUAL_HEX8(0x20, md06inkm::characterCode('\0'));
    TEST_ASSERT_EQUAL_HEX8(0x20, md06inkm::characterCode('\x07'));
    TEST_ASSERT_EQUAL_HEX8(0x20, md06inkm::characterCode('\x1F'));
    TEST_ASSERT_EQUAL_HEX8(0x20, md06inkm::characterCode('\x7F'));
    TEST_ASSERT_EQUAL_HEX8(0x20, md06inkm::characterCode(static_cast<char>(0xE9)));
}

void test_reverseBits() {
    TEST_ASSERT_EQUAL_HEX8(0x00, md06inkm::reverseBits(0x00));
    TEST_ASSERT_EQUAL_HEX8(0x80, md06inkm::reverseBits(0x01));
    TEST_ASSERT_EQUAL_HEX8(0x07, md06inkm::reverseBits(0xE0));
    TEST_ASSERT_EQUAL_HEX8(0x37, md06inkm::reverseBits(0xEC));
    TEST_ASSERT_EQUAL_HEX8(0xFF, md06inkm::reverseBits(0xFF));
}

// ---------------------------------------------------------------------------
// initialise
// ---------------------------------------------------------------------------

void test_initialise_16digits() {
    md06inkm display;
    TEST_ASSERT_TRUE(display.initialise(fakeSpiWriteBytesA, 16));
    TEST_ASSERT_TRUE(display.isInitialised());
    TEST_ASSERT_EQUAL_UINT8(16, display.getNmbrOfDigits());
    expectRefresh(0x0F, 240, sixteenBlanks, 0xE8, 0xEC);
}

// The sequence proven on the 8-MD-06INKM : E0 07, E4, 20 + blanks, E8, EC
void test_initialise_8digits() {
    md06inkm display;
    TEST_ASSERT_TRUE(display.initialise(fakeSpiWriteBytesA, 8));
    TEST_ASSERT_EQUAL_UINT8(8, display.getNmbrOfDigits());
    expectRefresh(0x07, 240, sixteenBlanks, 0xE8, 0xEC);
}

void test_initialise_invalid() {
    md06inkm display;
    TEST_ASSERT_FALSE(display.initialise(nullptr, 16));
    TEST_ASSERT_FALSE(display.initialise(fakeSpiWriteBytesA, 0));
    TEST_ASSERT_FALSE(display.initialise(fakeSpiWriteBytesA, 17));
    TEST_ASSERT_FALSE(display.isInitialised());
    TEST_ASSERT_EQUAL_UINT32(0, nmbrOfMessages);
}

// A second initialise starts again from the defaults : the RAM copies and the settings are reset
void test_initialise_again() {
    md06inkm display;
    const uint8_t block[5]{0x7F, 0x7F, 0x7F, 0x7F, 0x7F};
    display.initialise(fakeSpiWriteBytesA, 16);
    display.showString(0, "OLD");
    display.defineCharacter(3, block);
    display.setBrightness(10);
    display.setLights(md06inkm::lights::allOff);
    display.setStandby(true);
    clearLog();

    TEST_ASSERT_TRUE(display.initialise(fakeSpiWriteBytesA, 8));
    expectRefresh(0x07, 240, sixteenBlanks, 0xE8, 0xEC);
}

void test_notInitialised() {
    md06inkm display;
    const uint8_t columns[5]{};
    TEST_ASSERT_FALSE(display.setNmbrOfDigits(16));
    TEST_ASSERT_FALSE(display.setBrightness(3));
    TEST_ASSERT_FALSE(display.setLights(md06inkm::lights::allOff));
    TEST_ASSERT_FALSE(display.setStandby(true));
    TEST_ASSERT_FALSE(display.showString(0, "A", 1));
    TEST_ASSERT_FALSE(display.showString(0, "A"));
    TEST_ASSERT_FALSE(display.showCharacterCode(0, 0x41));
    TEST_ASSERT_FALSE(display.defineCharacter(0, columns));
    TEST_ASSERT_FALSE(display.clear());
    TEST_ASSERT_FALSE(display.refresh());
    TEST_ASSERT_EQUAL_UINT32(0, nmbrOfMessages);
}

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

void test_setNmbrOfDigits() {
    md06inkm display;
    display.initialise(fakeSpiWriteBytesA, 16);
    display.showString(0, "0123456789ABCDEF");
    clearLog();

    TEST_ASSERT_TRUE(display.setNmbrOfDigits(12));
    TEST_ASSERT_EQUAL_UINT8(12, display.getNmbrOfDigits());
    TEST_ASSERT_EQUAL_UINT32(2, nmbrOfMessages);
    expectCommand(0, 0xE0, 0x0B);
    expectDcramWrite(1, 12, "    ");        // the digits no longer used

    clearLog();
    TEST_ASSERT_TRUE(display.setNmbrOfDigits(16));
    TEST_ASSERT_EQUAL_UINT32(1, nmbrOfMessages);        // nothing to blank
    expectCommand(0, 0xE0, 0x0F);

    clearLog();
    TEST_ASSERT_FALSE(display.setNmbrOfDigits(0));
    TEST_ASSERT_FALSE(display.setNmbrOfDigits(17));
    TEST_ASSERT_EQUAL_UINT32(0, nmbrOfMessages);
    TEST_ASSERT_EQUAL_UINT8(16, display.getNmbrOfDigits());
}

void test_setBrightness() {
    md06inkm display;
    display.initialise(fakeSpiWriteBytesA, 16);
    clearLog();

    TEST_ASSERT_TRUE(display.setBrightness(0));
    TEST_ASSERT_TRUE(display.setBrightness(50));
    TEST_ASSERT_TRUE(display.setBrightness(240));
    TEST_ASSERT_FALSE(display.setBrightness(241));
    TEST_ASSERT_FALSE(display.setBrightness(255));
    TEST_ASSERT_EQUAL_UINT32(3, nmbrOfMessages);
    expectCommand(0, 0xE4, 0);
    expectCommand(1, 0xE4, 50);
    expectCommand(2, 0xE4, 240);
}

void test_setLights() {
    md06inkm display;
    display.initialise(fakeSpiWriteBytesA, 16);
    clearLog();

    TEST_ASSERT_TRUE(display.setLights(md06inkm::lights::allOff));
    TEST_ASSERT_TRUE(display.setLights(md06inkm::lights::normal));
    expectCommand(0, 0xEA);
    expectCommand(1, 0xE8);
}

void test_setStandby() {
    md06inkm display;
    display.initialise(fakeSpiWriteBytesA, 16);
    clearLog();

    TEST_ASSERT_TRUE(display.setStandby(true));
    TEST_ASSERT_TRUE(display.setStandby(false));
    expectCommand(0, 0xED);
    expectCommand(1, 0xEC);
}

// ---------------------------------------------------------------------------
// Text and custom characters
// ---------------------------------------------------------------------------

void test_showString() {
    md06inkm display;
    display.initialise(fakeSpiWriteBytesA, 16);
    clearLog();

    TEST_ASSERT_TRUE(display.showString(0, "HELLO", 5));
    TEST_ASSERT_TRUE(display.showString(3, "Hi"));
    TEST_ASSERT_TRUE(display.showString(0, "0123456789ABCDEF"));
    TEST_ASSERT_EQUAL_UINT32(3, nmbrOfMessages);
    expectDcramWrite(0, 0, "HELLO");
    expectDcramWrite(1, 3, "Hi");
    expectDcramWrite(2, 0, "0123456789ABCDEF");
}

void test_showString_notPrintable() {
    md06inkm display;
    display.initialise(fakeSpiWriteBytesA, 16);
    clearLog();

    TEST_ASSERT_TRUE(display.showString(0, "A\tB\x01", 4));
    expectDcramWrite(0, 0, "A B ");
}

void test_showString_cutOff() {
    md06inkm display;
    display.initialise(fakeSpiWriteBytesA, 8);
    clearLog();

    TEST_ASSERT_FALSE(display.showString(0, "0123456789"));        // shows what fits
    TEST_ASSERT_FALSE(display.showString(6, "ABC", 3));
    TEST_ASSERT_FALSE(display.showString(0, "a text much longer than sixteen characters"));
    TEST_ASSERT_TRUE(display.showString(0, "01234567"));        // exactly fits
    TEST_ASSERT_EQUAL_UINT32(4, nmbrOfMessages);
    expectDcramWrite(0, 0, "01234567");
    expectDcramWrite(1, 6, "AB");
    expectDcramWrite(2, 0, "a text m");
    expectDcramWrite(3, 0, "01234567");
}

void test_showString_invalid() {
    md06inkm display;
    display.initialise(fakeSpiWriteBytesA, 8);
    clearLog();

    TEST_ASSERT_FALSE(display.showString(0, nullptr, 3));
    TEST_ASSERT_FALSE(display.showString(0, nullptr));
    TEST_ASSERT_FALSE(display.showString(8, "A"));        // past the last digit
    TEST_ASSERT_EQUAL_UINT32(0, nmbrOfMessages);

    TEST_ASSERT_TRUE(display.showString(2, "", 0));        // nothing to show
    TEST_ASSERT_TRUE(display.showString(2, ""));
    TEST_ASSERT_EQUAL_UINT32(0, nmbrOfMessages);
}

void test_showString_rightToLeft() {
    md06inkm display;
    display.initialise(fakeSpiWriteBytesA, 8, md06inkm::bitOrder::lsbFirst, md06inkm::digitOrder::rightToLeft);
    clearLog();

    // Left to right on the display "ABC....." = 8G, 7G, 6G : the last character goes to the lowest address
    TEST_ASSERT_TRUE(display.showString(0, "ABC"));
    expectDcramWrite(0, 5, "CBA");
    TEST_ASSERT_TRUE(display.showString(5, "XYZ"));
    expectDcramWrite(1, 0, "ZYX");
    TEST_ASSERT_FALSE(display.showString(6, "123"));
    expectDcramWrite(2, 0, "21");
}

void test_showCharacterCode() {
    md06inkm display;
    display.initialise(fakeSpiWriteBytesA, 8);
    clearLog();

    TEST_ASSERT_TRUE(display.showCharacterCode(0, 0x00));         // custom character 0
    TEST_ASSERT_TRUE(display.showCharacterCode(7, 0xB0));         // any code of the character table
    TEST_ASSERT_FALSE(display.showCharacterCode(8, 0x41));        // past the last digit
    TEST_ASSERT_EQUAL_UINT32(2, nmbrOfMessages);
    TEST_ASSERT_EQUAL_UINT32(2, messages[0].length);
    TEST_ASSERT_EQUAL_HEX8(0x20, messages[0].data[0]);
    TEST_ASSERT_EQUAL_HEX8(0x00, messages[0].data[1]);
    TEST_ASSERT_EQUAL_HEX8(0x27, messages[1].data[0]);
    TEST_ASSERT_EQUAL_HEX8(0xB0, messages[1].data[1]);
}

void test_showCharacterCode_rightToLeft() {
    md06inkm display;
    display.initialise(fakeSpiWriteBytesA, 8, md06inkm::bitOrder::lsbFirst, md06inkm::digitOrder::rightToLeft);
    clearLog();

    TEST_ASSERT_TRUE(display.showCharacterCode(0, 0x41));        // leftmost digit = 8G = address 7
    TEST_ASSERT_EQUAL_HEX8(0x27, messages[0].data[0]);
}

// The datasheet's example p. 4-6 / p. 8 : bit 0 of a column is the top row
void test_defineCharacter() {
    md06inkm display;
    display.initialise(fakeSpiWriteBytesA, 8);
    clearLog();

    const uint8_t topRow[5]{0x01, 0x01, 0x01, 0x01, 0x01};
    const uint8_t bit7Set[5]{0xFF, 0x80, 0x00, 0x00, 0x00};        // only 7 rows : bit 7 is never sent
    const uint8_t bit7Masked[5]{0x7F, 0x00, 0x00, 0x00, 0x00};
    TEST_ASSERT_TRUE(display.defineCharacter(0, topRow));
    TEST_ASSERT_TRUE(display.defineCharacter(7, bit7Set));
    TEST_ASSERT_FALSE(display.defineCharacter(8, topRow));
    TEST_ASSERT_FALSE(display.defineCharacter(0, nullptr));
    TEST_ASSERT_EQUAL_UINT32(2, nmbrOfMessages);
    expectCgramWrite(0, 0, topRow);
    expectCgramWrite(1, 7, bit7Masked);
}

void test_clear() {
    md06inkm display;
    display.initialise(fakeSpiWriteBytesA, 8);
    display.showString(0, "ABCDEFGH");
    clearLog();

    TEST_ASSERT_TRUE(display.clear());
    TEST_ASSERT_EQUAL_UINT32(1, nmbrOfMessages);
    expectDcramWrite(0, 0, sixteenBlanks);        // also the addresses beyond the 8 digits
}

// ---------------------------------------------------------------------------
// refresh : everything the driver sent before, again
// ---------------------------------------------------------------------------

void test_refresh() {
    md06inkm display;
    const uint8_t arrow[5]{0x08, 0x1C, 0x3E, 0x08, 0x08};
    display.initialise(fakeSpiWriteBytesA, 8);
    display.showString(0, "12:34");
    display.showCharacterCode(7, 0x02);
    display.defineCharacter(2, arrow);
    display.setBrightness(100);
    display.setLights(md06inkm::lights::allOff);
    display.setStandby(true);
    clearLog();

    TEST_ASSERT_TRUE(display.refresh());
    TEST_ASSERT_EQUAL_UINT32(13, nmbrOfMessages);
    expectCommand(0, 0xE0, 0x07);
    expectCommand(1, 0xE4, 100);
    expectCgramWrite(2, 0, emptyCharacter);
    expectCgramWrite(4, 2, arrow);
    expectCgramWrite(9, 7, emptyCharacter);
    expectDcramWrite(10, 0, "12:34  \x02        ");
    expectCommand(11, 0xEA);
    expectCommand(12, 0xED);
}

void test_refresh_rightToLeft() {
    md06inkm display;
    display.initialise(fakeSpiWriteBytesA, 8, md06inkm::bitOrder::lsbFirst, md06inkm::digitOrder::rightToLeft);
    display.showString(0, "AB");
    clearLog();

    TEST_ASSERT_TRUE(display.refresh());
    expectDcramWrite(10, 0, "      BA        ");        // addresses 7, 6 = the two leftmost digits
}

// ---------------------------------------------------------------------------
// Transport
// ---------------------------------------------------------------------------

void test_msbFirst() {
    md06inkm display;
    display.initialise(fakeSpiWriteBytesA, 8, md06inkm::bitOrder::msbFirst);
    TEST_ASSERT_EQUAL_UINT32(13, nmbrOfMessages);
    expectCommand(0, 0x07, 0xE0);        // E0 07 reversed
    expectCommand(1, 0x27, 0x0F);        // E4 F0 reversed
    expectCommand(11, 0x17);             // E8 reversed
    expectCommand(12, 0x37);             // EC reversed

    clearLog();
    display.showString(1, "A");        // 0x21 0x41
    TEST_ASSERT_EQUAL_UINT32(2, messages[0].length);
    TEST_ASSERT_EQUAL_HEX8(0x84, messages[0].data[0]);
    TEST_ASSERT_EQUAL_HEX8(0x82, messages[0].data[1]);

    // The RAM copies are not reversed : a refresh sends the same bytes again
    clearLog();
    display.refresh();
    TEST_ASSERT_EQUAL_HEX8(0x04, messages[10].data[0]);        // 0x20 reversed
    TEST_ASSERT_EQUAL_HEX8(0x82, messages[10].data[2]);        // 'A' reversed
}

void test_twoDisplays() {
    md06inkm displayA;
    md06inkm displayB;
    displayA.initialise(fakeSpiWriteBytesA, 16);
    displayB.initialise(fakeSpiWriteBytesB, 8);
    clearLog();

    displayA.showString(0, "AAAAAAAAAAAAAAAA");
    displayB.showString(0, "BBBBBBBBBBBB");        // cut off at 8, displayA is not affected
    displayA.setBrightness(2);
    TEST_ASSERT_EQUAL_UINT32(3, nmbrOfMessages);
    TEST_ASSERT_EQUAL_UINT8(0, messages[0].display);
    TEST_ASSERT_EQUAL_UINT8(1, messages[1].display);
    TEST_ASSERT_EQUAL_UINT8(0, messages[2].display);
    expectDcramWrite(0, 0, "AAAAAAAAAAAAAAAA");
    expectDcramWrite(1, 0, "BBBBBBBB");
    expectCommand(2, 0xE4, 2);
    TEST_ASSERT_EQUAL_UINT8(16, displayA.getNmbrOfDigits());
}

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    UNITY_BEGIN();
    RUN_TEST(test_opcodes);
    RUN_TEST(test_dcramDataWriteCommand);
    RUN_TEST(test_cgramDataWriteCommand);
    RUN_TEST(test_displayTimingParameter);
    RUN_TEST(test_displayLightCommand);
    RUN_TEST(test_standbyCommand);
    RUN_TEST(test_characterCode);
    RUN_TEST(test_reverseBits);
    RUN_TEST(test_initialise_16digits);
    RUN_TEST(test_initialise_8digits);
    RUN_TEST(test_initialise_invalid);
    RUN_TEST(test_initialise_again);
    RUN_TEST(test_notInitialised);
    RUN_TEST(test_setNmbrOfDigits);
    RUN_TEST(test_setBrightness);
    RUN_TEST(test_setLights);
    RUN_TEST(test_setStandby);
    RUN_TEST(test_showString);
    RUN_TEST(test_showString_notPrintable);
    RUN_TEST(test_showString_cutOff);
    RUN_TEST(test_showString_invalid);
    RUN_TEST(test_showString_rightToLeft);
    RUN_TEST(test_showCharacterCode);
    RUN_TEST(test_showCharacterCode_rightToLeft);
    RUN_TEST(test_defineCharacter);
    RUN_TEST(test_clear);
    RUN_TEST(test_refresh);
    RUN_TEST(test_refresh_rightToLeft);
    RUN_TEST(test_msbFirst);
    RUN_TEST(test_twoDisplays);
    return UNITY_END();
}

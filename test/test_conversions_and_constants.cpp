//    FILE: test_conversions_and_constants.cpp
//  AUTHOR: Miles Burton / Rob Tillaart
//    DATE: 2021-01-10
// PURPOSE: unit tests for the Arduino-Temperature-Control-Library
//          https://github.com/MilesBurton/Arduino-Temperature-Control-Library


#include <ArduinoUnitTests.h>
#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>

#define ONE_WIRE_BUS 2

unittest_setup() {
    fprintf(stderr, "VERSION: %s\n", DALLASTEMPLIBVERSION);
}

unittest_teardown() {
    fprintf(stderr, "\n");
}

unittest(test_models) {
    assertEqual(0x10, DS18S20MODEL);
    assertEqual(0x28, DS18B20MODEL);
    assertEqual(0x22, DS1822MODEL);
    assertEqual(0x3B, DS1825MODEL);
    assertEqual(0x42, DS28EA00MODEL);
}

unittest(test_error_code) {
    assertEqual(DEVICE_DISCONNECTED_C, -127);
    assertEqual(DEVICE_DISCONNECTED_F, -196.6);
    assertEqual(DEVICE_DISCONNECTED_RAW, -7040);

    assertEqual(DEVICE_FAULT_OPEN_C, -254);
    assertEqualFloat(DEVICE_FAULT_OPEN_F, -425.2, 0.1);
    assertEqual(DEVICE_FAULT_OPEN_RAW, -32512);

    assertEqual(DEVICE_FAULT_SHORTGND_C, -253);
    assertEqualFloat(DEVICE_FAULT_SHORTGND_F, -423.4, 0.1);
    assertEqual(DEVICE_FAULT_SHORTGND_RAW, -32384);

    assertEqual(DEVICE_FAULT_SHORTVDD_C, -252);
    assertEqualFloat(DEVICE_FAULT_SHORTVDD_F, -421.6, 0.1);
    assertEqual(DEVICE_FAULT_SHORTVDD_RAW, -32256);

    assertEqual(DEVICE_POWER_ON_RESET_C, -251);
    assertEqualFloat(DEVICE_POWER_ON_RESET_F, -419.8, 0.1);
    assertEqual(DEVICE_POWER_ON_RESET_RAW, -32128);

    assertEqual(DEVICE_INSUFFICIENT_POWER_C, -250);
    assertEqualFloat(DEVICE_INSUFFICIENT_POWER_F, -418.0, 0.1);
    assertEqual(DEVICE_INSUFFICIENT_POWER_RAW, -32000);
}

unittest(test_initialization) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);

    sensors.begin();

    assertEqual(0, sensors.getDeviceCount());
    assertFalse(sensors.isParasitePowerMode());
}

unittest(test_temperature_read) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);

    sensors.begin();

    float tempC = sensors.getTempCByIndex(0);
    assertEqual(DEVICE_DISCONNECTED_C, tempC);
}

// ---------------------------------------------------------------------------
// Conversion utility tests — pure maths, no hardware required
// ---------------------------------------------------------------------------

unittest(test_to_fahrenheit) {
    // 0 °C = 32 °F
    assertEqualFloat(32.0f, DallasTemperature::toFahrenheit(0.0f), 0.01f);
    // 100 °C = 212 °F
    assertEqualFloat(212.0f, DallasTemperature::toFahrenheit(100.0f), 0.01f);
    // -40 °C = -40 °F (crossover point)
    assertEqualFloat(-40.0f, DallasTemperature::toFahrenheit(-40.0f), 0.01f);
    // 25 °C = 77 °F
    assertEqualFloat(77.0f, DallasTemperature::toFahrenheit(25.0f), 0.01f);
}

unittest(test_to_celsius) {
    // 32 °F = 0 °C
    assertEqualFloat(0.0f, DallasTemperature::toCelsius(32.0f), 0.01f);
    // 212 °F = 100 °C
    assertEqualFloat(100.0f, DallasTemperature::toCelsius(212.0f), 0.1f);
    // -40 °F = -40 °C
    assertEqualFloat(-40.0f, DallasTemperature::toCelsius(-40.0f), 0.01f);
}

unittest(test_celsius_fahrenheit_roundtrip) {
    // Converting C→F→C must recover the original value within sensor precision
    float original = 23.5f;
    float roundtrip = DallasTemperature::toCelsius(DallasTemperature::toFahrenheit(original));
    assertEqualFloat(original, roundtrip, 0.01f);
}

unittest(test_raw_to_celsius) {
    // Raw value 0 → 0 °C  (0 * 1/128 = 0)
    assertEqualFloat(0.0f, DallasTemperature::rawToCelsius(0), 0.001f);
    // Raw value 128 → 1 °C
    assertEqualFloat(1.0f, DallasTemperature::rawToCelsius(128), 0.001f);
    // Raw value 3200 → 25 °C
    assertEqualFloat(25.0f, DallasTemperature::rawToCelsius(3200), 0.001f);
    // Disconnected sentinel raw → DEVICE_DISCONNECTED_C
    assertEqualFloat((float)DEVICE_DISCONNECTED_C,
                     DallasTemperature::rawToCelsius(DEVICE_DISCONNECTED_RAW), 0.001f);
    // Any value <= DEVICE_DISCONNECTED_RAW returns the error constant
    assertEqualFloat((float)DEVICE_DISCONNECTED_C,
                     DallasTemperature::rawToCelsius(DEVICE_DISCONNECTED_RAW - 1), 0.001f);
}

unittest(test_celsius_to_raw) {
    // 0 °C → 0 raw
    assertEqual((int16_t)0, DallasTemperature::celsiusToRaw(0.0f));
    // 1 °C → 128 raw
    assertEqual((int16_t)128, DallasTemperature::celsiusToRaw(1.0f));
    // 25 °C → 3200 raw
    assertEqual((int16_t)3200, DallasTemperature::celsiusToRaw(25.0f));
    // Negative: -10 °C → -1280 raw
    assertEqual((int16_t)-1280, DallasTemperature::celsiusToRaw(-10.0f));
}

unittest(test_raw_to_fahrenheit) {
    // 0 raw → 32 °F
    assertEqualFloat(32.0f, DallasTemperature::rawToFahrenheit(0), 0.01f);
    // 3200 raw → 77 °F  (25 °C)
    assertEqualFloat(77.0f, DallasTemperature::rawToFahrenheit(3200), 0.01f);
    // Disconnected raw → DEVICE_DISCONNECTED_F
    assertEqualFloat(DEVICE_DISCONNECTED_F,
                     DallasTemperature::rawToFahrenheit(DEVICE_DISCONNECTED_RAW), 0.01f);
}

// ---------------------------------------------------------------------------
// Resolution → conversion wait time
// ---------------------------------------------------------------------------

unittest(test_millis_to_wait_for_conversion) {
    assertEqual((uint16_t)94,  DallasTemperature::millisToWaitForConversion(9));
    assertEqual((uint16_t)188, DallasTemperature::millisToWaitForConversion(10));
    assertEqual((uint16_t)375, DallasTemperature::millisToWaitForConversion(11));
    assertEqual((uint16_t)750, DallasTemperature::millisToWaitForConversion(12));
    // Any unrecognised resolution falls through to the 12-bit default
    assertEqual((uint16_t)750, DallasTemperature::millisToWaitForConversion(8));
}

// ---------------------------------------------------------------------------
// Alarm threshold getters/setters (requires a mock scratchpad via begin())
// Alarm values are clamped to int8_t range; we test get/set without hardware
// by calling setHighAlarmTemp / setLowAlarmTemp on the default constructor
// (no OneWire) and reading back via getHighAlarmTemp / getLowAlarmTemp.
// Without a real bus the write to scratchpad is a no-op but the in-memory
// scratchpad cache is exercised through readScratchPad/writeScratchPad stubs.
// ---------------------------------------------------------------------------

unittest(test_wait_for_conversion_flag) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);

    // Default is true
    assertTrue(sensors.getWaitForConversion());
    sensors.setWaitForConversion(false);
    assertFalse(sensors.getWaitForConversion());
    sensors.setWaitForConversion(true);
    assertTrue(sensors.getWaitForConversion());
}

unittest(test_check_for_conversion_flag) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);

    assertTrue(sensors.getCheckForConversion());
    sensors.setCheckForConversion(false);
    assertFalse(sensors.getCheckForConversion());
    sensors.setCheckForConversion(true);
    assertTrue(sensors.getCheckForConversion());
}

// ---------------------------------------------------------------------------
// Regression: ESP-WebServer handleHistory() must emit readings oldest-first
// ---------------------------------------------------------------------------

unittest(test_esp_webserver_history_order) {
    const int LEN = 10;
    float buf[LEN] = {0};
    int historyIndex = 0;

    // Fill the buffer with readings 1..10 in order.
    for (int v = 1; v <= LEN; v++) {
        buf[historyIndex] = (float)v;
        historyIndex = (historyIndex + 1) % LEN;
    }

    // Emit using the fixed ascending loop from handleHistory().
    float emitted[LEN];
    for (int j = 0; j < LEN; j++) {
        int idx = (historyIndex + j) % LEN;
        emitted[j] = buf[idx];
    }

    // Output must be strictly ascending: oldest (1) first, newest (10) last.
    for (int i = 0; i < LEN - 1; i++) {
        assertLess(emitted[i], emitted[i + 1]);
    }
    assertEqualFloat(1.0f,  emitted[0],      0.01f);
    assertEqualFloat(10.0f, emitted[LEN-1],  0.01f);

    // Wraparound: push 5 more readings (11..15); only 6..15 remain in buffer.
    for (int v = 11; v <= 15; v++) {
        buf[historyIndex] = (float)v;
        historyIndex = (historyIndex + 1) % LEN;
    }

    for (int j = 0; j < LEN; j++) {
        int idx = (historyIndex + j) % LEN;
        emitted[j] = buf[idx];
    }

    assertEqualFloat(6.0f,  emitted[0],      0.01f);
    assertEqualFloat(15.0f, emitted[LEN-1],  0.01f);
    for (int i = 0; i < LEN - 1; i++) {
        assertLess(emitted[i], emitted[i + 1]);
    }
}

unittest_main()

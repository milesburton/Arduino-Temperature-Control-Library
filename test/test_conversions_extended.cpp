//    FILE: test_conversions_extended.cpp
//  AUTHOR: Miles Burton
//    DATE: 2026-12-12
// PURPOSE: Tests for conversion utilities, sentinel handling, validFamily,
//          autoSaveScratchPad, instance millisToWaitForConversion, and
//          request_t bool operator — gaps not covered by unit_test_001.

#include <ArduinoUnitTests.h>
#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>

#define ONE_WIRE_BUS 2

unittest_setup() { fprintf(stderr, "VERSION: %s\n", DALLASTEMPLIBVERSION); }
unittest_teardown() { fprintf(stderr, "\n"); }

// ---------------------------------------------------------------------------
// validFamily — known and unknown family bytes
// ---------------------------------------------------------------------------

unittest(test_validFamily_known_families) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);

    uint8_t addr[8] = {0, 0, 0, 0, 0, 0, 0, 0};

    addr[0] = DS18S20MODEL;  assertTrue(sensors.validFamily(addr));
    addr[0] = DS18B20MODEL;  assertTrue(sensors.validFamily(addr));
    addr[0] = DS1822MODEL;   assertTrue(sensors.validFamily(addr));
    addr[0] = DS1825MODEL;   assertTrue(sensors.validFamily(addr));
    addr[0] = DS28EA00MODEL; assertTrue(sensors.validFamily(addr));
}

unittest(test_validFamily_unknown_family_byte) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);

    uint8_t addr[8] = {0x99, 0, 0, 0, 0, 0, 0, 0};
    assertFalse(sensors.validFamily(addr));

    addr[0] = 0x00;
    assertFalse(sensors.validFamily(addr));
}

// ---------------------------------------------------------------------------
// autoSaveScratchPad getter/setter
// ---------------------------------------------------------------------------

unittest(test_autoSaveScratchPad_default_true) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    assertTrue(sensors.getAutoSaveScratchPad());
}

unittest(test_autoSaveScratchPad_toggle) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);

    sensors.setAutoSaveScratchPad(false);
    assertFalse(sensors.getAutoSaveScratchPad());

    sensors.setAutoSaveScratchPad(true);
    assertTrue(sensors.getAutoSaveScratchPad());
}

// ---------------------------------------------------------------------------
// millisToWaitForConversion() — instance overload reads bitResolution
// ---------------------------------------------------------------------------

unittest(test_instance_millisToWaitForConversion_tracks_setResolution) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    sensors.begin(); // no devices; bitResolution stays at whatever setResolution sets it

    sensors.setResolution(9);
    assertEqual((uint16_t)94,  sensors.millisToWaitForConversion());

    sensors.setResolution(10);
    assertEqual((uint16_t)188, sensors.millisToWaitForConversion());

    sensors.setResolution(11);
    assertEqual((uint16_t)375, sensors.millisToWaitForConversion());

    sensors.setResolution(12);
    assertEqual((uint16_t)750, sensors.millisToWaitForConversion());
}

// ---------------------------------------------------------------------------
// rawToCelsius — all error sentinel raw values must return DEVICE_DISCONNECTED_C
// ---------------------------------------------------------------------------

unittest(test_rawToCelsius_all_error_sentinels_return_disconnected_c) {
    // All sentinel raw values are <= DEVICE_DISCONNECTED_RAW (-7040),
    // so rawToCelsius must clamp every one of them to DEVICE_DISCONNECTED_C.
    assertEqualFloat((float)DEVICE_DISCONNECTED_C,
                     DallasTemperature::rawToCelsius(DEVICE_DISCONNECTED_RAW),    0.001f);
    assertEqualFloat((float)DEVICE_DISCONNECTED_C,
                     DallasTemperature::rawToCelsius(DEVICE_FAULT_OPEN_RAW),      0.001f);
    assertEqualFloat((float)DEVICE_DISCONNECTED_C,
                     DallasTemperature::rawToCelsius(DEVICE_FAULT_SHORTGND_RAW),  0.001f);
    assertEqualFloat((float)DEVICE_DISCONNECTED_C,
                     DallasTemperature::rawToCelsius(DEVICE_FAULT_SHORTVDD_RAW),  0.001f);
    assertEqualFloat((float)DEVICE_DISCONNECTED_C,
                     DallasTemperature::rawToCelsius(DEVICE_POWER_ON_RESET_RAW),  0.001f);
    assertEqualFloat((float)DEVICE_DISCONNECTED_C,
                     DallasTemperature::rawToCelsius(DEVICE_INSUFFICIENT_POWER_RAW), 0.001f);
    // One below the disconnected sentinel also clamps.
    assertEqualFloat((float)DEVICE_DISCONNECTED_C,
                     DallasTemperature::rawToCelsius(DEVICE_DISCONNECTED_RAW - 1), 0.001f);
}

unittest(test_rawToCelsius_just_above_sentinel_is_valid) {
    // Raw value one step above DEVICE_DISCONNECTED_RAW must NOT clamp.
    float result = DallasTemperature::rawToCelsius(DEVICE_DISCONNECTED_RAW + 1);
    // -7039 * (1/128) ≈ -54.992 °C — definitely not DEVICE_DISCONNECTED_C (-127)
    assertNotEqualFloat((float)DEVICE_DISCONNECTED_C, result, 0.001f);
}

// ---------------------------------------------------------------------------
// celsiusToRaw — boundary and fractional values
// ---------------------------------------------------------------------------

unittest(test_celsiusToRaw_boundaries) {
    // Sensor operating range extremes
    assertEqual((int16_t) 16000, DallasTemperature::celsiusToRaw( 125.0f));
    assertEqual((int16_t)-7040,  DallasTemperature::celsiusToRaw(-55.0f));
}

unittest(test_celsiusToRaw_fractional) {
    assertEqual((int16_t)  64, DallasTemperature::celsiusToRaw( 0.5f));
    assertEqual((int16_t) -64, DallasTemperature::celsiusToRaw(-0.5f));
    // 0.0625 °C (smallest DS18B20 step) → 8
    assertEqual((int16_t)   8, DallasTemperature::celsiusToRaw(0.0625f));
}

// ---------------------------------------------------------------------------
// request_t bool operator
// ---------------------------------------------------------------------------

unittest(test_request_t_bool_operator) {
    DallasTemperature::request_t req;

    req.result = true;
    assertTrue((bool)req);

    req.result = false;
    assertFalse((bool)req);
}

unittest_main()

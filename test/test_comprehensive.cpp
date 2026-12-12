//    FILE: test_comprehensive.cpp
//  AUTHOR: Miles Burton
//    DATE: 2026-12-12
// PURPOSE: Comprehensive unit tests covering gaps in the existing suite:
//          validFamily, validAddress, autoSaveScratchPad, instance
//          millisToWaitForConversion, flag independence, getDS18Count,
//          constant-value regression guards, and conversion symmetry.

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

// ---------------------------------------------------------------------------
// Group 1: Constant-value regression guards
// ---------------------------------------------------------------------------

// Catches accidental changes to DISCONNECTED sentinel values that callers use to detect missing sensors.
unittest(constants_disconnected) {
    assertEqual((int)DEVICE_DISCONNECTED_C,   -127);
    assertEqual((int)DEVICE_DISCONNECTED_RAW, -7040);
    assertEqualFloat(DEVICE_DISCONNECTED_F, -196.6f, 0.01f);
}

// Catches accidental changes to FAULT_OPEN sentinel values used by MAX31850 thermocouple callers.
unittest(constants_fault_open) {
    assertEqual((int)DEVICE_FAULT_OPEN_C,   -254);
    assertEqual((int)DEVICE_FAULT_OPEN_RAW, -32512);
    assertEqualFloat(DEVICE_FAULT_OPEN_F, -425.2f, 0.1f);
}

// Catches accidental changes to FAULT_SHORTGND sentinel values used by MAX31850 thermocouple callers.
unittest(constants_fault_shortgnd) {
    assertEqual((int)DEVICE_FAULT_SHORTGND_C,   -253);
    assertEqual((int)DEVICE_FAULT_SHORTGND_RAW, -32384);
    assertEqualFloat(DEVICE_FAULT_SHORTGND_F, -423.4f, 0.1f);
}

// Catches accidental changes to FAULT_SHORTVDD sentinel values used by MAX31850 thermocouple callers.
unittest(constants_fault_shortvdd) {
    assertEqual((int)DEVICE_FAULT_SHORTVDD_C,   -252);
    assertEqual((int)DEVICE_FAULT_SHORTVDD_RAW, -32256);
    assertEqualFloat(DEVICE_FAULT_SHORTVDD_F, -421.6f, 0.1f);
}

// Catches accidental changes to POWER_ON_RESET sentinel values used to detect uninitialised sensors.
unittest(constants_power_on_reset) {
    assertEqual((int)DEVICE_POWER_ON_RESET_C,   -251);
    assertEqual((int)DEVICE_POWER_ON_RESET_RAW, -32128);
    assertEqualFloat(DEVICE_POWER_ON_RESET_F, -419.8f, 0.1f);
}

// Catches accidental changes to INSUFFICIENT_POWER sentinel values used in parasitic power diagnosis.
unittest(constants_insufficient_power) {
    assertEqual((int)DEVICE_INSUFFICIENT_POWER_C,   -250);
    assertEqual((int)DEVICE_INSUFFICIENT_POWER_RAW, -32000);
    assertEqualFloat(DEVICE_INSUFFICIENT_POWER_F, -418.0f, 0.01f);
}

// Catches accidental renumbering of family-code defines that break device-type dispatch.
unittest(constants_model_codes) {
    assertEqual((int)DS18S20MODEL,  0x10);
    assertEqual((int)DS18B20MODEL,  0x28);
    assertEqual((int)DS1822MODEL,   0x22);
    assertEqual((int)DS1825MODEL,   0x3B);
    assertEqual((int)DS28EA00MODEL, 0x42);
}

// ---------------------------------------------------------------------------
// Group 2: validFamily — known families return true, unknown return false
// ---------------------------------------------------------------------------

// Ensures DS18S20 (0x10) is recognised so its fixed-9-bit resolution path is taken.
unittest(validFamily_known_DS18S20) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    uint8_t addr[8] = { DS18S20MODEL, 0, 0, 0, 0, 0, 0, 0 };
    assertTrue(sensors.validFamily(addr));
}

// Ensures DS18B20 (0x28) is recognised so the standard decode path is taken.
unittest(validFamily_known_DS18B20) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    uint8_t addr[8] = { DS18B20MODEL, 0, 0, 0, 0, 0, 0, 0 };
    assertTrue(sensors.validFamily(addr));
}

// Ensures DS1822 (0x22) is recognised so it is counted in getDS18Count().
unittest(validFamily_known_DS1822) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    uint8_t addr[8] = { DS1822MODEL, 0, 0, 0, 0, 0, 0, 0 };
    assertTrue(sensors.validFamily(addr));
}

// Ensures DS1825/MAX31850 (0x3B) is recognised so thermocouple fault decoding is activated.
unittest(validFamily_known_DS1825) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    uint8_t addr[8] = { DS1825MODEL, 0, 0, 0, 0, 0, 0, 0 };
    assertTrue(sensors.validFamily(addr));
}

// Ensures DS28EA00 (0x42) is recognised so its chain-sensing address path is taken.
unittest(validFamily_known_DS28EA00) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    uint8_t addr[8] = { DS28EA00MODEL, 0, 0, 0, 0, 0, 0, 0 };
    assertTrue(sensors.validFamily(addr));
}

// Ensures an all-zero family byte is rejected so garbage bus data is not silently accepted.
unittest(validFamily_unknown_zero) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    uint8_t addr[8] = { 0x00, 0, 0, 0, 0, 0, 0, 0 };
    assertFalse(sensors.validFamily(addr));
}

// Ensures an arbitrary unknown family byte (0x99) is rejected to guard the dispatch table.
unittest(validFamily_unknown_0x99) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    uint8_t addr[8] = { 0x99, 0, 0, 0, 0, 0, 0, 0 };
    assertFalse(sensors.validFamily(addr));
}

// Ensures 0xFF is rejected so a bus pull-up line stuck high is not treated as a device.
unittest(validFamily_unknown_0xFF) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    uint8_t addr[8] = { 0xFF, 0, 0, 0, 0, 0, 0, 0 };
    assertFalse(sensors.validFamily(addr));
}

// ---------------------------------------------------------------------------
// Group 3: validAddress — CRC validation rejects corrupt addresses
// ---------------------------------------------------------------------------

// Ensures an address with a deliberately wrong CRC byte is rejected, catching bus corruption.
unittest(validAddress_bad_crc_is_invalid) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    // Family DS18B20 (0x28), six non-zero bytes, then a CRC byte that is intentionally wrong (0xFF).
    uint8_t addr[8] = { 0x28, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0xFF };
    assertFalse(sensors.validAddress(addr));
}

// ---------------------------------------------------------------------------
// Group 4: autoSaveScratchPad flag
// ---------------------------------------------------------------------------

// Ensures alarm and resolution writes are persisted to EEPROM by default to survive power cycles.
unittest(autoSaveScratchPad_default_true) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    assertTrue(sensors.getAutoSaveScratchPad());
}

// Ensures callers can disable auto-save to reduce EEPROM wear in high-frequency update scenarios.
unittest(autoSaveScratchPad_toggle_false) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    sensors.setAutoSaveScratchPad(false);
    assertFalse(sensors.getAutoSaveScratchPad());
}

// Ensures re-enabling auto-save restores EEPROM persistence after it was disabled.
unittest(autoSaveScratchPad_toggle_back_true) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    sensors.setAutoSaveScratchPad(false);
    sensors.setAutoSaveScratchPad(true);
    assertTrue(sensors.getAutoSaveScratchPad());
}

// ---------------------------------------------------------------------------
// Group 5: Flag independence
// ---------------------------------------------------------------------------

// Ensures that toggling any one conversion-control flag does not corrupt the others.
unittest(flags_are_independent) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);

    assertTrue(sensors.getWaitForConversion());
    assertTrue(sensors.getCheckForConversion());
    assertTrue(sensors.getAutoSaveScratchPad());

    sensors.setWaitForConversion(false);
    assertFalse(sensors.getWaitForConversion());
    assertTrue(sensors.getCheckForConversion());
    assertTrue(sensors.getAutoSaveScratchPad());

    sensors.setCheckForConversion(false);
    assertFalse(sensors.getWaitForConversion());
    assertFalse(sensors.getCheckForConversion());
    assertTrue(sensors.getAutoSaveScratchPad());

    sensors.setAutoSaveScratchPad(false);
    assertFalse(sensors.getWaitForConversion());
    assertFalse(sensors.getCheckForConversion());
    assertFalse(sensors.getAutoSaveScratchPad());
}

// ---------------------------------------------------------------------------
// Group 6: Instance millisToWaitForConversion() tracks setResolution()
// ---------------------------------------------------------------------------

// Ensures callers that use the instance method get the correct 94 ms wait at 9-bit resolution.
unittest(instance_millis_resolution_9) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    sensors.begin();
    sensors.setResolution(9);
    assertEqual((uint16_t)94, sensors.millisToWaitForConversion());
}

// Ensures callers get the correct 188 ms wait at 10-bit resolution.
unittest(instance_millis_resolution_10) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    sensors.begin();
    sensors.setResolution(10);
    assertEqual((uint16_t)188, sensors.millisToWaitForConversion());
}

// Ensures callers get the correct 375 ms wait at 11-bit resolution.
unittest(instance_millis_resolution_11) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    sensors.begin();
    sensors.setResolution(11);
    assertEqual((uint16_t)375, sensors.millisToWaitForConversion());
}

// Ensures callers get the correct 750 ms wait at 12-bit (full) resolution.
unittest(instance_millis_resolution_12) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    sensors.begin();
    sensors.setResolution(12);
    assertEqual((uint16_t)750, sensors.millisToWaitForConversion());
}

// ---------------------------------------------------------------------------
// Group 7: Initialization state without hardware
// ---------------------------------------------------------------------------

// Ensures getDeviceCount and getDS18Count return 0 on an empty bus so callers don't loop over garbage.
unittest(init_no_devices) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    sensors.begin();
    assertEqual((uint8_t)0, sensors.getDeviceCount());
    assertEqual((uint8_t)0, sensors.getDS18Count());
    assertFalse(sensors.isParasitePowerMode());
}

// Ensures all three conversion flags start at their documented defaults after construction.
unittest(init_defaults) {
    OneWire ow(ONE_WIRE_BUS);
    DallasTemperature sensors(&ow);
    assertTrue(sensors.getWaitForConversion());
    assertTrue(sensors.getCheckForConversion());
    assertTrue(sensors.getAutoSaveScratchPad());
}

// ---------------------------------------------------------------------------
// Group 8: rawToCelsius ↔ celsiusToRaw round-trip
// ---------------------------------------------------------------------------

// Ensures zero-degree round-trip is exact so ice-point calibration is preserved.
unittest(roundtrip_zero) {
    assertEqualFloat(0.0f, DallasTemperature::rawToCelsius(DallasTemperature::celsiusToRaw(0.0f)), 0.01f);
}

// Ensures room-temperature round-trip is accurate to prevent systematic offset in logged readings.
unittest(roundtrip_plus25) {
    assertEqualFloat(25.0f, DallasTemperature::rawToCelsius(DallasTemperature::celsiusToRaw(25.0f)), 0.01f);
}

// Ensures sub-zero round-trip is accurate so cold-storage monitoring is not biased.
unittest(roundtrip_minus10) {
    assertEqualFloat(-10.0f, DallasTemperature::rawToCelsius(DallasTemperature::celsiusToRaw(-10.0f)), 0.01f);
}

// Ensures DS18B20 upper limit (+125 °C) round-trips without overflow or clamping.
unittest(roundtrip_plus125) {
    assertEqualFloat(125.0f, DallasTemperature::rawToCelsius(DallasTemperature::celsiusToRaw(125.0f)), 0.01f);
}

// Ensures body-temperature round-trip is accurate for medical and livestock applications.
unittest(roundtrip_body_temp) {
    assertEqualFloat(37.0f, DallasTemperature::rawToCelsius(DallasTemperature::celsiusToRaw(37.0f)), 0.01f);
}

// ---------------------------------------------------------------------------
// Group 9: Celsius ↔ Fahrenheit landmarks
// ---------------------------------------------------------------------------

// Ensures body temperature converts correctly to 98.6 °F so medical displays are not misleading.
unittest(fahrenheit_body_temp) {
    assertEqualFloat(98.6f, DallasTemperature::toFahrenheit(37.0f), 0.1f);
}

// Ensures toFahrenheit(toCelsius(f)) is an identity so unit-switching in UI does not accumulate error.
unittest(fahrenheit_roundtrip_known_values) {
    float values[] = { -40.0f, 0.0f, 20.0f, 37.0f, 100.0f };
    for (int i = 0; i < 5; i++) {
        float f = values[i];
        assertEqualFloat(f, DallasTemperature::toFahrenheit(DallasTemperature::toCelsius(f)), 0.01f);
    }
}

// Ensures −40 is correctly identified as the crossover point where °C == °F.
unittest(celsius_minus40_crossover) {
    assertEqualFloat(-40.0f, DallasTemperature::toFahrenheit(-40.0f), 0.01f);
    assertEqualFloat(-40.0f, DallasTemperature::toCelsius(-40.0f),    0.01f);
}

// ---------------------------------------------------------------------------
// Group 10: rawToFahrenheit error sentinel pass-through
// ---------------------------------------------------------------------------

// Ensures DISCONNECTED_RAW converts to DISCONNECTED_F so Fahrenheit callers can detect missing sensors.
unittest(rawToFahrenheit_disconnected_sentinel) {
    assertEqualFloat(DEVICE_DISCONNECTED_F,
                     DallasTemperature::rawToFahrenheit(DEVICE_DISCONNECTED_RAW), 0.01f);
}

// rawToFahrenheit treats all raw values <= DEVICE_DISCONNECTED_RAW as disconnected; fault RAW values
// are all more negative than DEVICE_DISCONNECTED_RAW so they also return DEVICE_DISCONNECTED_F.
// This pins the actual behaviour so a future change to return specific fault F values is caught.
unittest(rawToFahrenheit_fault_sentinels_return_disconnected) {
    assertEqualFloat(DEVICE_DISCONNECTED_F,
                     DallasTemperature::rawToFahrenheit(DEVICE_FAULT_OPEN_RAW), 0.01f);
    assertEqualFloat(DEVICE_DISCONNECTED_F,
                     DallasTemperature::rawToFahrenheit(DEVICE_FAULT_SHORTGND_RAW), 0.01f);
    assertEqualFloat(DEVICE_DISCONNECTED_F,
                     DallasTemperature::rawToFahrenheit(DEVICE_FAULT_SHORTVDD_RAW), 0.01f);
}

// ---------------------------------------------------------------------------
// Group 11: Sub-degree raw precision
// ---------------------------------------------------------------------------

// Ensures the smallest raw step (1/128 °C) is preserved so 12-bit resolution is not truncated.
unittest(raw_smallest_step) {
    assertEqualFloat(0.0078125f, DallasTemperature::rawToCelsius(1), 0.0001f);
}

// Ensures 0.25 °C (32 raw) is decoded correctly so quarter-degree readings are not rounded away.
unittest(raw_quarter_degree) {
    assertEqualFloat(0.25f, DallasTemperature::rawToCelsius(32), 0.001f);
}

// Ensures 0.5 °C (64 raw) is decoded correctly so half-degree readings are not rounded away.
unittest(raw_half_degree) {
    assertEqualFloat(0.5f, DallasTemperature::rawToCelsius(64), 0.001f);
}

// ---------------------------------------------------------------------------
// Group 12: request_t bool operator
// ---------------------------------------------------------------------------

// Ensures a successful request_t evaluates to true so callers can use it in if() conditions.
unittest(request_t_bool_true) {
    DallasTemperature::request_t req;
    req.result = true;
    req.timestamp = 0;
    assertTrue((bool)req);
}

// Ensures a failed request_t evaluates to false so callers can detect bus errors in if() conditions.
unittest(request_t_bool_false) {
    DallasTemperature::request_t req;
    req.result = false;
    req.timestamp = 0;
    assertFalse((bool)req);
}

unittest_main()

//    FILE: test_bugs.cpp
//  AUTHOR: Miles Burton
//    DATE: 2026-12-11
// PURPOSE: Tests that document and verify fixes for known bugs in
//          DallasTemperature.cpp / DallasTemperature.h.
//
// BUG INVENTORY
// =============
// BUG-2  requestTemperaturesByIndex() ignored getAddress() return value.
//        If getAddress() fails (OOB index / disconnected device) the
//        DeviceAddress was uninitialised and got forwarded to
//        requestTemperaturesByAddress().
//        FIX: check return value; return req.result = false on failure.
//
// BUG-3  saveScratchPadByIndex() and recallScratchPadByIndex() were declared
//        in DallasTemperature.h but never defined in DallasTemperature.cpp.
//        Any sketch that called them got a linker error.
//        FIX: implement both functions using getAddress() + the existing
//             saveScratchPad() / recallScratchPad() by-address overloads.
//
// BUG-5  hasAlarm() uses arithmetic right-shift on signed int32_t.
//        Well-defined in C++11 on all supported targets; documented here.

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
// getAddress: boundary conditions (no devices on bus)
// ---------------------------------------------------------------------------

unittest(test_getAddress_returns_false_when_no_devices) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    sensors.begin();

    assertEqual((uint8_t)0, sensors.getDeviceCount());

    DeviceAddress addr;
    assertFalse(sensors.getAddress(addr, 0));
    assertFalse(sensors.getAddress(addr, 1));
    assertFalse(sensors.getAddress(addr, 99));
}

// ---------------------------------------------------------------------------
// BUG-2 FIX: requestTemperaturesByIndex() propagates getAddress() failure
// ---------------------------------------------------------------------------

unittest(test_requestTemperaturesByIndex_fails_when_no_devices) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    sensors.begin();

    // With 0 devices, every index is out of range.
    // getAddress() returns false; req.result must be false.
    DallasTemperature::request_t req = sensors.requestTemperaturesByIndex(0);
    assertFalse(req.result);

    req = sensors.requestTemperaturesByIndex(5);
    assertFalse(req.result);
}

// ---------------------------------------------------------------------------
// BUG-3 FIX: saveScratchPadByIndex / recallScratchPadByIndex now implemented
// Call them with an out-of-range index; they should return false (not crash).
// ---------------------------------------------------------------------------

unittest(test_saveScratchPadByIndex_returns_false_when_no_devices) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    sensors.begin();

    // No device at index 0; must return false cleanly (not a linker error).
    assertFalse(sensors.saveScratchPadByIndex(0));
}

unittest(test_recallScratchPadByIndex_returns_false_when_no_devices) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    sensors.begin();

    assertFalse(sensors.recallScratchPadByIndex(0));
}

// ---------------------------------------------------------------------------
// calculateTemperature paths via known raw/celsius equivalences
// ---------------------------------------------------------------------------

unittest(test_raw_to_celsius_ds18b20_25c) {
    // DS18B20 at 25.0 °C: library raw = 3200; 3200 / 128 = 25.0
    assertEqualFloat(25.0f, DallasTemperature::rawToCelsius(3200), 0.001f);
}

unittest(test_raw_to_celsius_ds18b20_negative) {
    // DS18B20 at -10.0 °C: library raw = -1280; -1280 / 128 = -10.0
    assertEqualFloat(-10.0f, DallasTemperature::rawToCelsius(-1280), 0.001f);
}

unittest(test_raw_power_on_reset_sentinel) {
    assertEqual(DEVICE_POWER_ON_RESET_RAW, -32128);
    assertEqualFloat((float)DEVICE_POWER_ON_RESET_C,
                     DallasTemperature::rawToCelsius(DEVICE_POWER_ON_RESET_RAW), 0.001f);
}

unittest(test_raw_insufficient_power_sentinel) {
    assertEqual(DEVICE_INSUFFICIENT_POWER_RAW, -32000);
    assertEqualFloat((float)DEVICE_INSUFFICIENT_POWER_C,
                     DallasTemperature::rawToCelsius(DEVICE_INSUFFICIENT_POWER_RAW), 0.001f);
}

// ---------------------------------------------------------------------------
// BUG-5: hasAlarm() shift documents arithmetic right-shift assumption
// ---------------------------------------------------------------------------

unittest(test_has_alarm_shift_positive) {
    int32_t raw = 3200; // 25 °C
    int8_t shifted = (int8_t)(raw >> 7);
    assertEqual((int8_t)25, shifted);
}

unittest(test_has_alarm_shift_negative) {
    int32_t raw = -1280; // -10 °C
    int8_t shifted = (int8_t)(raw >> 7);
    assertEqual((int8_t)-10, shifted);
}

unittest_main()

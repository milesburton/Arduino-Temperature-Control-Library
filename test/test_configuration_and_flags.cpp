//    FILE: test_configuration_and_flags.cpp
//  AUTHOR: Miles Burton
//    DATE: 2026-12-11
// PURPOSE: Comprehensive unit tests for the Arduino-Temperature-Control-Library
//          covering validFamily, validAddress, global resolution, autoSaveScratchPad,
//          hasAlarmHandler, instance millisToWaitForConversion, and request_t.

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
// validFamily — checks the family byte against known model constants
// ---------------------------------------------------------------------------

unittest(test_valid_family_known_models) {
    // Each known model family byte must pass
    uint8_t addr[8] = {0};

    addr[0] = DS18S20MODEL;
    assertTrue(DallasTemperature(nullptr).validFamily(addr));

    addr[0] = DS18B20MODEL;
    assertTrue(DallasTemperature(nullptr).validFamily(addr));

    addr[0] = DS1822MODEL;
    assertTrue(DallasTemperature(nullptr).validFamily(addr));

    addr[0] = DS1825MODEL;
    assertTrue(DallasTemperature(nullptr).validFamily(addr));

    addr[0] = DS28EA00MODEL;
    assertTrue(DallasTemperature(nullptr).validFamily(addr));
}

unittest(test_valid_family_unknown_model) {
    uint8_t addr[8] = {0};

    // 0x00 is not a valid family byte
    addr[0] = 0x00;
    assertFalse(DallasTemperature(nullptr).validFamily(addr));

    // 0xFF is not a valid family byte
    addr[0] = 0xFF;
    assertFalse(DallasTemperature(nullptr).validFamily(addr));
}

// ---------------------------------------------------------------------------
// Global resolution get/set — no hardware needed (devices == 0, loop is no-op)
// ---------------------------------------------------------------------------

unittest(test_global_resolution_default) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    sensors.begin();
    // Default bitResolution is set to 9 in begin()
    assertEqual((uint8_t)9, sensors.getResolution());
}

unittest(test_global_resolution_set_and_get) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    sensors.begin();

    // With no devices on the bus the loop in setResolution() is a no-op;
    // the internal bitResolution field must still be updated.
    sensors.setResolution(10);
    assertEqual((uint8_t)10, sensors.getResolution());

    sensors.setResolution(11);
    assertEqual((uint8_t)11, sensors.getResolution());

    sensors.setResolution(12);
    assertEqual((uint8_t)12, sensors.getResolution());

    sensors.setResolution(9);
    assertEqual((uint8_t)9, sensors.getResolution());
}

unittest(test_global_resolution_clamped_low) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    sensors.begin();

    // Values below 9 must be clamped to 9
    sensors.setResolution(1);
    assertEqual((uint8_t)9, sensors.getResolution());
}

unittest(test_global_resolution_clamped_high) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    sensors.begin();

    // Values above 12 must be clamped to 12
    sensors.setResolution(15);
    assertEqual((uint8_t)12, sensors.getResolution());
}

// ---------------------------------------------------------------------------
// Instance millisToWaitForConversion() — delegates to static with bitResolution
// ---------------------------------------------------------------------------

unittest(test_instance_millis_to_wait_for_conversion) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    sensors.begin(); // bitResolution = 9

    assertEqual((uint16_t)94,  sensors.millisToWaitForConversion());

    sensors.setResolution(10);
    assertEqual((uint16_t)188, sensors.millisToWaitForConversion());

    sensors.setResolution(11);
    assertEqual((uint16_t)375, sensors.millisToWaitForConversion());

    sensors.setResolution(12);
    assertEqual((uint16_t)750, sensors.millisToWaitForConversion());
}

// ---------------------------------------------------------------------------
// autoSaveScratchPad flag — pure in-memory flag, no hardware needed
// ---------------------------------------------------------------------------

unittest(test_auto_save_scratchpad_default) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    sensors.begin();
    // Default must be true (safe default: always persist changes to EEPROM)
    assertTrue(sensors.getAutoSaveScratchPad());
}

unittest(test_auto_save_scratchpad_set_and_get) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    sensors.begin();

    sensors.setAutoSaveScratchPad(false);
    assertFalse(sensors.getAutoSaveScratchPad());

    sensors.setAutoSaveScratchPad(true);
    assertTrue(sensors.getAutoSaveScratchPad());
}

// ---------------------------------------------------------------------------
// hasAlarmHandler / setAlarmHandler — in-memory function pointer, no hardware
// ---------------------------------------------------------------------------

#if REQUIRESALARMS

static void dummyAlarmHandler(const uint8_t* /*addr*/) {}

unittest(test_has_alarm_handler_default) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    // No handler registered: should be false
    assertFalse(sensors.hasAlarmHandler());
}

unittest(test_set_alarm_handler_round_trip) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);

    sensors.setAlarmHandler(dummyAlarmHandler);
    assertTrue(sensors.hasAlarmHandler());

    sensors.setAlarmHandler(nullptr);
    assertFalse(sensors.hasAlarmHandler());
}

#endif  // REQUIRESALARMS

// ---------------------------------------------------------------------------
// request_t operator bool()
// ---------------------------------------------------------------------------

unittest(test_request_t_operator_bool) {
    DallasTemperature::request_t req;

    req.result = true;
    req.timestamp = 0;
    assertTrue((bool)req);

    req.result = false;
    assertFalse((bool)req);
}

unittest_main()

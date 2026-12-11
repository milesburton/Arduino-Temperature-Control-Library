//    FILE: test_external_prs.cpp
//  AUTHOR: Miles Burton
//    DATE: 2026-12-11
// PURPOSE: Tests for fixes and features proposed in external PRs:
//
//   PR #293 (94xhn) — saveScratchPadByIndex / recallScratchPadByIndex
//     were declared in the header but never defined.  Any sketch calling
//     them got a linker error.  PR adds the two missing implementations.
//
//   PR #294 (94xhn) — DS18S20 broadcast conversion wait
//     setResolution(n) with a DS18S20 on the bus set bitResolution to n
//     (e.g. 9) even though DS18S20 always needs a 750 ms conversion.
//     Broadcast requestTemperatures() therefore waited only 94 ms.
//     PR restores bitResolution = 12 after encountering a DS18S20.
//
//   PR #292 (blah188) — begin() addressBook output parameter
//     begin() already enumerates all devices but discards the ROMs.
//     Callers that need addresses must call getAddress() which re-runs
//     SearchROM — an extra pass that can fail on marginal buses.
//     PR adds optional begin(addressBook, maxCount) to capture ROMs
//     during the existing search, with no behaviour change when omitted.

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
// PR #293: saveScratchPadByIndex / recallScratchPadByIndex
// Tests call the functions with an out-of-range index (no devices on bus)
// and verify they return false cleanly rather than crashing or linking error.
// ---------------------------------------------------------------------------

unittest(test_saveScratchPadByIndex_no_device_returns_false) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    sensors.begin();

    assertEqual((uint8_t)0, sensors.getDeviceCount());
    assertFalse(sensors.saveScratchPadByIndex(0));
    assertFalse(sensors.saveScratchPadByIndex(5));
}

unittest(test_recallScratchPadByIndex_no_device_returns_false) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    sensors.begin();

    assertEqual((uint8_t)0, sensors.getDeviceCount());
    assertFalse(sensors.recallScratchPadByIndex(0));
    assertFalse(sensors.recallScratchPadByIndex(5));
}

// ---------------------------------------------------------------------------
// PR #294: DS18S20 broadcast conversion wait
//
// The key invariant: after setResolution(n), if a DS18S20 is present on the
// bus the global bitResolution (and therefore millisToWaitForConversion())
// must be 750 ms, regardless of n.
//
// Without hardware we simulate the DS18S20 path by directly testing that
// the resolution constrain logic and the DS18S20 sentinel return value (12)
// from getResolution(deviceAddress) drive the right wait time.
//
// We also test that setResolution() on a bus with no devices does NOT force
// bitResolution to 12 (DS18S20 path only fires when a DS18S20 is found).
// ---------------------------------------------------------------------------

// getResolution(addr) for a DS18S20 family byte must return 12 (sentinel).
// This is the value setResolution uses to restore the broadcast wait.
unittest(test_ds18s20_getResolution_returns_12_sentinel) {
    uint8_t ds18s20Addr[8] = {DS18S20MODEL, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x00};
    // The address-based getResolution() returns 12 for DS18S20 without
    // touching the bus (family-byte shortcut at the top of the function).
    // We call it via a sensors instance to confirm the sentinel is 12.
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    // No begin() needed — family-byte check is purely in-memory.
    assertEqual((uint8_t)12, sensors.getResolution(ds18s20Addr));
}

// millisToWaitForConversion(12) == 750: confirms the sentinel maps to full wait.
unittest(test_ds18s20_resolution_sentinel_maps_to_750ms) {
    assertEqual((uint16_t)750, DallasTemperature::millisToWaitForConversion(12));
}

// After setResolution(n) with no devices on bus, bitResolution == constrain(n,9,12).
// (No DS18S20 encountered so the override to 12 must NOT fire.)
unittest(test_setResolution_no_ds18s20_keeps_requested_value) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    sensors.begin();

    sensors.setResolution(9);
    assertEqual((uint8_t)9, sensors.getResolution());

    sensors.setResolution(10);
    assertEqual((uint8_t)10, sensors.getResolution());

    sensors.setResolution(11);
    assertEqual((uint8_t)11, sensors.getResolution());

    sensors.setResolution(12);
    assertEqual((uint8_t)12, sensors.getResolution());
}

// Clamping still applies: values outside 9-12 are constrained.
unittest(test_setResolution_clamping_still_applies) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);
    sensors.begin();

    sensors.setResolution(1);
    assertEqual((uint8_t)9, sensors.getResolution());

    sensors.setResolution(15);
    assertEqual((uint8_t)12, sensors.getResolution());
}

// ---------------------------------------------------------------------------
// PR #292: begin() addressBook output parameter
//
// With no devices on the bus, begin() with an addressBook must leave the
// buffer untouched and return 0 devices — confirming the guard
// (devices < maxDeviceCount fires only when a device is found).
// ---------------------------------------------------------------------------

unittest(test_begin_addressBook_no_devices_buffer_untouched) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);

    // Sentinel-fill the buffer; begin() must not overwrite any byte.
    const uint8_t SENTINEL = 0xAB;
    uint8_t book[2 * 8];
    memset(book, SENTINEL, sizeof(book));

    sensors.begin(book, 2);

    assertEqual((uint8_t)0, sensors.getDeviceCount());
    for (size_t i = 0; i < sizeof(book); i++) {
        assertEqual(SENTINEL, book[i]);
    }
}

// begin() with nullptr addressBook (default) must still work correctly —
// no crash, device count correct.
unittest(test_begin_nullptr_addressBook_is_noop) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);

    sensors.begin(nullptr, 0);
    assertEqual((uint8_t)0, sensors.getDeviceCount());

    // Also confirm the no-argument form still compiles and behaves identically.
    sensors.begin();
    assertEqual((uint8_t)0, sensors.getDeviceCount());
}

// begin() with maxDeviceCount == 0 must not write to the buffer even if
// addressBook is non-null — the guard (devices < maxDeviceCount) is false
// for every devices value when maxDeviceCount == 0.
unittest(test_begin_maxDeviceCount_zero_buffer_untouched) {
    OneWire oneWire(ONE_WIRE_BUS);
    DallasTemperature sensors(&oneWire);

    const uint8_t SENTINEL = 0xCD;
    uint8_t book[8];
    memset(book, SENTINEL, sizeof(book));

    sensors.begin(book, 0);  // maxDeviceCount == 0, should never write

    for (size_t i = 0; i < sizeof(book); i++) {
        assertEqual(SENTINEL, book[i]);
    }
}

unittest_main()

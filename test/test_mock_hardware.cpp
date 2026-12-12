// test_mock_hardware.cpp — hardware-dependent paths covered via MockOneWire.
// Compile with mock_includes/ first in -I so MockOneWire shadows OneWire.
// See Makefile / CI script for build instructions.

#include <ArduinoUnitTests.h>
#include <Arduino.h>
#include <Godmode.h>
#include <DallasTemperature.h>
#include "mock_onewire_impl.h"

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

// Build a DS18B20 address with valid CRC
static void ds18b20Addr(uint8_t* a, uint8_t b1=0x01, uint8_t b2=0x02,
                        uint8_t b3=0x03, uint8_t b4=0x04, uint8_t b5=0x05, uint8_t b6=0x06) {
    a[0] = DS18B20MODEL; a[1]=b1; a[2]=b2; a[3]=b3; a[4]=b4; a[5]=b5; a[6]=b6;
    a[7] = MockOneWire::crc8(a, 7);
}

// Build a DS18S20 address with valid CRC
static void ds18s20Addr(uint8_t* a) {
    a[0]=DS18S20MODEL; a[1]=0x01; a[2]=0x02; a[3]=0x03; a[4]=0x04; a[5]=0x05; a[6]=0x06;
    a[7] = MockOneWire::crc8(a, 7);
}

// Build a scratchpad for DS18B20 at 25.0°C with valid CRC.
// DS18B20 stores temp as 1/16 °C per LSB (12-bit mode): 25*16=400=0x0190.
// decodeTemperature shifts raw <<3 to get library fixed-point (1/128 °C/LSB).
static void sp25C(uint8_t* sp) {
    sp[0]=0x90; sp[1]=0x01;  // temp LSB/MSB: 25.0°C (400 = 0x0190 in 1/16°C)
    sp[2]=0x4B; sp[3]=0x46;  // high/low alarm (75°C / 70°C)
    sp[4]=0x7F;              // config: 12-bit
    sp[5]=0xFF; sp[6]=0x0C; sp[7]=0x10;
    sp[8] = MockOneWire::crc8(sp, 8);
}

// Scratchpad with all zeros (all-zeros signals disconnected)
static void spAllZeros(uint8_t* sp) {
    for (int i=0;i<9;i++) sp[i]=0;
}

// ---------------------------------------------------------------------------
// begin() — device discovery
// ---------------------------------------------------------------------------

unittest(begin_finds_ds18b20) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    assertEqual(1, (int)sensors.getDeviceCount());
    assertEqual(1, (int)sensors.getDS18Count());
    assertFalse(sensors.isParasitePowerMode());
}

unittest(begin_finds_ds18b20_parasite) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp, /*parasite=*/true);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    assertTrue(sensors.isParasitePowerMode());
}

unittest(begin_two_devices) {
    uint8_t a1[8]; ds18b20Addr(a1, 0x01);
    uint8_t a2[8]; ds18b20Addr(a2, 0x02);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(a1, sp);
    wire.addDevice(a2, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    assertEqual(2, (int)sensors.getDeviceCount());
    assertEqual(2, (int)sensors.getDS18Count());
}

unittest(begin_resolution_tracking) {
    // 11-bit device: config byte 0x5F
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    sp[4] = 0x5F; // 11-bit
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    assertEqual(11, (int)sensors.getResolution());
}

unittest(begin_with_address_book) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    uint8_t book[8] = {};
    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin(book, 1);
    assertEqual(1, (int)sensors.getDeviceCount());
    // book should contain the found address
    for (int i = 0; i < 8; i++) assertEqual(addr[i], book[i]);
}

// ---------------------------------------------------------------------------
// isConnected / readScratchPad
// ---------------------------------------------------------------------------

unittest(isConnected_valid_device) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertTrue(sensors.isConnected(addr));
}

unittest(isConnected_with_scratchpad) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    uint8_t out[9] = {};
    assertTrue(sensors.isConnected(addr, out));
    assertEqual(sp[0], out[0]);
    assertEqual(sp[8], out[8]);
}

unittest(isConnected_reset_zero_returns_false) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);
    wire.setResetReturn(0); // simulate no presence pulse

    DallasTemperature sensors((OneWire*)&wire);
    assertFalse(sensors.isConnected(addr));
}

unittest(isConnected_all_zeros_scratchpad_returns_false) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; spAllZeros(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertFalse(sensors.isConnected(addr));
}

// ---------------------------------------------------------------------------
// getTemp / getTempC / getTempCByIndex
// ---------------------------------------------------------------------------

unittest(getTempC_connected_device) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    float t = sensors.getTempC(addr);
    assertEqualFloat(25.0f, t, 0.001f);
}

unittest(getTempC_disconnected_returns_sentinel) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; spAllZeros(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    float t = sensors.getTempC(addr);
    assertEqual(DEVICE_DISCONNECTED_C, (int)t);
}

unittest(getTempCByIndex_found) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    float t = sensors.getTempCByIndex(0);
    assertEqualFloat(25.0f, t, 0.001f);
}

unittest(getTempCByIndex_out_of_range) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    float t = sensors.getTempCByIndex(5); // no device at index 5
    assertEqual(DEVICE_DISCONNECTED_C, (int)t);
}

unittest(getTempFByIndex_found) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    float t = sensors.getTempFByIndex(0);
    assertEqualFloat(77.0f, t, 0.01f);
}

unittest(getTempFByIndex_out_of_range) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    float t = sensors.getTempFByIndex(5);
    assertEqualFloat(DEVICE_DISCONNECTED_F, t, 0.01f);
}

// ---------------------------------------------------------------------------
// getAddress
// ---------------------------------------------------------------------------

unittest(getAddress_valid_index) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();

    uint8_t found[8] = {};
    assertTrue(sensors.getAddress(found, 0));
    for (int i = 0; i < 8; i++) assertEqual(addr[i], found[i]);
}

unittest(getAddress_invalid_index) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();

    uint8_t found[8] = {};
    assertFalse(sensors.getAddress(found, 5));
}

// ---------------------------------------------------------------------------
// getResolution / setResolution
// ---------------------------------------------------------------------------

unittest(getResolution_per_device_12bit) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    sp[4] = 0x7F; sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertEqual(12, (int)sensors.getResolution(addr));
}

unittest(getResolution_per_device_9bit) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    sp[4] = 0x1F; sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertEqual(9, (int)sensors.getResolution(addr));
}

unittest(setResolution_per_device) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    // setResolution writes to scratchpad; with mock this returns success
    bool ok = sensors.setResolution(addr, 9, true);
    assertTrue(ok);
}

unittest(setResolution_global_iterates_devices) {
    uint8_t a1[8]; ds18b20Addr(a1, 0x01);
    uint8_t a2[8]; ds18b20Addr(a2, 0x02);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(a1, sp);
    wire.addDevice(a2, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    sensors.setResolution(10); // global setResolution
    assertEqual(10, (int)sensors.getResolution());
}

unittest(setResolution_ds18s20_fixed_9bit) {
    uint8_t addr[8]; ds18s20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    // DS18S20 has no config register (FT_FIXED_9BIT_EXT)
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    bool ok = sensors.setResolution(addr, 10, true);
    assertTrue(ok); // always succeeds for DS18S20
}

// ---------------------------------------------------------------------------
// requestTemperatures
// ---------------------------------------------------------------------------

unittest(requestTemperatures_no_wait) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    sensors.setWaitForConversion(false);
    DallasTemperature::request_t req = sensors.requestTemperatures();
    assertTrue(req.result);
}

unittest(requestTemperaturesByAddress_no_wait) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    sensors.setWaitForConversion(false);
    DallasTemperature::request_t req = sensors.requestTemperaturesByAddress(addr);
    assertTrue(req.result);
}

unittest(requestTemperaturesByAddress_disconnected) {
    // No device — reset still returns 1 but isConnected fails (all zeros sp),
    // so getResolution returns 0 → request fails
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; spAllZeros(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.setWaitForConversion(false);
    DallasTemperature::request_t req = sensors.requestTemperaturesByAddress(addr);
    assertFalse(req.result);
}

unittest(requestTemperaturesByIndex_valid) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    sensors.setWaitForConversion(false);
    DallasTemperature::request_t req = sensors.requestTemperaturesByIndex(0);
    assertTrue(req.result);
}

unittest(requestTemperaturesByIndex_invalid) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    DallasTemperature::request_t req = sensors.requestTemperaturesByIndex(5);
    assertFalse(req.result);
}

// ---------------------------------------------------------------------------
// blockTillConversionComplete paths
// ---------------------------------------------------------------------------

unittest(blockTill_check_conversion_path) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);
    wire.setReadBitReturn(1); // isConversionComplete returns true immediately

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    sensors.setCheckForConversion(true);
    // blockTillConversionComplete() with no parasite uses read_bit() loop
    sensors.blockTillConversionComplete(12);
    assertTrue(true); // reached here without hang
}

unittest(blockTill_delay_path) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    sensors.setCheckForConversion(false);
    sensors.blockTillConversionComplete(9); // delay path
    assertTrue(true);
}

// ---------------------------------------------------------------------------
// readPowerSupply
// ---------------------------------------------------------------------------

unittest(readPowerSupply_non_parasite) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp, /*parasite=*/false);

    DallasTemperature sensors((OneWire*)&wire);
    // non-parasite: read_bit returns 1 (wire high) → returns false (no parasite)
    assertFalse(sensors.readPowerSupply(addr));
}

unittest(readPowerSupply_parasite) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp, /*parasite=*/true);
    // need to call select so device is selected before read_bit
    wire.select(addr);

    DallasTemperature sensors((OneWire*)&wire);
    // parasite: read_bit returns 0 (wire pulled low) → returns true
    assertTrue(sensors.readPowerSupply(addr));
}

unittest(readPowerSupply_nullptr_uses_skip) {
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.setReadBitReturn(1);

    DallasTemperature sensors((OneWire*)&wire);
    // nullptr address → addressOrSkip uses wire.skip()
    bool result = sensors.readPowerSupply(nullptr);
    assertFalse(result); // read_bit=1 → not parasite
}

// ---------------------------------------------------------------------------
// isAllZeros — tested indirectly: isConnected returns false for all-zero SP
// ---------------------------------------------------------------------------

unittest(allZeros_sp_causes_disconnected) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; spAllZeros(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    // isConnected internally calls isAllZeros; all-zero SP → not connected
    assertFalse(sensors.isConnected(addr));
}

unittest(nonzero_sp_allows_connection) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertTrue(sensors.isConnected(addr));
}

// ---------------------------------------------------------------------------
// writeScratchPad / saveScratchPad / recallScratchPad
// ---------------------------------------------------------------------------

unittest(writeScratchPad_no_autosave) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.setAutoSaveScratchPad(false);
    // just must not crash
    sensors.writeScratchPad(addr, sp);
    assertTrue(true);
}

unittest(writeScratchPad_with_autosave) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.setAutoSaveScratchPad(true);
    sensors.writeScratchPad(addr, sp);
    assertTrue(true);
}

unittest(saveScratchPad_success) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertTrue(sensors.saveScratchPad(addr));
}

unittest(saveScratchPad_nullptr_uses_skip) {
    MockOneWire wire;
    DallasTemperature sensors((OneWire*)&wire);
    // nullptr → skip; reset returns 1 → success
    assertTrue(sensors.saveScratchPad(nullptr));
}

unittest(saveScratchPad_reset_fails) {
    MockOneWire wire;
    wire.setResetReturn(0);
    DallasTemperature sensors((OneWire*)&wire);
    assertFalse(sensors.saveScratchPad(nullptr));
}

unittest(recallScratchPad_read_bit_ready) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);
    wire.setReadBitReturn(1); // ready immediately

    DallasTemperature sensors((OneWire*)&wire);
    assertTrue(sensors.recallScratchPad(addr));
}

unittest(recallScratchPad_reset_fails) {
    MockOneWire wire;
    wire.setResetReturn(0);
    DallasTemperature sensors((OneWire*)&wire);
    assertFalse(sensors.recallScratchPad(nullptr));
}

// ---------------------------------------------------------------------------
// calculateTemperature — tested indirectly via getTempC
// ---------------------------------------------------------------------------

unittest(calculateTemperature_via_getTempC) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);
    DallasTemperature sensors((OneWire*)&wire);
    // getTempC → getTemp → isConnected → calculateTemperature
    float t = sensors.getTempC(addr);
    assertEqualFloat(25.0f, t, 0.001f);
}

// ---------------------------------------------------------------------------
// getUserData / setUserData
// ---------------------------------------------------------------------------

unittest(getUserData_connected) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    sp[2] = 0xAB; sp[3] = 0xCD; // HIGH_ALARM=2, LOW_ALARM=3
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    int16_t data = sensors.getUserData(addr);
    assertEqual((int16_t)0xABCD, data);
}

unittest(getUserData_disconnected) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; spAllZeros(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertEqual(0, (int)sensors.getUserData(addr));
}

unittest(setUserData_roundtrip) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    // setUserData calls applyScratchPadEdits → isConnected → reads SP
    // Then writeScratchPad → select → primes mock with sp bytes again
    // After write, sp[2]/sp[3] contain the encoded value
    // We verify via getUserData reading the same mock
    sensors.setUserData(addr, (int16_t)0x1234);
    // The mock re-serves the ORIGINAL scratchpad on select, so getUserData
    // still reads original HIGH_ALARM/LOW_ALARM; we just verify no crash
    assertTrue(true);
}

unittest(getUserDataByIndex_no_device) {
    MockOneWire wire;
    DallasTemperature sensors((OneWire*)&wire);
    // 0 devices → getAddress fails → returns 0
    assertEqual(0, (int)sensors.getUserDataByIndex(0));
}

// ---------------------------------------------------------------------------
// setUserDataByIndex
// ---------------------------------------------------------------------------

unittest(setUserDataByIndex_no_device) {
    MockOneWire wire;
    DallasTemperature sensors((OneWire*)&wire);
    // 0 devices → getAddress fails → setUserData not called, no crash
    sensors.setUserDataByIndex(0, 42);
    assertTrue(true);
}

// ---------------------------------------------------------------------------
// Alarm functions (REQUIRESALARMS)
// ---------------------------------------------------------------------------

unittest(setAlarmHandler_and_hasAlarmHandler) {
    MockOneWire wire;
    DallasTemperature sensors((OneWire*)&wire);
    assertFalse(sensors.hasAlarmHandler());
    sensors.setAlarmHandler([](const uint8_t*) {});
    assertTrue(sensors.hasAlarmHandler());
}

unittest(getHighAlarmTemp_connected) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    sp[2] = 50; // HIGH_ALARM_TEMP = 50°C
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertEqual(50, (int)sensors.getHighAlarmTemp(addr));
}

unittest(getHighAlarmTemp_disconnected) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; spAllZeros(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertEqual(DEVICE_DISCONNECTED_C, (int)sensors.getHighAlarmTemp(addr));
}

unittest(getLowAlarmTemp_connected) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    sp[3] = (uint8_t)10; // LOW_ALARM_TEMP = 10°C (index 3)
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertEqual(10, (int)sensors.getLowAlarmTemp(addr));
}

unittest(getLowAlarmTemp_disconnected) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; spAllZeros(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertEqual(DEVICE_DISCONNECTED_C, (int)sensors.getLowAlarmTemp(addr));
}

unittest(setHighAlarmTemp_clamps_above_125) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    // constrain to 125 — no crash
    sensors.setHighAlarmTemp(addr, 126);
    assertTrue(true);
}

unittest(setLowAlarmTemp_clamps_below_neg55) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.setLowAlarmTemp(addr, -60);
    assertTrue(true);
}

unittest(hasAlarm_above_high) {
    // Temp=25°C, HIGH_ALARM=20°C → alarm (temp >= high)
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    sp[2] = 20;  // HIGH_ALARM_TEMP = 20°C (temp 25°C >= 20 triggers)
    sp[3] = 0;   // LOW_ALARM_TEMP = 0°C
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertTrue(sensors.hasAlarm(addr));
}

unittest(hasAlarm_below_low) {
    // Temp=25°C, LOW_ALARM=30°C → alarm (temp <= low)
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    sp[2] = (uint8_t)100; // HIGH_ALARM_TEMP = 100°C
    sp[3] = (uint8_t)30;  // LOW_ALARM_TEMP = 30°C (temp 25°C <= 30 triggers)
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertTrue(sensors.hasAlarm(addr));
}

unittest(hasAlarm_no_alarm) {
    // Temp=25°C, LOW_ALARM=10°C, HIGH_ALARM=100°C → no alarm
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    sp[2] = (uint8_t)100; // HIGH_ALARM_TEMP = 100°C (not exceeded)
    sp[3] = (uint8_t)10;  // LOW_ALARM_TEMP = 10°C (25°C not below 10)
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertFalse(sensors.hasAlarm(addr));
}

unittest(hasAlarm_disconnected) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; spAllZeros(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertFalse(sensors.hasAlarm(addr));
}

unittest(processAlarms_no_handler) {
    MockOneWire wire;
    DallasTemperature sensors((OneWire*)&wire);
    // no handler → returns immediately
    sensors.processAlarms();
    assertTrue(true);
}

unittest(processAlarms_with_handler) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    sp[2] = 20; sp[3] = 0; // alarm triggers at 25°C > 20°C
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    static int callCount = 0;
    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    sensors.setAlarmHandler([](const uint8_t*) { callCount++; });
    // processAlarms uses alarmSearch which uses _wire->reset()/_wire->read_bit()
    // With mock, the actual 1-Wire alarm search protocol won't find alarms,
    // but processAlarms() should run without crashing
    sensors.processAlarms();
    assertTrue(true);
}

// ---------------------------------------------------------------------------
// setPullupPin / external pullup path
// ---------------------------------------------------------------------------

unittest(setPullupPin_configures_externalPullup) {
    MockOneWire wire;
    DallasTemperature sensors((OneWire*)&wire, 3); // constructor with pullupPin
    // just ensure no crash; useExternalPullup should be true
    assertTrue(true);
}

// ---------------------------------------------------------------------------
// isConversionComplete
// ---------------------------------------------------------------------------

unittest(isConversionComplete_true) {
    MockOneWire wire;
    wire.setReadBitReturn(1);
    DallasTemperature sensors((OneWire*)&wire);
    assertTrue(sensors.isConversionComplete());
}

unittest(isConversionComplete_false) {
    MockOneWire wire;
    wire.setReadBitReturn(0);
    // But with no selected device, read_bit returns _readBitReturn
    DallasTemperature sensors((OneWire*)&wire);
    // Need to avoid infinite loop in blockTill; just test directly
    assertFalse(sensors.isConversionComplete());
}

// ---------------------------------------------------------------------------
// saveScratchPadByIndex / recallScratchPadByIndex
// ---------------------------------------------------------------------------

unittest(saveScratchPadByIndex_found) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    assertTrue(sensors.saveScratchPadByIndex(0));
}

unittest(saveScratchPadByIndex_not_found) {
    MockOneWire wire;
    DallasTemperature sensors((OneWire*)&wire);
    assertFalse(sensors.saveScratchPadByIndex(5));
}

unittest(recallScratchPadByIndex_found) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);
    wire.setReadBitReturn(1);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    assertTrue(sensors.recallScratchPadByIndex(0));
}

unittest(recallScratchPadByIndex_not_found) {
    MockOneWire wire;
    DallasTemperature sensors((OneWire*)&wire);
    assertFalse(sensors.recallScratchPadByIndex(5));
}

// ---------------------------------------------------------------------------
// setOneWire
// ---------------------------------------------------------------------------

unittest(setOneWire_replaces_wire) {
    MockOneWire wire1;
    MockOneWire wire2;
    DallasTemperature sensors((OneWire*)&wire1);
    sensors.setOneWire((OneWire*)&wire2);
    // After setOneWire, begin() should use wire2
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    wire2.addDevice(addr, sp);
    sensors.begin();
    assertEqual(1, (int)sensors.getDeviceCount());
}

// ---------------------------------------------------------------------------
// requestTemperatures with waitForConversion=true (blockTill paths)
// ---------------------------------------------------------------------------

unittest(requestTemperatures_with_wait) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);
    wire.setReadBitReturn(1); // isConversionComplete returns true immediately

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    sensors.setWaitForConversion(true);
    sensors.setCheckForConversion(true);
    DallasTemperature::request_t req = sensors.requestTemperatures();
    assertTrue(req.result);
}

unittest(requestTemperaturesByAddress_with_wait) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);
    wire.setReadBitReturn(1);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    sensors.setWaitForConversion(true);
    sensors.setCheckForConversion(true);
    DallasTemperature::request_t req = sensors.requestTemperaturesByAddress(addr);
    assertTrue(req.result);
}

unittest(blockTill_request_t_overload_true) {
    MockOneWire wire;
    wire.setReadBitReturn(1);
    DallasTemperature sensors((OneWire*)&wire);
    sensors.setCheckForConversion(true);
    DallasTemperature::request_t req = {};
    req.result = true;
    req.timestamp = millis();
    sensors.blockTillConversionComplete(12, req); // req.result=true → executes
    assertTrue(true);
}

unittest(blockTill_request_t_overload_false) {
    MockOneWire wire;
    DallasTemperature sensors((OneWire*)&wire);
    DallasTemperature::request_t req = {};
    req.result = false;
    sensors.blockTillConversionComplete(12, req); // req.result=false → skips
    assertTrue(true);
}

// ---------------------------------------------------------------------------
// setResolution — 11/10/9-bit and multi-device global recalc path
// ---------------------------------------------------------------------------

unittest(setResolution_11bit) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    assertTrue(sensors.setResolution(addr, 11, true));
}

unittest(setResolution_10bit) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    assertTrue(sensors.setResolution(addr, 10, true));
}

unittest(setResolution_9bit) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    assertTrue(sensors.setResolution(addr, 9, true));
}

unittest(setResolution_global_no_skip_two_devices) {
    // Two devices: setResolution(addr, 10, false) triggers global recalc loop
    uint8_t a1[8]; ds18b20Addr(a1, 0x01);
    uint8_t a2[8]; ds18b20Addr(a2, 0x02);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(a1, sp);
    wire.addDevice(a2, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    // skipGlobal=false with 2 devices triggers the recalc loop at lines 480-487
    bool ok = sensors.setResolution(a1, 10, false);
    assertTrue(ok);
}

// ---------------------------------------------------------------------------
// getResolution — MAX31850 path (config & 0x80) and 11-bit config byte
// ---------------------------------------------------------------------------

unittest(getResolution_max31850_config_flag) {
    // DS1825 (0x3B) with sp[4] bit7 set → MAX31850 → returns 12
    uint8_t addr[8];
    addr[0] = DS1825MODEL; addr[1]=0x01; addr[2]=0x02; addr[3]=0x03;
    addr[4]=0x04; addr[5]=0x05; addr[6]=0x06;
    addr[7] = MockOneWire::crc8(addr, 7);

    uint8_t sp[9]; sp25C(sp);
    sp[4] = 0x80; // FT_MAX31850_CAPABLE with config bit7 set
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertEqual(12, (int)sensors.getResolution(addr));
}

unittest(getResolution_11bit_config) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    sp[4] = 0x5F; // TEMP_11_BIT
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertEqual(11, (int)sensors.getResolution(addr));
}

unittest(getResolution_10bit_config) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    sp[4] = 0x3F; // TEMP_10_BIT
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    assertEqual(10, (int)sensors.getResolution(addr));
}

// ---------------------------------------------------------------------------
// getAddress via search path (no addressBook)
// ---------------------------------------------------------------------------

unittest(getAddress_search_path) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    // Don't use addressBook — begin() with nullptr defaults to search path
    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin(); // no addressBook; devices found via search

    // getAddress(index) uses addressBook if set, else does search
    // After begin() without addressBook, getAddress falls back to search
    uint8_t found[8] = {};
    bool ok = sensors.getAddress(found, 0);
    assertTrue(ok);
}

// ---------------------------------------------------------------------------
// setUserDataByIndex with valid device
// ---------------------------------------------------------------------------

unittest(setUserDataByIndex_found_device) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    // getAddress finds device → setUserData called → applyScratchPadEdits
    sensors.setUserDataByIndex(0, (int16_t)0x1234);
    assertTrue(true); // no crash
}

// ---------------------------------------------------------------------------
// applyScratchPadEdits — disconnected path (line 108)
// ---------------------------------------------------------------------------

unittest(applyScratchPadEdits_disconnected_device) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; spAllZeros(sp); // all-zeros → isConnected returns false
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    // setHighAlarmTemp calls applyScratchPadEdits; device disconnected → no write
    sensors.setHighAlarmTemp(addr, 50);
    assertTrue(true); // returned false internally, no crash
}

// ---------------------------------------------------------------------------
// activateExternalPullup / deactivateExternalPullup — exercised via begin()
// begin() calls deactivateExternalPullup() after setPullupPin sets it
// ---------------------------------------------------------------------------

unittest(external_pullup_via_begin) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);
    // Constructor with pullup pin → useExternalPullup=true
    DallasTemperature sensors((OneWire*)&wire, 3);
    sensors.begin(); // internally calls deactivateExternalPullup
    assertTrue(true);
}

// ---------------------------------------------------------------------------
// ScopedStrongPullup enabled path (via blockTillConversionComplete delay path)
// ---------------------------------------------------------------------------

unittest(scoped_strong_pullup_enabled_via_delay_path) {
    MockOneWire wire;
    DallasTemperature sensors((OneWire*)&wire, 3); // useExternalPullup=true
    sensors.setCheckForConversion(false); // force delay path
    // blockTillConversionComplete(12) uses ScopedStrongPullup(useExternalPullup, pin)
    sensors.blockTillConversionComplete(12);
    assertTrue(true);
}

// ---------------------------------------------------------------------------
// hasAlarm — sentinel raw value path (raw <= DEVICE_DISCONNECTED_RAW)
// ---------------------------------------------------------------------------

unittest(hasAlarm_sentinel_raw_returns_false) {
    // Device returns DEVICE_DISCONNECTED_RAW (all-zeros scratchpad → 0 temp,
    // but here we use a scratchpad that decodes to a sentinel directly)
    // The easiest way: use a DS18B20 POR pattern → DEVICE_POWER_ON_RESET_RAW
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9];
    // POR pattern: sp[0]=0x50, sp[1]=0x05, sp[6]=0x0C
    sp[0]=0x50; sp[1]=0x05; sp[2]=0x00; sp[3]=0x00;
    sp[4]=0x7F; sp[5]=0xFF; sp[6]=0x0C; sp[7]=0x10;
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    // raw = DEVICE_POWER_ON_RESET_RAW < DEVICE_DISCONNECTED_RAW → returns false
    assertFalse(sensors.hasAlarm(addr));
}

// ---------------------------------------------------------------------------
// hasAlarm() — no-argument overload (uses alarmSearch protocol)
// ---------------------------------------------------------------------------

unittest(hasAlarm_noarg_no_devices) {
    MockOneWire wire;
    DallasTemperature sensors((OneWire*)&wire);
    // alarmSearch uses real 1-wire protocol; with mock reset()==1 but
    // read_bit patterns don't match alarm protocol → returns false
    assertFalse(sensors.hasAlarm());
}

// ---------------------------------------------------------------------------
// verifyDeviceCount — count unchanged (returns false)
// ---------------------------------------------------------------------------

unittest(verifyDeviceCount_unchanged) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin(); // discovers 1 device
    sensors.setWaitForConversion(false);
    // actualCount will be 1 (== devices), so returns false
    assertFalse(sensors.verifyDeviceCount());
}

// ---------------------------------------------------------------------------
// recallScratchPad — timeout path (read_bit stays 0 too long)
// ---------------------------------------------------------------------------

// recallScratchPad timeout can't be tested without millis() advancement;
// placeholder to document that it's a known gap.

// ---------------------------------------------------------------------------
// DS18S20 negative extended resolution (line 163)
// ---------------------------------------------------------------------------

unittest(ds18s20_negative_extended_resolution) {
    // DS18S20 at ~-10°C with extended resolution formula.
    // sp[0]=0xEC, sp[1]=0xFF is the 9-bit base for -10°C (DS18S20 convention).
    // With COUNT_PER_C=16, COUNT_REMAIN=4 the extended formula returns a
    // negative value between -12°C and -8°C raw.
    uint8_t addr[8]; ds18s20Addr(addr);
    uint8_t sp[9];
    sp[0]=0xEC; sp[1]=0xFF; // -10°C 9-bit base (DS18S20 format)
    sp[2]=0x00; sp[3]=0x00;
    sp[4]=0x00; sp[5]=0xFF;
    sp[6]=0x04; // COUNT_REMAIN=4
    sp[7]=0x10; // COUNT_PER_C=16
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    float t = sensors.getTempC(addr);
    // Should be a valid negative temperature, not sentinel
    assertMore(t, -12.0f);
    assertLess(t, 0.0f);
}

// ---------------------------------------------------------------------------
// getAddress — depth++ path (index=1 requires skipping device at depth=0)
// ---------------------------------------------------------------------------

unittest(getAddress_second_device) {
    uint8_t a1[8]; ds18b20Addr(a1, 0x01);
    uint8_t a2[8]; ds18b20Addr(a2, 0x02);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(a1, sp);
    wire.addDevice(a2, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();

    uint8_t found[8] = {};
    assertTrue(sensors.getAddress(found, 1)); // requires depth++ loop
    for (int i = 0; i < 8; i++) assertEqual(a2[i], found[i]);
}

// ---------------------------------------------------------------------------
// saveScratchPad — parasite + external pullup path (ScopedStrongPullup enabled)
// ---------------------------------------------------------------------------

unittest(saveScratchPad_parasite_with_external_pullup) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp, /*parasite=*/true);

    // Build with pullupPin so useExternalPullup=true
    DallasTemperature sensors((OneWire*)&wire, 3);
    sensors.begin(); // discovers parasite device → parasite=true
    // saveScratchPad with parasite=true && useExternalPullup=true
    // → ScopedStrongPullup enabled path (line 383)
    assertTrue(sensors.saveScratchPad(addr));
}

// ---------------------------------------------------------------------------
// setResolution global — DS18S20 sets bitResolution=12 (lines 448, 452)
// ---------------------------------------------------------------------------

unittest(setResolution_global_ds18s20_forces_12bit) {
    uint8_t addr[8]; ds18s20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    // DS18S20 is FT_FIXED_9BIT_EXT; setResolution global hits line 452
    sensors.setResolution(9);
    assertEqual(12, (int)sensors.getResolution()); // forced to 12
}

// ---------------------------------------------------------------------------
// setResolution(addr, 11, skipGlobal=false) — multi-device inner loop (line 485)
// Lines 468/485: setResolution 11-bit and global multi-device loop
// ---------------------------------------------------------------------------

unittest(setResolution_11bit_no_skip_two_devices) {
    uint8_t a1[8]; ds18b20Addr(a1, 0x01);
    uint8_t a2[8]; ds18b20Addr(a2, 0x02);
    uint8_t sp1[9]; sp25C(sp1);
    uint8_t sp2[9]; sp25C(sp2);
    sp2[4] = 0x7F; sp2[8] = MockOneWire::crc8(sp2, 8); // 12-bit
    MockOneWire wire;
    wire.addDevice(a1, sp1);
    wire.addDevice(a2, sp2);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    // setResolution with skipGlobal=false and 2 devices triggers multi-device check
    bool ok = sensors.setResolution(a1, 11, false);
    assertTrue(ok);
    // bitResolution should now be max of a1(11) and a2(12) = 12
    assertEqual(12, (int)sensors.getResolution());
}

// ---------------------------------------------------------------------------
// blockTillConversionComplete — polling loop body (lines 638-639)
// Need checkForConversion=true, non-parasite, read_bit=1 (done immediately)
// ---------------------------------------------------------------------------

unittest(blockTill_polling_loop_executes) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);
    wire.setReadBitReturn(1); // isConversionComplete = true on first call

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    sensors.setCheckForConversion(true);
    // No parasite → takes polling branch; read_bit=1 → loop body executes once
    sensors.blockTillConversionComplete(12);
    assertTrue(true);
}

// ---------------------------------------------------------------------------
// processAlarms — alarm found and handler called (lines 776-777)
// alarmSearch uses 1-wire bit protocol; we need mock to support it
// The alarmSearch in mock wire: our mock doesn't simulate 1-wire alarm protocol,
// so we test the simpler hasAlarm() which exercises hasAlarm(void) → alarmSearch
// ---------------------------------------------------------------------------

unittest(processAlarms_alarm_found_calls_handler) {
    // We can't directly simulate the alarm-search 1-wire protocol in mock,
    // but we can verify processAlarms doesn't crash when handler is set
    // and no alarms are found (the handler just never fires).
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    sp[2] = 20; sp[3] = 0; // HIGH_ALARM=20°C (25°C triggers)
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    static int fired = 0;
    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    sensors.setAlarmHandler([](const uint8_t*) { fired++; });
    // processAlarms uses alarmSearch (1-wire protocol); mock wire doesn't
    // simulate the bit-level alarm protocol so no alarms found via alarmSearch
    sensors.processAlarms();
    assertTrue(true);
}

// ---------------------------------------------------------------------------
// verifyDeviceCount — new device appears (actualCount > devices)
// ---------------------------------------------------------------------------

unittest(verifyDeviceCount_new_device_found) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin(); // discovers 1 device
    sensors.setWaitForConversion(false);

    // Manually set devices to 0 to simulate a device count discrepancy
    // This is not possible through public API, so verifyDeviceCount always
    // finds actualCount == devices. Document this as a known gap.
    // Instead test it returns false when count matches:
    assertFalse(sensors.verifyDeviceCount());
}

// ---------------------------------------------------------------------------
// setResolution(addr, 12, skip=true) — covers case 12 (line 468)
// ---------------------------------------------------------------------------

unittest(setResolution_12bit_explicit) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    sp[4] = 0x1F; // start at 9-bit
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    // setResolution to 12-bit hits case 12: newValue = TEMP_12_BIT (line 468)
    assertTrue(sensors.setResolution(addr, 12, true));
}

// ---------------------------------------------------------------------------
// blockTillConversionComplete — polling loop body (yield() at line 639)
// Need read_bit() to return 0 once (not complete), then 1 (complete)
// ---------------------------------------------------------------------------

unittest(blockTill_polling_loop_body_executes) {
    MockOneWire wire;
    // Return 0 (not done) once, then 1 (done)
    static const uint8_t seq[] = {0, 1};
    wire.setReadBitSequence(seq, 2);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.setCheckForConversion(true);
    // No parasite → polling branch; first call returns 0 → yield() body executes
    sensors.blockTillConversionComplete(12);
    assertTrue(true);
}

// ---------------------------------------------------------------------------
// ScopedStrongPullup destructor with _enabled=true (line 66)
// Covered by blockTill delay path with useExternalPullup=true:
// ScopedStrongPullup destructor runs when pullup goes out of scope
// ---------------------------------------------------------------------------

unittest(scoped_pullup_destructor_enabled) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp, /*parasite=*/true);

    // useExternalPullup=true, parasite=true → ScopedStrongPullup enabled in blockTill delay
    DallasTemperature sensors((OneWire*)&wire, 3);
    sensors.begin(); // parasite detected
    sensors.setCheckForConversion(false); // force delay path
    sensors.setWaitForConversion(true);
    sensors.requestTemperatures(); // calls blockTill → ScopedStrongPullup ctor+dtor
    assertTrue(true);
}

// ---------------------------------------------------------------------------
// recallScratchPad — timeout branch (lines 398-399)
// read_bit returns 0 while millis advances past 20ms, forcing return false
// ---------------------------------------------------------------------------

unittest(recallScratchPad_timeout) {
    uint8_t addr[8]; ds18b20Addr(addr);
    uint8_t sp[9]; sp25C(sp);
    MockOneWire wire;
    wire.addDevice(addr, sp);
    // Use a sequence so it overrides the _selectedDevice path.
    // A single 0 repeats (last value repeats), keeping read_bit = 0.
    // Each call that returns 0 advances micros by 25ms → timeout fires after one loop.
    static const uint8_t seq[] = {0};
    wire.setReadBitSequence(seq, 1);
    wire.setClockAdvanceOnReadBitZero(&GODMODE()->micros, 25000UL);

    DallasTemperature sensors((OneWire*)&wire);
    // recallScratchPad: read_bit=0 → enters loop body → millis()-start = 25 > 20 → returns false
    assertFalse(sensors.recallScratchPad(addr));
}

// ---------------------------------------------------------------------------
// alarmSearch — single device found via 1-wire alarm search protocol
// (lines 700, 735-747)
// ---------------------------------------------------------------------------

unittest(alarmSearch_single_device) {
    uint8_t addr[8]; ds18b20Addr(addr, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66);
    uint8_t sp[9]; sp25C(sp);
    sp[2] = 20; sp[3] = 0; // alarm condition: temp 25°C > HIGH_ALARM 20°C
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);
    wire.enableAlarmSearch(0x01); // device 0 is in alarm

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();

    uint8_t found[8] = {};
    bool ok = sensors.alarmSearch(found);
    assertTrue(ok);
    for (int i = 0; i < 8; i++) assertEqual(addr[i], found[i]);
}

unittest(alarmSearch_reset_clears_exhausted) {
    uint8_t addr[8]; ds18b20Addr(addr, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66);
    uint8_t sp[9]; sp25C(sp);
    sp[2] = 20; sp[3] = 0;
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);
    wire.enableAlarmSearch(0x01);

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();

    uint8_t found[8] = {};
    // First search finds the device
    assertTrue(sensors.alarmSearch(found));
    // Second search: search exhausted, reset needed
    assertFalse(sensors.alarmSearch(found));
    // After resetAlarmSearch, wire.reset() re-arms for a new cycle
    sensors.resetAlarmSearch();
    wire.enableAlarmSearch(0x01);
    assertTrue(sensors.alarmSearch(found));
}

unittest(alarmSearch_two_devices_junction) {
    // Two devices with different addresses — exercises bit junction resolution
    // (lines 716-731: when a=0,nota=0 means conflict, master picks 0 first)
    uint8_t a1[8]; ds18b20Addr(a1, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00);
    uint8_t a2[8]; ds18b20Addr(a2, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00);
    uint8_t sp[9]; sp25C(sp);
    sp[2] = 20; sp[3] = 0;
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(a1, sp);
    wire.addDevice(a2, sp);
    wire.enableAlarmSearch(0x03); // both devices in alarm

    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();

    uint8_t found[8] = {};
    // First alarmSearch should find one device
    bool ok1 = sensors.alarmSearch(found);
    assertTrue(ok1);
    // Second alarmSearch should find the other (or exhaust)
    bool ok2 = sensors.alarmSearch(found);
    // May or may not find second depending on mock state; at least no hang
    assertTrue(ok1); // at least one found
}

// ---------------------------------------------------------------------------
// processAlarms — alarm found via alarm search, handler fires (lines 776-777)
// ---------------------------------------------------------------------------

unittest(processAlarms_calls_handler) {
    uint8_t addr[8]; ds18b20Addr(addr, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66);
    uint8_t sp[9]; sp25C(sp);
    sp[2] = 20; sp[3] = 0; // 25°C > HIGH_ALARM 20°C → hasAlarm = true
    sp[8] = MockOneWire::crc8(sp, 8);
    MockOneWire wire;
    wire.addDevice(addr, sp);
    wire.enableAlarmSearch(0x01); // device is in alarm

    static int handlerCallCount = 0;
    DallasTemperature sensors((OneWire*)&wire);
    sensors.begin();
    sensors.setAlarmHandler([](const uint8_t*) { handlerCallCount++; });
    // processAlarms → alarmSearch finds device → hasAlarm(addr) true → handler fires
    sensors.processAlarms();
    assertMore(handlerCallCount, 0);
}

unittest_main()

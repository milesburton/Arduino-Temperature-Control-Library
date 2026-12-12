// Standalone mock OneWire implementation — no Arduino headers needed.
#pragma once
#include <stdint.h>
#include <string.h>

struct MockDevice {
    uint8_t addr[8];
    uint8_t scratchPad[9];
    bool    parasiteMode;
};

class MockOneWire {
public:
    static const int MAX_DEVICES = 8;

    MockOneWire() : _devCount(0), _searchIdx(0), _resetReturn(1),
                    _readQueue(nullptr), _readQueueLen(0), _readQueuePos(0),
                    _readBitReturn(1), _selectedDevice(-1),
                    _readBitSeq(nullptr), _readBitSeqLen(0), _readBitSeqPos(0),
                    _clockPtr(nullptr), _clockAdvanceOnReadBitZero(0),
                    _alarmSearchMask(0), _alarmDevCount(0),
                    _alarmSearchActive(false), _alarmSearchBitPos(0),
                    _alarmContention(0), _alarmSearchReadPhase(false),
                    _alarmSearchLastA(0), _alarmSearchWritten(0) {}
    MockOneWire(uint8_t /*pin*/) : MockOneWire() {}
    void begin(uint8_t /*pin*/) {}

    void addDevice(const uint8_t addr[8], const uint8_t sp[9],
                   bool parasite = false) {
        if (_devCount >= MAX_DEVICES) return;
        memcpy(_devices[_devCount].addr, addr, 8);
        memcpy(_devices[_devCount].scratchPad, sp, 9);
        _devices[_devCount].parasiteMode = parasite;
        _devCount++;
    }

    void setResetReturn(uint8_t v) { _resetReturn = v; }
    void setReadBitReturn(uint8_t v) {
        _readBitReturn = v;
        _readBitSeq = nullptr; _readBitSeqLen = 0; _readBitSeqPos = 0;
    }
    // Set a sequence of read_bit values; last value repeats
    void setReadBitSequence(const uint8_t* seq, int len) {
        _readBitSeq = seq; _readBitSeqLen = len; _readBitSeqPos = 0;
    }
    void setReadQueue(const uint8_t* data, int len) {
        _readQueue    = data;
        _readQueueLen = len;
        _readQueuePos = 0;
    }
    // When read_bit() returns 0 (busy), advance *_clockPtr by this amount.
    // Point _clockPtr at GODMODE()->micros to exercise timeout branches.
    void setClockAdvanceOnReadBitZero(unsigned long* clockPtr, unsigned long stepMicros) {
        _clockPtr = clockPtr;
        _clockAdvanceOnReadBitZero = stepMicros;
    }

    uint8_t reset() {
        _alarmSearchActive   = false;
        _alarmSearchReadPhase = false;
        return _resetReturn;
    }

    void select(const uint8_t rom[8]) {
        for (int i = 0; i < _devCount; i++) {
            if (memcmp(_devices[i].addr, rom, 8) == 0) {
                _readQueue    = _devices[i].scratchPad;
                _readQueueLen = 9;
                _readQueuePos = 0;
                _selectedDevice = i;
                return;
            }
        }
        _selectedDevice = -1;
    }

    void skip() { _selectedDevice = -1; }

    // Enable alarm-search simulation: when active, read_bit() and write_bit()
    // implement the 1-Wire alarm-search protocol for the registered devices.
    // alarmDeviceMask: bitmask of which registered devices should "respond"
    // to alarm search (i.e. have an alarm condition).
    void enableAlarmSearch(uint8_t alarmDeviceMask = 0xFF) {
        _alarmSearchActive = false;
        _alarmSearchMask = alarmDeviceMask;
        _alarmSearchBitPos = 0;
        _alarmDevCount = 0;
        for (int i = 0; i < _devCount; i++) {
            if (alarmDeviceMask & (1 << i)) {
                memcpy(_alarmDevs[_alarmDevCount++], _devices[i].addr, 8);
            }
        }
    }
    void startAlarmSearch() {
        _alarmSearchActive   = true;
        _alarmSearchBitPos   = 0;
        _alarmSearchWritten  = 0;
        memset(_alarmSearchPath, 0, sizeof(_alarmSearchPath));
        _alarmContention = (1 << _alarmDevCount) - 1;
    }

    void write(uint8_t v, uint8_t = 0) {
        if (v == 0xEC && !_alarmSearchActive) {
            if (_alarmDevCount > 0) startAlarmSearch();
        }
    }
    void write_bytes(const uint8_t*, uint16_t, bool = 0) {}
    uint8_t read() {
        if (_readQueue && _readQueuePos < _readQueueLen)
            return _readQueue[_readQueuePos++];
        return 0xFF;
    }
    void read_bytes(uint8_t* buf, uint16_t count) {
        for (uint16_t i = 0; i < count; i++) buf[i] = read();
    }
    void write_bit(uint8_t v) {
        if (_alarmSearchActive) {
            int byte = _alarmSearchBitPos / 8;
            int bit  = _alarmSearchBitPos % 8;
            for (int i = 0; i < _alarmDevCount; i++) {
                if (!(_alarmContention & (1 << i))) continue;
                uint8_t devBit = (_alarmDevs[i][byte] >> bit) & 1;
                if (devBit != v) _alarmContention &= ~(1 << i);
            }
            _alarmSearchBitPos++;
            if (_alarmSearchBitPos == 64) _alarmSearchActive = false;
        }
    }
    uint8_t read_bit() {
        if (_alarmSearchActive) {
            int byte = _alarmSearchBitPos / 8;
            int bit  = _alarmSearchBitPos % 8;
            uint8_t anyOne = 0, anyZero = 0;
            for (int i = 0; i < _alarmDevCount; i++) {
                if (!(_alarmContention & (1 << i))) continue;
                uint8_t b = (_alarmDevs[i][byte] >> bit) & 1;
                if (b) anyOne = 1; else anyZero = 1;
            }
            if (!_alarmSearchReadPhase) {
                _alarmSearchLastA = anyOne && !anyZero ? 1 : 0;
                _alarmSearchReadPhase = true;
                return _alarmSearchLastA;
            } else {
                _alarmSearchReadPhase = false;
                return anyZero && !anyOne ? 1 : 0;
            }
        }
        if (_readBitSeq) {
            uint8_t v = _readBitSeq[_readBitSeqPos];
            if (_readBitSeqPos + 1 < _readBitSeqLen) _readBitSeqPos++;
            if (v == 0 && _clockPtr && _clockAdvanceOnReadBitZero > 0)
                *_clockPtr += _clockAdvanceOnReadBitZero;
            return v;
        }
        if (_selectedDevice >= 0 && _selectedDevice < _devCount) {
            uint8_t v = _devices[_selectedDevice].parasiteMode ? 0 : 1;
            if (v == 0 && _clockPtr && _clockAdvanceOnReadBitZero > 0)
                *_clockPtr += _clockAdvanceOnReadBitZero;
            return v;
        }
        if (_readBitReturn == 0 && _clockPtr && _clockAdvanceOnReadBitZero > 0)
            *_clockPtr += _clockAdvanceOnReadBitZero;
        return _readBitReturn;
    }
    void depower() {}

    void reset_search() { _searchIdx = 0; }
    void target_search(uint8_t) {}
    bool search(uint8_t* newAddr, bool = true) {
        if (_searchIdx >= _devCount) return false;
        memcpy(newAddr, _devices[_searchIdx].addr, 8);
        _searchIdx++;
        return true;
    }

    static uint8_t crc8(const uint8_t* addr, uint8_t len) {
        uint8_t crc = 0;
        while (len--) {
            uint8_t b = *addr++;
            for (uint8_t i = 0; i < 8; i++) {
                uint8_t mix = (crc ^ b) & 0x01;
                crc >>= 1;
                if (mix) crc ^= 0x8C;
                b >>= 1;
            }
        }
        return crc;
    }
    static bool check_crc16(const uint8_t*, uint16_t, const uint8_t*, uint16_t = 0) { return true; }
    static uint16_t crc16(const uint8_t*, uint16_t, uint16_t = 0) { return 0; }

    // Test introspection
    int devCount() const { return _devCount; }
    int searchIdx() const { return _searchIdx; }

private:
    MockDevice  _devices[MAX_DEVICES];
    int         _devCount;
    int         _searchIdx;
    uint8_t     _resetReturn;
    const uint8_t* _readQueue;
    int         _readQueueLen;
    int         _readQueuePos;
    int         _selectedDevice;
    uint8_t     _readBitReturn;
    const uint8_t* _readBitSeq;
    int         _readBitSeqLen;
    int         _readBitSeqPos;
    unsigned long* _clockPtr;
    unsigned long _clockAdvanceOnReadBitZero;
    // Alarm search simulation
    uint8_t     _alarmSearchMask;
    uint8_t     _alarmDevs[MAX_DEVICES][8];
    int         _alarmDevCount;
    bool        _alarmSearchActive;
    int         _alarmSearchBitPos;
    uint8_t     _alarmContention;
    uint8_t     _alarmSearchPath[8];
    bool        _alarmSearchReadPhase;
    uint8_t     _alarmSearchLastA;
    uint8_t     _alarmSearchWritten;
};

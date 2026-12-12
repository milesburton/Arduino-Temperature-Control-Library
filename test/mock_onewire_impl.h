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
                    _readBitReturn(1), _selectedDevice(-1) {}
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
    void setReadBitReturn(uint8_t v) { _readBitReturn = v; _readBitSeq = nullptr; _readBitSeqLen = 0; _readBitSeqPos = 0; }
    // Set a sequence of read_bit values; last value repeats
    void setReadBitSequence(const uint8_t* seq, int len) {
        _readBitSeq = seq; _readBitSeqLen = len; _readBitSeqPos = 0;
    }
    void setReadQueue(const uint8_t* data, int len) {
        _readQueue    = data;
        _readQueueLen = len;
        _readQueuePos = 0;
    }

    uint8_t reset() { return _resetReturn; }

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

    void write(uint8_t, uint8_t = 0) {}
    void write_bytes(const uint8_t*, uint16_t, bool = 0) {}
    uint8_t read() {
        if (_readQueue && _readQueuePos < _readQueueLen)
            return _readQueue[_readQueuePos++];
        return 0xFF;
    }
    void read_bytes(uint8_t* buf, uint16_t count) {
        for (uint16_t i = 0; i < count; i++) buf[i] = read();
    }
    void write_bit(uint8_t) {}
    uint8_t read_bit() {
        if (_readBitSeq) {
            uint8_t v = _readBitSeq[_readBitSeqPos];
            if (_readBitSeqPos + 1 < _readBitSeqLen) _readBitSeqPos++;
            return v;
        }
        if (_selectedDevice >= 0 && _selectedDevice < _devCount)
            return _devices[_selectedDevice].parasiteMode ? 0 : 1;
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
    const uint8_t* _readBitSeq = nullptr;
    int         _readBitSeqLen = 0;
    int         _readBitSeqPos = 0;
};

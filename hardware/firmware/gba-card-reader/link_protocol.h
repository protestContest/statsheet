#pragma once
#include <stdint.h>
#include <stddef.h>
#include "crc16.h"

// GBA-facing command protocol (DESIGN.md §7.2).
//
// The GBA is the SPI master; every 8-bit transfer carries one command byte
// from the GBA and one reply byte from us. Because a slave's reply must be
// preloaded before the clocks arrive, the reply returned by onCommand() is
// for the *next* transfer — the pipelining is the GBA driver's problem; this
// class just answers commands.
//
// Pure logic, no Arduino/pico-sdk dependencies: unit-tested natively.

namespace linkproto {

constexpr uint8_t CMD_STATUS = 0x01;
constexpr uint8_t CMD_LEN_HI = 0x02;
constexpr uint8_t CMD_LEN_LO = 0x03;
constexpr uint8_t CMD_NEXT   = 0x04;
constexpr uint8_t CMD_CRC_HI = 0x05;
constexpr uint8_t CMD_CRC_LO = 0x06;
constexpr uint8_t CMD_ACK    = 0x07;
constexpr uint8_t CMD_SCAN   = 0x08;
constexpr uint8_t CMD_SLEEP  = 0x09;

// Status/reply values deliberately avoid 0x00 and 0xFF: those are what a
// stuck or floating line reads as (DESIGN.md §9.1).
constexpr uint8_t ST_SLEEPING = 0xA0;
constexpr uint8_t ST_SCANNING = 0xA1;
constexpr uint8_t ST_READY    = 0xA2;
constexpr uint8_t ST_READING  = 0xA3;  // tag selected, payload read under way
constexpr uint8_t ACK_REPLY   = 0xA7;
constexpr uint8_t RESYNC      = 0xEE;  // reply to unknown/unexpected commands

// A stalled multi-byte read aborts back to the start of the payload after
// this long with no commands (DESIGN.md §9.3). The payload itself survives
// until an explicit ACK.
constexpr uint32_t TXN_TIMEOUT_MS = 100;

class LinkProtocol {
 public:
  // Main loop hands us a decoded payload; we own no buffer, just the view.
  void setPayload(const uint8_t* p, uint16_t n) {
    payload_ = p;
    len_ = n;
    crc_ = crc16(p, n);
    idx_ = 0;
    status_ = ST_READY;
  }

  void setStatus(uint8_t s) { status_ = s; }
  uint8_t status() const { return status_; }
  bool hasPayload() const { return payload_ != nullptr; }

  // Edge-triggered flags for the main loop.
  bool takeScanRequest() { bool f = scanReq_; scanReq_ = false; return f; }
  bool takeAck() { bool f = acked_; acked_ = false; return f; }
  bool takeSleepRequest() { bool f = sleepReq_; sleepReq_ = false; return f; }

  // Call periodically with a millisecond clock: aborts a stalled read.
  void tick(uint32_t nowMs) {
    if (idx_ != 0 && (uint32_t)(nowMs - lastCmdMs_) > TXN_TIMEOUT_MS) idx_ = 0;
  }

  // Returns the reply byte to preload for the next transfer.
  uint8_t onCommand(uint8_t cmd, uint32_t nowMs) {
    lastCmdMs_ = nowMs;
    switch (cmd) {
      case CMD_STATUS: return status_;
      case CMD_LEN_HI: idx_ = 0; return (uint8_t)(len_ >> 8);
      case CMD_LEN_LO: return (uint8_t)(len_ & 0xFF);
      case CMD_NEXT:
        return (payload_ && idx_ < len_) ? payload_[idx_++] : RESYNC;
      case CMD_CRC_HI: return (uint8_t)(crc_ >> 8);
      case CMD_CRC_LO: return (uint8_t)(crc_ & 0xFF);
      case CMD_ACK:
        acked_ = true;
        clearPayload();
        return ACK_REPLY;
      case CMD_SCAN:
        // A SCAN while READY discards the pending payload and rescans
        // (DESIGN.md §7.2: another SCAN restarts the window).
        clearPayload();
        status_ = ST_SCANNING;
        scanReq_ = true;
        return ST_SCANNING;
      case CMD_SLEEP:
        // End a scan window early (the GBA dismissed its scan dialog). A
        // no-op from SLEEPING (already asleep) and from READY (the payload
        // survives until ACK or the next SCAN) — DESIGN.md §7.2.
        if (status_ == ST_SCANNING) {
          status_ = ST_SLEEPING;
          sleepReq_ = true;
        }
        return ST_SLEEPING;
      default:
        idx_ = 0;
        return RESYNC;
    }
  }

 private:
  void clearPayload() {
    payload_ = nullptr;
    len_ = 0;
    crc_ = 0;
    idx_ = 0;
    status_ = ST_SLEEPING;
  }

  const uint8_t* payload_ = nullptr;
  uint16_t len_ = 0;
  uint16_t crc_ = 0;
  uint16_t idx_ = 0;
  uint8_t status_ = ST_SLEEPING;
  bool scanReq_ = false;
  bool acked_ = false;
  bool sleepReq_ = false;
  uint32_t lastCmdMs_ = 0;
};

}  // namespace linkproto

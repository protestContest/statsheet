#pragma once
#include <stdint.h>
#include <stddef.h>

// GBA-side driver for the NFC card reader (DESIGN.md §7).
//
// Transport-agnostic: construct with a transfer function that performs one
// full-duplex 8-bit SIO Normal-mode exchange as master. With
// gba-link-connection that's:
//
//   #include "LinkSPI.hpp"
//   LinkSPI* linkSPI = new LinkSPI();
//   ...
//   linkSPI->activate(LinkSPI::Mode::MASTER_256KBPS,
//                     LinkSPI::DataSize::SIZE_8BIT);
//   u8 xfer(u8 v) { return (u8)linkSPI->transfer(v); }
//   CardReader reader(xfer);
//
// Call reader.poll() once per frame (VBlank). When it returns CARD_READY,
// reader.data()/size() hold the verified payload.
//
// Protocol subtlety this driver hides: the reader is an SPI slave, so the
// byte received in any transfer is the slave's reply to the PREVIOUS
// command. Every sequence below is pipelined accordingly. The payload is
// only ACKed (freeing the reader's buffer) after the CRC verifies; on a
// mismatch we simply retry the whole read next poll — the reader keeps the
// payload until an explicit ACK (DESIGN.md §9.3).

namespace cardreader {

// Keep in sync with firmware/gba-card-reader/link_protocol.h.
constexpr uint8_t CMD_STATUS = 0x01, CMD_LEN_HI = 0x02, CMD_LEN_LO = 0x03,
                  CMD_NEXT = 0x04, CMD_CRC_HI = 0x05, CMD_CRC_LO = 0x06,
                  CMD_ACK = 0x07, CMD_SCAN = 0x08, CMD_SLEEP = 0x09;
constexpr uint8_t ST_SLEEPING = 0xA0, ST_SCANNING = 0xA1, ST_READY = 0xA2,
                  ST_READING = 0xA3;

constexpr uint16_t MAX_PAYLOAD = 3402;  // Classic 4K ZJMS capacity

// CRC16/CCITT-FALSE — must match firmware/gba-card-reader/crc16.h.
inline uint16_t crc16(const uint8_t* data, size_t n) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < n; i++) {
    crc ^= (uint16_t)data[i] << 8;
    for (int b = 0; b < 8; b++)
      crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021)
                           : (uint16_t)(crc << 1);
  }
  return crc;
}

class CardReader {
 public:
  using TransferFn = uint8_t (*)(uint8_t);

  enum class State {
    READER_ABSENT,  // STATUS reads 0x00/0xFF: nothing (live) on the cable
    SLEEPING,       // reader idle; call requestScan() to open a window
    SCANNING,       // scan window open, waiting for a tap
    READING,        // reader has a card; next poll streams the payload —
                    // one state's worth of headroom for the UI to repaint
                    // before the synchronous multi-frame transfer
    CARD_READY,     // data()/size() hold a verified payload
  };

  explicit CardReader(TransferFn xfer) : xfer_(xfer) {}

  // Ask the reader to open a scan window. Also discards any pending
  // payload reader-side, so use it as "I want the NEXT card".
  void requestScan() {
    xfer_(CMD_SCAN);  // reply is stale; the slave acts on receipt
    state_ = State::SCANNING;
  }

  // Close a scan window early (the player dismissed the scan UI) so the
  // reader's field powers off at once. Safe to send from any state — a
  // no-op from SLEEPING and READY (DESIGN.md §7.2).
  void requestSleep() {
    xfer_(CMD_SLEEP);
    if (state_ == State::SCANNING) state_ = State::SLEEPING;
  }

  // Call once per frame. Cheap (one transfer) unless a card is ready, in
  // which case the payload is streamed synchronously: worst case ~3.4KB at
  // 256kHz ≈ several frames in this call. Fine for a tap interaction; chunk
  // it later if that ever matters.
  State poll() {
    xfer_(CMD_STATUS);
    uint8_t s = xfer_(CMD_STATUS);  // reply to the first STATUS
    if (s == 0x00 || s == 0xFF) {
      state_ = State::READER_ABSENT;  // floating/stuck line (§9.1)
      return state_;
    }
    switch (s) {
      case ST_SLEEPING: state_ = State::SLEEPING; break;
      case ST_SCANNING: state_ = State::SCANNING; break;
      case ST_READING:  state_ = State::READING; break;  // tag read under way
      case ST_READY:
        // first sight of READY just reports READING so the caller can
        // repaint; the stream starts on the following poll
        if (state_ != State::READING) { state_ = State::READING; break; }
        if (readPayload()) state_ = State::CARD_READY;
        // on CRC/length failure: stay in READING; retry next poll
        break;
      default:
        break;  // desync/garbage: ignore, next poll self-heals
    }
    return state_;
  }

  const uint8_t* data() const { return buf_; }
  uint16_t size() const { return len_; }

 private:
  bool readPayload() {
    xfer_(CMD_LEN_HI);                  // reply stale — discard
    uint8_t hi = xfer_(CMD_LEN_LO);     // reply to LEN_HI
    uint8_t lo = xfer_(CMD_NEXT);       // reply to LEN_LO; slave preloads byte 0
    uint16_t n = ((uint16_t)hi << 8) | lo;
    if (n == 0 || n > MAX_PAYLOAD) return false;

    for (uint16_t i = 0; i < n; i++) {
      // Send the next command while receiving payload[i]. The command
      // accompanying the LAST byte is already CRC_HI.
      uint8_t cmd = (i + 1 < n) ? CMD_NEXT : CMD_CRC_HI;
      buf_[i] = xfer_(cmd);
    }
    uint8_t crcHi = xfer_(CMD_CRC_LO);
    uint8_t crcLo = xfer_(CMD_STATUS);  // benign filler command
    uint16_t got = ((uint16_t)crcHi << 8) | crcLo;
    if (got != crc16(buf_, n)) return false;  // no ACK -> reader retains payload

    len_ = n;
    xfer_(CMD_ACK);  // verified: release the reader's buffer
    return true;
  }

  TransferFn xfer_;
  State state_ = State::SLEEPING;
  uint8_t buf_[MAX_PAYLOAD];
  uint16_t len_ = 0;
};

}  // namespace cardreader

#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// Per-chip payload envelopes (DESIGN.md §6).
//
// NTAG216:  NDEF message in the Type 2 data area (pages 4..225, 888 bytes),
//           one external-type record "zjm:stat" inside a TLV 0x03 block.
// Classic:  no NDEF. "ZJMS" magic + u16 LE length + payload bytes written
//           across data blocks from sector 1 up, skipping sector trailers,
//           factory default keys.
//
// Pure logic, no Arduino/pico-sdk dependencies: unit-tested natively.

namespace envelope {

// ---------- NDEF (NTAG) ----------

constexpr uint8_t REC_TYPE[8] = {'z', 'j', 'm', ':', 's', 't', 'a', 't'};
constexpr uint16_t NTAG216_DATA_BYTES = 888;  // pages 4..225

// Worst-case overhead: TLV tag(1) + 3-byte length + record header
// (flags 1 + typelen 1 + payloadlen 4 + type 8) + terminator TLV(1) = 19.
constexpr uint16_t NTAG216_PAYLOAD_CAP = NTAG216_DATA_BYTES - 19;  // 869

// Serialize payload as [NDEF TLV][record][terminator] into out.
// Returns total bytes written, or 0 if it doesn't fit outCap.
inline uint16_t buildNdef(const uint8_t* payload, uint16_t n,
                          uint8_t* out, uint16_t outCap) {
  bool sr = n <= 255;
  uint32_t msgLen = (sr ? 3u : 6u) + 8u + n;      // hdr + typelen+paylen + type + payload
  uint32_t tlvHdr = (msgLen < 255) ? 2u : 4u;     // 0x03 + len (1 or 0xFF+2)
  uint32_t total = tlvHdr + msgLen + 1;           // + terminator 0xFE
  if (total > outCap) return 0;

  uint32_t i = 0;
  out[i++] = 0x03;
  if (msgLen < 255) {
    out[i++] = (uint8_t)msgLen;
  } else {
    out[i++] = 0xFF;
    out[i++] = (uint8_t)(msgLen >> 8);
    out[i++] = (uint8_t)(msgLen & 0xFF);
  }
  // Record: MB|ME, SR if short, TNF=4 (external type)
  out[i++] = (uint8_t)(0x80 | 0x40 | (sr ? 0x10 : 0x00) | 0x04);
  out[i++] = 8;  // type length
  if (sr) {
    out[i++] = (uint8_t)n;
  } else {
    out[i++] = 0;
    out[i++] = 0;
    out[i++] = (uint8_t)(n >> 8);
    out[i++] = (uint8_t)(n & 0xFF);
  }
  memcpy(out + i, REC_TYPE, 8);
  i += 8;
  memcpy(out + i, payload, n);
  i += n;
  out[i++] = 0xFE;
  return (uint16_t)i;
}

// Find the first zjm:stat record in a Type 2 data area.
// On success points *pl into `data` and sets *plLen.
inline bool parseNdef(const uint8_t* data, uint16_t n,
                      const uint8_t** pl, uint16_t* plLen) {
  uint32_t i = 0;
  while (i < n) {
    uint8_t t = data[i];
    if (t == 0x00) { i++; continue; }   // null TLV
    if (t == 0xFE) return false;        // terminator
    if (i + 1 >= n) return false;
    uint32_t len = data[i + 1];
    uint32_t hdr = 2;
    if (len == 0xFF) {
      if (i + 3 >= n) return false;
      len = ((uint32_t)data[i + 2] << 8) | data[i + 3];
      hdr = 4;
    }
    if (i + hdr + len > n) return false;
    if (t == 0x03) {
      // Walk the records of this NDEF message.
      const uint8_t* m = data + i + hdr;
      uint32_t p = 0;
      while (p < len) {
        uint8_t flags = m[p];
        bool sr = flags & 0x10, il = flags & 0x08;
        uint8_t tnf = flags & 0x07;
        if (p + 2 > len) return false;
        uint8_t typeLen = m[p + 1];
        uint32_t payLen, off = p + 2;
        if (sr) {
          if (off + 1 > len) return false;
          payLen = m[off];
          off += 1;
        } else {
          if (off + 4 > len) return false;
          payLen = ((uint32_t)m[off] << 24) | ((uint32_t)m[off + 1] << 16) |
                   ((uint32_t)m[off + 2] << 8) | m[off + 3];
          off += 4;
        }
        uint8_t idLen = 0;
        if (il) {
          if (off + 1 > len) return false;
          idLen = m[off];
          off += 1;
        }
        uint32_t typeOff = off, payOff = off + typeLen + idLen;
        if (payOff + payLen > len || payLen > 0xFFFF) return false;
        if (tnf == 0x04 && typeLen == 8 &&
            memcmp(m + typeOff, REC_TYPE, 8) == 0) {
          *pl = m + payOff;
          *plLen = (uint16_t)payLen;
          return true;
        }
        if (flags & 0x40) return false;  // ME: last record, no match
        p = payOff + payLen;
      }
      return false;
    }
    i += hdr + len;  // skip lock-control and other TLVs
  }
  return false;
}

// ---------- ZJMS raw layout (MIFARE Classic) ----------

constexpr uint8_t ZJMS_MAGIC[4] = {'Z', 'J', 'M', 'S'};
constexpr uint16_t ZJMS_HEADER_BYTES = 6;  // magic + u16 LE length

// Data blocks usable on each chip: sector 0 skipped entirely, trailers
// skipped. 4K: sectors 1-31 (3 blocks each) + sectors 32-39 (15 each).
constexpr uint16_t ZJMS_BLOCKS_4K = 31 * 3 + 8 * 15;  // 213
constexpr uint16_t ZJMS_BLOCKS_1K = 15 * 3;           // 45 (sectors 1-15)
constexpr uint16_t ZJMS_CAP_4K = ZJMS_BLOCKS_4K * 16 - ZJMS_HEADER_BYTES;  // 3402
constexpr uint16_t ZJMS_CAP_1K = ZJMS_BLOCKS_1K * 16 - ZJMS_HEADER_BYTES;  // 714

// Absolute block number of the i-th data block in the layout.
inline uint16_t zjmsBlock(uint16_t i) {
  if (i < 31 * 3) {                       // 4-block sectors 1..31
    uint16_t s = 1 + i / 3;
    return (uint16_t)(4 * s + i % 3);
  }
  uint16_t j = i - 31 * 3;                // 16-block sectors 32..39
  uint16_t s = j / 15;
  return (uint16_t)(128 + 16 * s + j % 15);
}

// Sector containing an absolute block number (for auth-on-sector-change).
inline uint8_t sectorOfBlock(uint16_t block) {
  return block < 128 ? (uint8_t)(block / 4) : (uint8_t)(32 + (block - 128) / 16);
}

}  // namespace envelope

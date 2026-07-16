#pragma once
#include <stdint.h>
#include <stddef.h>

// CRC16/CCITT-FALSE (poly 0x1021, init 0xFFFF). Must match the GBA driver
// (gba/card_reader.h) — check value for "123456789" is 0x29B1.
static inline uint16_t crc16(const uint8_t* data, size_t n) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < n; i++) {
    crc ^= (uint16_t)data[i] << 8;
    for (int b = 0; b < 8; b++)
      crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
  }
  return crc;
}

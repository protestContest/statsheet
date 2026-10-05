#include "reader.h"

/*
See inc/reader.h. The command set and pipelining match the firmware
(../hardware/firmware/gba-card-reader/link_protocol.h): the reader is an
SPI slave, so the byte received in any transfer is the slave's reply to
the PREVIOUS command — every sequence below is pipelined accordingly. The
payload is ACKed (freeing the reader's buffer) only after the CRC
verifies; on a mismatch the whole read simply retries next poll — the
reader keeps the payload until an explicit ACK (DESIGN.md §9.3).
*/

#define CMD_STATUS  0x01
#define CMD_LEN_HI  0x02
#define CMD_LEN_LO  0x03
#define CMD_NEXT    0x04
#define CMD_CRC_HI  0x05
#define CMD_CRC_LO  0x06
#define CMD_ACK     0x07
#define CMD_SCAN    0x08
#define CMD_SLEEP   0x09

#define ST_SLEEPING 0xA0
#define ST_SCANNING 0xA1
#define ST_READY    0xA2
#define ST_READING  0xA3  // reader has the tag; payload read in progress

// SIOCNT, Normal mode: bit 0 internal clock (master), bit 1 clear = 256kHz,
// bit 12 clear = 8-bit transfers, bit 7 start/busy
#define SIO_MASTER_8BIT 0x0001
#define SIO_START       0x0080

static bool inited = false;
static ReaderState state = READER_SLEEPING;
// 4-aligned: the payload is a resource data block whose u32 header
// Uncompress reads in place
static u8 buf[READER_MAX_PAYLOAD] __attribute__((aligned(4)));
static u16 len = 0;

// one full-duplex 8-bit exchange as master; as the clock source the
// transfer always completes (~31us at 256kHz), the bound is a backstop
static u8 Xfer(u8 v)
{
  REG_SIODATA8 = v;
  REG_SIOCNT = SIO_MASTER_8BIT | SIO_START;
  for (u32 i = 0; i < 100000 && (REG_SIOCNT & SIO_START); i++) {}
  return (u8)REG_SIODATA8;
}

// CRC16/CCITT-FALSE — must match the firmware's crc16.h
static u16 Crc16(u8 *data, u32 n)
{
  u16 crc = 0xFFFF;
  for (u32 i = 0; i < n; i++) {
    crc ^= (u16)data[i] << 8;
    for (u32 b = 0; b < 8; b++) {
      crc = (crc & 0x8000) ? (u16)((crc << 1) ^ 0x1021) : (u16)(crc << 1);
    }
  }
  return crc;
}

void InitReader(void)
{
  if (inited) return;
  REG_RCNT = 0;  // SIO mode
  REG_SIOCNT = SIO_MASTER_8BIT;
  inited = true;
}

void ReaderScan(void)
{
  Xfer(CMD_SCAN);  // reply is stale; the slave acts on receipt
  state = READER_SCANNING;
}

void ReaderSleep(void)
{
  Xfer(CMD_SLEEP);  // no-op from SLEEPING and READY (DESIGN.md §7.2)
  if (state == READER_SCANNING) state = READER_SLEEPING;
}

static bool ReadPayload(void)
{
  Xfer(CMD_LEN_HI);               // reply stale — discard
  u8 hi = Xfer(CMD_LEN_LO);       // reply to LEN_HI
  u8 lo = Xfer(CMD_NEXT);         // reply to LEN_LO; slave preloads byte 0
  u16 n = (u16)(((u16)hi << 8) | lo);
  if (n == 0 || n > READER_MAX_PAYLOAD) return false;

  for (u16 i = 0; i < n; i++) {
    // send the next command while receiving payload[i]; the command
    // accompanying the LAST byte is already CRC_HI
    u8 cmd = (u8)(i + 1 < n ? CMD_NEXT : CMD_CRC_HI);
    buf[i] = Xfer(cmd);
  }
  u8 crcHi = Xfer(CMD_CRC_LO);
  u8 crcLo = Xfer(CMD_STATUS);    // benign filler command
  u16 got = (u16)(((u16)crcHi << 8) | crcLo);
  if (got != Crc16(buf, n)) return false;  // no ACK: reader retains payload

  len = n;
  Xfer(CMD_ACK);  // verified: release the reader's buffer
  return true;
}

/*
Once per frame. Cheap (one transfer) unless a card is ready, in which case
the payload streams synchronously — worst case ~3.4KB at 256kHz is several
frames inside this call, fine for a tap interaction.
*/
ReaderState ReaderPoll(void)
{
  Xfer(CMD_STATUS);
  u8 s = Xfer(CMD_STATUS);  // reply to the first STATUS
  if (s == 0x00 || s == 0xFF) {
    state = READER_ABSENT;  // floating/stuck line (DESIGN.md §9.1)
    return state;
  }
  switch (s) {
  case ST_SLEEPING: state = READER_SLEEPING; break;
  case ST_SCANNING: state = READER_SCANNING; break;
  case ST_READING:  state = READER_READING; break;  // paint while the tag reads
  case ST_READY:
    // first sight of READY just reports READING so the dialog can paint;
    // the synchronous payload stream starts on the following poll
    if (state != READER_READING) { state = READER_READING; break; }
    // on a CRC/length failure: stay in READING; retry next poll
    if (ReadPayload()) state = READER_READY;
    break;
  default:
    break;  // desync/garbage: ignore, the next poll self-heals
  }
  return state;
}

u8 *ReaderPayload(u32 *outLen)
{
  *outLen = len;
  return buf;
}

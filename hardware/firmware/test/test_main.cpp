// Native unit tests for the hardware-independent firmware modules.
// Build & run:  c++ -std=c++17 -I../gba-card-reader test_main.cpp && ./a.out

#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "crc16.h"
#include "envelope.h"
#include "link_protocol.h"
#include "write_station.h"

static int checks = 0;
#define CHECK(cond)                                                     \
  do {                                                                  \
    if (!(cond)) {                                                      \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);            \
      return 1;                                                         \
    }                                                                   \
    checks++;                                                           \
  } while (0)

// ---------------------------------------------------------------- crc16
static int test_crc16() {
  const uint8_t v[] = "123456789";
  CHECK(crc16(v, 9) == 0x29B1);  // CCITT-FALSE check value
  CHECK(crc16(v, 0) == 0xFFFF);
  return 0;
}

// -------------------------------------------------------- link protocol
using namespace linkproto;

static int test_link_happy_path() {
  LinkProtocol lp;
  uint8_t payload[300];
  for (int i = 0; i < 300; i++) payload[i] = (uint8_t)(i * 7 + 1);

  CHECK(lp.onCommand(CMD_STATUS, 0) == ST_SLEEPING);
  CHECK(lp.onCommand(CMD_SCAN, 1) == ST_SCANNING);
  CHECK(lp.takeScanRequest());
  CHECK(!lp.takeScanRequest());  // edge-triggered
  CHECK(lp.onCommand(CMD_STATUS, 2) == ST_SCANNING);

  lp.setPayload(payload, 300);
  CHECK(lp.onCommand(CMD_STATUS, 3) == ST_READY);
  CHECK(lp.onCommand(CMD_LEN_HI, 4) == (300 >> 8));
  CHECK(lp.onCommand(CMD_LEN_LO, 5) == (300 & 0xFF));
  for (int i = 0; i < 300; i++)
    CHECK(lp.onCommand(CMD_NEXT, 6 + i) == payload[i]);
  uint16_t crc = crc16(payload, 300);
  CHECK(lp.onCommand(CMD_CRC_HI, 400) == (crc >> 8));
  CHECK(lp.onCommand(CMD_CRC_LO, 401) == (crc & 0xFF));
  CHECK(lp.onCommand(CMD_ACK, 402) == ACK_REPLY);
  CHECK(lp.takeAck());
  CHECK(lp.onCommand(CMD_STATUS, 403) == ST_SLEEPING);
  CHECK(!lp.hasPayload());
  return 0;
}

static int test_link_sleep() {
  LinkProtocol lp;

  // no-op from SLEEPING
  CHECK(lp.onCommand(CMD_SLEEP, 0) == ST_SLEEPING);
  CHECK(!lp.takeSleepRequest());
  CHECK(lp.onCommand(CMD_STATUS, 1) == ST_SLEEPING);

  // closes an open scan window, edge-triggered
  CHECK(lp.onCommand(CMD_SCAN, 2) == ST_SCANNING);
  lp.takeScanRequest();
  CHECK(lp.onCommand(CMD_SLEEP, 3) == ST_SLEEPING);
  CHECK(lp.takeSleepRequest());
  CHECK(!lp.takeSleepRequest());
  CHECK(lp.onCommand(CMD_STATUS, 4) == ST_SLEEPING);

  // no-op from READY: the payload survives until ACK or the next SCAN
  uint8_t payload[8] = {1, 2, 3, 4, 5, 6, 7, 8};
  lp.setPayload(payload, 8);
  CHECK(lp.onCommand(CMD_SLEEP, 5) == ST_SLEEPING);
  CHECK(!lp.takeSleepRequest());
  CHECK(lp.hasPayload());
  CHECK(lp.onCommand(CMD_STATUS, 6) == ST_READY);
  return 0;
}

static int test_link_reserved_values() {
  // No reply is ever 0x00 or 0xFF for protocol commands with an all-0xAA
  // payload (data bytes may be anything, but framing replies must not float).
  LinkProtocol lp;
  uint8_t payload[16];
  memset(payload, 0xAA, sizeof payload);
  lp.setPayload(payload, 16);
  for (uint8_t cmd : {CMD_STATUS, CMD_CRC_HI, CMD_CRC_LO, CMD_ACK, CMD_SCAN,
                      CMD_SLEEP, (uint8_t)0x99 /* unknown */}) {
    uint8_t r = lp.onCommand(cmd, 0);
    CHECK(r != 0x00 && r != 0xFF);
  }
  return 0;
}

static int test_link_stall_and_restart() {
  LinkProtocol lp;
  uint8_t payload[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
  lp.setPayload(payload, 10);
  lp.onCommand(CMD_LEN_HI, 0);
  lp.onCommand(CMD_LEN_LO, 1);
  CHECK(lp.onCommand(CMD_NEXT, 2) == 1);
  CHECK(lp.onCommand(CMD_NEXT, 3) == 2);
  // GBA vanishes mid-read; transaction times out...
  lp.tick(3 + TXN_TIMEOUT_MS + 1);
  // ...but the payload survives, and the restarted read streams from byte 0.
  CHECK(lp.status() == ST_READY);
  lp.onCommand(CMD_LEN_HI, 500);
  lp.onCommand(CMD_LEN_LO, 501);
  CHECK(lp.onCommand(CMD_NEXT, 502) == 1);
  return 0;
}

static int test_link_unknown_resets_read() {
  LinkProtocol lp;
  uint8_t payload[4] = {9, 8, 7, 6};
  lp.setPayload(payload, 4);
  lp.onCommand(CMD_LEN_HI, 0);
  lp.onCommand(CMD_LEN_LO, 1);
  CHECK(lp.onCommand(CMD_NEXT, 2) == 9);
  CHECK(lp.onCommand(0x55, 3) == RESYNC);  // garbage command
  lp.onCommand(CMD_LEN_HI, 4);             // GBA restarts transaction
  lp.onCommand(CMD_LEN_LO, 5);
  CHECK(lp.onCommand(CMD_NEXT, 6) == 9);
  // NEXT with no payload never leaks memory contents
  lp.onCommand(CMD_ACK, 7);
  CHECK(lp.onCommand(CMD_NEXT, 8) == RESYNC);
  return 0;
}

static int test_link_scan_discards_pending() {
  LinkProtocol lp;
  uint8_t payload[4] = {1, 2, 3, 4};
  lp.setPayload(payload, 4);
  CHECK(lp.status() == ST_READY);
  CHECK(lp.onCommand(CMD_SCAN, 0) == ST_SCANNING);
  CHECK(!lp.hasPayload());
  CHECK(lp.onCommand(CMD_LEN_HI, 1) == 0);
  CHECK(lp.onCommand(CMD_LEN_LO, 2) == 0);
  return 0;
}

// -------------------------------------------------------------- envelope
using namespace envelope;

static int test_ndef_roundtrip() {
  uint8_t payload[900], area[1024];
  for (int n : {1, 100, 255, 256, 500, 869}) {
    for (int i = 0; i < n; i++) payload[i] = (uint8_t)(i ^ n);
    uint16_t total = buildNdef(payload, (uint16_t)n, area, sizeof area);
    CHECK(total > 0);
    CHECK(total <= n + 19);
    const uint8_t* pl = nullptr;
    uint16_t plLen = 0;
    CHECK(parseNdef(area, total, &pl, &plLen));
    CHECK(plLen == n);
    CHECK(memcmp(pl, payload, n) == 0);
  }
  // max payload fits the NTAG216 data area
  uint16_t total = buildNdef(payload, NTAG216_PAYLOAD_CAP, area, sizeof area);
  CHECK(total > 0 && total <= NTAG216_DATA_BYTES);
  return 0;
}

static int test_ndef_parse_robustness() {
  uint8_t payload[8] = {1, 2, 3, 4, 5, 6, 7, 8}, area[256];
  // A lock-control TLV before the NDEF TLV must be skipped.
  uint8_t withLock[300] = {0x01, 0x03, 0xAA, 0xBB, 0xCC};
  uint16_t total = buildNdef(payload, 8, withLock + 5, sizeof withLock - 5);
  const uint8_t* pl;
  uint16_t plLen;
  CHECK(parseNdef(withLock, (uint16_t)(5 + total), &pl, &plLen));
  CHECK(plLen == 8 && memcmp(pl, payload, 8) == 0);

  // A foreign record type must not match.
  total = buildNdef(payload, 8, area, sizeof area);
  memcpy(area + 2 + 2, "zjm:xxxx", 8);  // clobber the type string
  CHECK(!parseNdef(area, total, &pl, &plLen));

  // Truncated/garbage areas must fail, not crash or over-read.
  CHECK(!parseNdef(area, 3, &pl, &plLen));
  uint8_t junk[16];
  memset(junk, 0xFF, sizeof junk);
  junk[0] = 0x03;
  junk[1] = 0xFF;  // 3-byte length form pointing past the end
  junk[2] = 0x40;
  junk[3] = 0x00;
  CHECK(!parseNdef(junk, sizeof junk, &pl, &plLen));
  uint8_t empty[4] = {0x00, 0x00, 0xFE, 0x00};
  CHECK(!parseNdef(empty, 4, &pl, &plLen));
  return 0;
}

static int test_zjms_block_map() {
  // Spot values.
  CHECK(zjmsBlock(0) == 4);     // sector 1 begins at block 4
  CHECK(zjmsBlock(2) == 6);     // last data block of sector 1
  CHECK(zjmsBlock(3) == 8);     // trailer 7 skipped
  CHECK(zjmsBlock(92) == 126);  // last data block of sector 31
  CHECK(zjmsBlock(93) == 128);  // first big sector
  CHECK(zjmsBlock(107) == 142); // 15th data block of sector 32
  CHECK(zjmsBlock(108) == 144); // trailer 143 skipped
  CHECK(zjmsBlock(212) == 254); // last data block; 255 is the last trailer

  // Exhaustive: strictly increasing, never sector 0, never a trailer.
  uint16_t prev = 0;
  for (uint16_t i = 0; i < ZJMS_BLOCKS_4K; i++) {
    uint16_t b = zjmsBlock(i);
    CHECK(i == 0 || b > prev);
    prev = b;
    CHECK(b >= 4 && b <= 254);
    if (b < 128) CHECK(b % 4 != 3);
    else CHECK((b - 128) % 16 != 15);
    // sectorOfBlock agrees with the layout
    uint8_t s = sectorOfBlock(b);
    CHECK(s >= 1 && s <= 39);
  }
  CHECK(ZJMS_CAP_4K == 3402);
  CHECK(ZJMS_CAP_1K == 714);
  // 1K subset: all its blocks live in sectors 1..15
  for (uint16_t i = 0; i < ZJMS_BLOCKS_1K; i++)
    CHECK(sectorOfBlock(zjmsBlock(i)) <= 15);
  return 0;
}

// --------------------------------------------------------- write station
struct FakeTag {
  bool present = true;
  int writeErr = station::OK;
  int readErr = station::OK;
  std::vector<uint8_t> stored;
  std::string output;
};

static bool fakeProbe(void* ctx, char* chip, size_t cc, char* uid, size_t uc,
                      uint16_t* cap) {
  auto* t = (FakeTag*)ctx;
  if (!t->present) return false;
  snprintf(chip, cc, "NTAG216");
  snprintf(uid, uc, "04a1b2c3d4e5f6");
  *cap = 869;
  return true;
}
static int fakeWrite(void* ctx, const uint8_t* p, uint16_t n) {
  auto* t = (FakeTag*)ctx;
  if (t->writeErr) return t->writeErr;
  t->stored.assign(p, p + n);
  return station::OK;
}
static int fakeRead(void* ctx, uint8_t* out, uint16_t cap, uint16_t* n) {
  auto* t = (FakeTag*)ctx;
  if (t->readErr) return t->readErr;
  if (t->stored.size() > cap) return station::ERR_READ_FAIL;
  memcpy(out, t->stored.data(), t->stored.size());
  *n = (uint16_t)t->stored.size();
  return station::OK;
}
static void fakeEmit(void* ctx, const char* s) { ((FakeTag*)ctx)->output += s; }

static int test_write_station() {
  FakeTag tag;
  static char lineBuf[8192];
  static uint8_t payloadBuf[3500];
  station::TagOps ops{&tag, fakeProbe, fakeWrite, fakeRead};
  station::WriteStation ws(ops, fakeEmit, &tag, lineBuf, sizeof lineBuf,
                           payloadBuf, sizeof payloadBuf);
  auto send = [&](const char* line) {
    tag.output.clear();
    for (const char* p = line; *p; p++) ws.feed(*p);
    ws.feed('\n');
    return tag.output;
  };

  CHECK(send("V") == "OK gba-card-reader proto=1\n");
  ws.setInfo("pn532=1.6");
  CHECK(send("V") == "OK gba-card-reader proto=1 pn532=1.6\n");
  ws.setInfo(nullptr);
  CHECK(send("V") == "OK gba-card-reader proto=1\n");
  CHECK(send("P") == "OK chip=NTAG216 uid=04a1b2c3d4e5f6 cap=869\n");
  tag.present = false;
  CHECK(send("P") == "ERR no-tag\n");
  tag.present = true;

  CHECK(send("W deadBEEF01") == "OK wrote=5\n");
  CHECK(tag.stored == std::vector<uint8_t>({0xDE, 0xAD, 0xBE, 0xEF, 0x01}));
  CHECK(send("R") == "OK deadbeef01\n");

  CHECK(send("W xyz") == "ERR bad-hex\n");
  CHECK(send("W abc") == "ERR bad-hex\n");  // odd length
  CHECK(send("W") == "ERR bad-hex\n");      // empty payload
  tag.writeErr = station::ERR_NO_TAG;
  CHECK(send("W 0102") == "ERR no-tag\n");
  tag.writeErr = station::OK;

  ws.setBusy(true);
  CHECK(send("P") == "ERR busy\n");
  CHECK(send("W 0102") == "ERR busy\n");
  CHECK(send("R") == "ERR busy\n");
  CHECK(send("V") == "OK gba-card-reader proto=1\n");  // V always answers
  ws.setBusy(false);

  CHECK(send("Q") == "ERR unknown-command\n");
  CHECK(send("") == "");        // blank lines ignored
  CHECK(send("\r") == "");      // CR-only ignored

  // Round-trip a big payload through W then R.
  std::string big = "W ";
  for (int i = 0; i < 3402; i++) {
    char b[3];
    snprintf(b, 3, "%02x", (uint8_t)(i * 13 + 7));
    big += b;
  }
  CHECK(send(big.c_str()) == "OK wrote=3402\n");
  std::string r = send("R");
  CHECK(r.substr(0, 3) == "OK ");
  CHECK(r.size() == 3 + 3402 * 2 + 1);
  return 0;
}

int main() {
  if (test_crc16()) return 1;
  if (test_link_happy_path()) return 1;
  if (test_link_sleep()) return 1;
  if (test_link_reserved_values()) return 1;
  if (test_link_stall_and_restart()) return 1;
  if (test_link_unknown_resets_read()) return 1;
  if (test_link_scan_discards_pending()) return 1;
  if (test_ndef_roundtrip()) return 1;
  if (test_ndef_parse_robustness()) return 1;
  if (test_zjms_block_map()) return 1;
  if (test_write_station()) return 1;
  printf("all tests passed (%d checks)\n", checks);
  return 0;
}

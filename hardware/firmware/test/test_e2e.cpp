// End-to-end protocol test: the real GBA driver (gba/card_reader.h) talking
// to the real firmware protocol (link_protocol.h) through a simulated SPI
// link. Verifies the reply-lags-one-transfer pipelining on both sides.
//
// Build & run:
//   c++ -std=c++17 -I../gba-card-reader -I../../gba test_e2e.cpp && ./a.out

#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "link_protocol.h"
#include "card_reader.h"

static int checks = 0;
#define CHECK(cond)                                             \
  do {                                                          \
    if (!(cond)) {                                              \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
      return 1;                                                 \
    }                                                           \
    checks++;                                                   \
  } while (0)

// --- simulated link: one preloaded reply byte, like the PIO TX FIFO ---
static linkproto::LinkProtocol slave;
static uint8_t preloaded = linkproto::ST_SLEEPING;
static uint32_t fakeMs = 0;
static int corruptCountdown = -1;  // when it hits 0, flip a returned byte

static uint8_t simXfer(uint8_t cmd) {
  uint8_t reply = preloaded;                    // slave's preloaded byte out
  preloaded = slave.onCommand(cmd, fakeMs++);   // slave preloads for next
  if (corruptCountdown >= 0 && corruptCountdown-- == 0) reply ^= 0x40;
  return reply;
}

int main() {
  cardreader::CardReader gba(simXfer);
  using S = cardreader::CardReader::State;

  // Idle reader.
  CHECK(gba.poll() == S::SLEEPING);
  CHECK(gba.poll() == S::SLEEPING);

  // GBA opens a scan window.
  gba.requestScan();
  CHECK(slave.takeScanRequest());
  CHECK(gba.poll() == S::SCANNING);

  // A card lands: firmware main loop hands the payload to the protocol.
  uint8_t payload[2179];  // Wish-sized
  for (size_t i = 0; i < sizeof payload; i++) payload[i] = (uint8_t)(i * 31 + 5);
  slave.setPayload(payload, sizeof payload);

  // First poll reports READING (UI repaint headroom); the next one
  // streams and verifies the whole payload.
  CHECK(gba.poll() == S::READING);
  CHECK(gba.poll() == S::CARD_READY);
  CHECK(gba.size() == sizeof payload);
  CHECK(memcmp(gba.data(), payload, sizeof payload) == 0);

  // The ACK released the reader's buffer.
  CHECK(!slave.hasPayload());
  CHECK(gba.poll() == S::SLEEPING);

  // --- corruption: one flipped byte mid-stream must fail CRC, not ACK,
  // and the retry on the next poll must succeed with intact data. ---
  slave.setPayload(payload, sizeof payload);
  CHECK(gba.poll() == S::READING);
  corruptCountdown = 900;  // flips a byte somewhere inside the burst
  S s = gba.poll();
  CHECK(s != S::CARD_READY);
  CHECK(slave.hasPayload());  // no ACK sent -> payload retained
  corruptCountdown = -1;
  CHECK(gba.poll() == S::CARD_READY);
  CHECK(memcmp(gba.data(), payload, sizeof payload) == 0);
  CHECK(!slave.hasPayload());

  // --- absent reader: STATUS reads as a floating line ---
  // (simulate by forcing the preload register to 0xFF, as if unplugged)
  preloaded = 0xFF;
  auto floatingXfer = [](uint8_t) -> uint8_t { return 0xFF; };
  cardreader::CardReader gone(floatingXfer);
  CHECK(gone.poll() == S::READER_ABSENT);
  auto stuckXfer = [](uint8_t) -> uint8_t { return 0x00; };
  cardreader::CardReader stuck(stuckXfer);
  CHECK(stuck.poll() == S::READER_ABSENT);

  // --- 1-byte and max-size payloads ---
  preloaded = slave.status();
  for (uint16_t n : {(uint16_t)1, (uint16_t)869, cardreader::MAX_PAYLOAD}) {
    slave.setPayload(payload, n > sizeof payload ? sizeof payload : n);
    uint16_t expect = n > sizeof payload ? sizeof payload : n;
    CHECK(gba.poll() == S::READING);
    CHECK(gba.poll() == S::CARD_READY);
    CHECK(gba.size() == expect);
    CHECK(memcmp(gba.data(), payload, expect) == 0);
  }

  printf("e2e tests passed (%d checks)\n", checks);
  return 0;
}

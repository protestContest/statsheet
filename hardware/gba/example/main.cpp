// Minimal GBA-side example for the card reader, using gba-link-connection.
//
// Build: devkitARM + gba-link-connection in your include path. This file is
// a reference for wiring the driver into a real game (e.g. bisquik) — it
// prints state transitions and dumps the first bytes of a received payload.
//
// The interaction pattern:
//   - press A       -> requestScan() (reader wakes, scan window opens)
//   - tap a card    -> poll() returns CARD_READY with the verified payload

#include <tonc.h>  // or libgba/butano equivalents

#include "../card_reader.h"
#include "LinkSPI.hpp"

LinkSPI* linkSPI = new LinkSPI();

static uint8_t xfer(uint8_t v) { return (uint8_t)linkSPI->transfer(v); }

cardreader::CardReader reader(xfer);

int main() {
  irq_init(NULL);
  irq_add(II_VBLANK, NULL);

  tte_init_se_default(0, BG_CBB(0) | BG_SBB(31));
  tte_write("card reader demo\nA: scan\n");

  linkSPI->activate(LinkSPI::Mode::MASTER_256KBPS,
                    LinkSPI::DataSize::SIZE_8BIT);

  auto last = cardreader::CardReader::State::SLEEPING;
  while (1) {
    VBlankIntrWait();
    key_poll();

    if (key_hit(KEY_A)) {
      reader.requestScan();
      tte_write("scan requested...\n");
    }

    auto s = reader.poll();
    if (s != last) {
      last = s;
      switch (s) {
        case cardreader::CardReader::State::READER_ABSENT:
          tte_write("reader not connected\n");
          break;
        case cardreader::CardReader::State::SLEEPING:
          tte_write("reader sleeping\n");
          break;
        case cardreader::CardReader::State::SCANNING:
          tte_write("scanning - tap a card\n");
          break;
        case cardreader::CardReader::State::CARD_READY: {
          char buf[64];
          siprintf(buf, "card: %u bytes [%02x %02x %02x %02x...]\n",
                   reader.size(), reader.data()[0], reader.data()[1],
                   reader.data()[2], reader.data()[3]);
          tte_write(buf);
          // Payload is a bisquik v0 resource data block: u32 LE header
          // (uncompressed size <<8 | type <<4), then LZSS/raw data.
          // Hand it to the resource loader / BIOS LZ77UnCompWram.
          break;
        }
      }
    }
  }
}

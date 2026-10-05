// GBA NFC card reader — Pico firmware (DESIGN.md).
//
// Target: Raspberry Pi Pico (RP2040), Arduino-Pico core (earlephilhower).
// Library dependency: Adafruit PN532.
//
// Roles:
//  - SPI slave to the GBA link port via a PIO state machine (GBA is master,
//    SIO Normal mode, 256 kHz). Command protocol in link_protocol.h.
//  - PN532 tag reader: NTAG216 (NDEF zjm:stat) and MIFARE Classic 1K/4K
//    (raw ZJMS layout). Envelope logic in envelope.h.
//  - Write station (write_station.h): the V/P/W/R protocol on whichever
//    console is active. The SD pin selects the link port's role (DESIGN.md
//    §4.5): SD high or floating = GBA/SPI mode, station served over USB CDC;
//    SD low (a laptop adapter grounds it) = the SO/SI pins become a PIO UART
//    that carries the station instead, with the SPI slave torn down.
//    All debug output is prefixed "# " so tooling skips it.

#include <Adafruit_PN532.h>
#include <SPI.h>

#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/pio.h"

#include "envelope.h"
#include "link_protocol.h"
#include "write_station.h"

// ---------------------------------------------------------------- pins
// GBA link port (DESIGN.md §4.2, as routed on the PCB).
static const uint PIN_SC = 6;  // clock, driven by GBA (input)
// SO/SI assignment is strapped at boot on PIN_LINKMODE (physical pin 2):
// open (internal pull-up) = a crossed link cable between GBA and socket, so
// the GBA's data lands on GP7 and we drive GP8; grounded = straight-through
// wiring (direct plug / uncrossed), the mirror image. Sampled once in setup.
static const uint PIN_LINKMODE = 1;
static uint PIN_SO = 7;  // GBA's data out -> our data in
static uint PIN_SI = 8;  // our data out -> GBA's data in
static const uint PIN_SD = 9;  // mode-select: low = laptop UART (§4.5)

// PN532 on SPI0 — SCK=18/MOSI=19 are the arduino-pico defaults; the PCB
// routes MISO to GP20 (a valid SPI0 RX — needs SPI.setRX in setup()).
static const uint8_t PIN_PN532_MISO = 20;
static const uint8_t PIN_PN532_SS = 21;

// External "tag read OK" status LED (DESIGN.md §4.2): the reader lives in a
// case, so the onboard GP25 LED is not visible — drive a panel LED on GP15
// (via a series resistor to GND).
static const uint8_t PIN_STATUS_LED = 15;

// ------------------------------------------------------------- tunables
static const uint32_t SCAN_WINDOW_MS = 30000;  // §7.2, tune at bring-up
static const uint32_t RESYNC_IDLE_US = 2000;   // §9.2 idle-gap resync
static const uint16_t PROBE_TIMEOUT_MS = 100;

// BRING-UP SWITCHES (§10 step 2). GBA SIO Normal mode is believed to be
// SPI mode 3 (clock idle high; slave shifts out on falling edge, GBA samples
// on rising) and MSB-first — confirm against GBATEK / gba-link-connection
// during the echo test, and flip these if the data is consistently wrong.
static const bool MSB_FIRST = true;

// ------------------------------------------------------------- globals
Adafruit_PN532 nfc(PIN_PN532_SS);
linkproto::LinkProtocol proto;

static uint8_t cardBuf[3500];        // decoded payload served to the GBA
static uint16_t cardLen = 0;
static uint8_t areaBuf[1024];        // NTAG data-area scratch
static char lineBuf[8192];           // CDC line buffer (4K payload as hex)
static uint8_t stationBuf[3500];     // write-station payload scratch

static PIO linkPio = pio0;
static const uint linkSm = 0;
static uint linkProgOffset = 0;
static volatile uint32_t lastRxUs = 0;
static volatile uint8_t lastReply = linkproto::ST_SLEEPING;
static volatile bool linkDirty = false;  // a byte arrived since last resync

enum ScanState { IDLE, WINDOW };
static ScanState scanState = IDLE;
static uint32_t windowStartMs = 0;
// §8.1 debounce, per DESIGN.md: the UID is remembered at ACK — only a card
// the GBA actually accepted — and holds until the tag leaves the field, so
// the just-committed card resting on the pad doesn't re-commit when the
// scan flow re-arms. Failed reads remember nothing and simply retry.
static uint8_t pendingUid[7];       // read + delivered, awaiting ACK
static uint8_t pendingUidLen = 0;
static uint8_t ackedUid[7];         // committed; debounced while present
static uint8_t ackedUidLen = 0;

// ------------------------------------------ link role / station transport
// SD (GP9) selects the link port's role (DESIGN.md §4.5). GBA mode runs the
// PIO SPI slave and serves the write station over USB; laptop mode tears the
// SPI slave down, brings up a PIO UART on the same SO/SI pins, and serves the
// station over that instead. The two hosts are mutually exclusive.
enum LinkMode { MODE_GBA, MODE_LAPTOP };
static LinkMode linkMode = MODE_GBA;

// PIO UART for laptop mode: TX on SI (GP8, already our output in SPI mode),
// RX on SO (GP7, already our input) — pin directions are unchanged across
// modes, only the PIO program on those pins swaps. The §4.5 adapter must be
// wired GBA-style (TX on its socket's SO pin) so the same crossed cable
// serves both hosts.
// Constructed in setup() once the strap has fixed PIN_SI/PIN_SO.
static SerialPIO* linkUart = nullptr;

// The active console: write-station replies and "# " debug both go here —
// USB CDC in GBA mode, the link UART in laptop mode.
static Print* stationOut = &Serial;

static void dbg(const char* fmt, ...) {
  char buf[160];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof buf, fmt, ap);
  va_end(ap);
  stationOut->print("# ");
  stationOut->println(buf);
}

// ------------------------------------------------------ PIO SPI slave
//
// Program (4 instructions), assembled at runtime with pio_encode_* so no
// pioasm build step is needed:
//     wait 0 gpio SC     ; falling edge: present our next bit
//     out pins, 1
//     wait 1 gpio SC     ; rising edge: sample the GBA's bit
//     in pins, 1
// Autopull/autopush at 8 bits. With shift-left (MSB first), TX bytes are
// pushed as (byte << 24) and RX words read as the low 8 bits.

static void linkPreload(uint8_t reply) {
  lastReply = reply;
  pio_sm_put(linkPio, linkSm, MSB_FIRST ? ((uint32_t)reply << 24)
                                        : (uint32_t)reply);
}

static void __not_in_flash_func(linkIrqHandler)() {
  while (!pio_sm_is_rx_fifo_empty(linkPio, linkSm)) {
    uint32_t w = pio_sm_get(linkPio, linkSm);
    uint8_t cmd = MSB_FIRST ? (uint8_t)(w & 0xFF) : (uint8_t)(w >> 24);
    lastRxUs = time_us_32();
    linkDirty = true;
    linkPreload(proto.onCommand(cmd, millis()));
  }
}

static void linkSetup() {
  gpio_init(PIN_SC);
  gpio_set_dir(PIN_SC, GPIO_IN);
  gpio_pull_up(PIN_SC);  // idle-high clock; quiet when unplugged (§9.1)
  gpio_pull_up(PIN_SO);
  gpio_init(PIN_SD);
  gpio_set_dir(PIN_SD, GPIO_IN);
  gpio_pull_up(PIN_SD);

  uint16_t insn[4] = {
      (uint16_t)pio_encode_wait_gpio(false, PIN_SC),
      (uint16_t)pio_encode_out(pio_pins, 1),
      (uint16_t)pio_encode_wait_gpio(true, PIN_SC),
      (uint16_t)pio_encode_in(pio_pins, 1),
  };
  struct pio_program prog = {insn, 4, -1};
  linkProgOffset = pio_add_program(linkPio, &prog);

  pio_gpio_init(linkPio, PIN_SI);
  pio_gpio_init(linkPio, PIN_SO);
  pio_sm_set_consecutive_pindirs(linkPio, linkSm, PIN_SI, 1, true);
  pio_sm_set_consecutive_pindirs(linkPio, linkSm, PIN_SO, 1, false);

  pio_sm_config c = pio_get_default_sm_config();
  sm_config_set_wrap(&c, linkProgOffset, linkProgOffset + 3);
  sm_config_set_out_pins(&c, PIN_SI, 1);
  sm_config_set_in_pins(&c, PIN_SO);
  // shift_right=false => shift left => MSB-first on the wire.
  sm_config_set_out_shift(&c, !MSB_FIRST, true, 8);
  sm_config_set_in_shift(&c, !MSB_FIRST, true, 8);
  pio_sm_init(linkPio, linkSm, linkProgOffset, &c);

  irq_set_exclusive_handler(PIO0_IRQ_0, linkIrqHandler);
  pio_set_irq0_source_enabled(linkPio, pis_sm0_rx_fifo_not_empty, true);
  irq_set_enabled(PIO0_IRQ_0, true);

  pio_sm_set_enabled(linkPio, linkSm, true);
  linkPreload(proto.status());
}

// §9.2: with no chip-select line, a cable glitch can leave the shifters
// mid-byte forever. If the link has been idle past the resync gap, restart
// the state machine at bit 0 and re-preload the last reply.
static void linkResyncIfIdle() {
  if (!linkDirty) return;
  if ((uint32_t)(time_us_32() - lastRxUs) < RESYNC_IDLE_US) return;
  noInterrupts();
  pio_sm_set_enabled(linkPio, linkSm, false);
  pio_sm_clear_fifos(linkPio, linkSm);
  pio_sm_restart(linkPio, linkSm);
  pio_sm_exec(linkPio, linkSm, pio_encode_jmp(linkProgOffset));
  pio_sm_set_enabled(linkPio, linkSm, true);
  linkPreload(lastReply);
  linkDirty = false;
  interrupts();
}

// --------------------------------------------------------- PN532 helpers

namespace tags {  // namespace: keeps the .ino preprocessor from generating
                  // broken auto-prototypes for functions taking TagInfo&

static const uint8_t DEFAULT_KEY[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

struct TagInfo {
  enum Kind { NONE, NTAG, CLASSIC_1K, CLASSIC_4K } kind = NONE;
  uint8_t uid[7];
  uint8_t uidLen = 0;
  uint16_t ntagDataBytes = 0;  // NTAG: total Type 2 data area bytes
  const char* name = "?";
  uint16_t cap = 0;            // usable payload capacity
};

static bool selectTag(TagInfo& t, uint16_t timeoutMs) {
  t = TagInfo();
  if (!nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, t.uid, &t.uidLen,
                               timeoutMs))
    return false;

  if (t.uidLen == 7) {
    // NTAG21x: capability container (page 3) byte 2 gives data area / 8.
    uint8_t cc[4];
    if (!nfc.ntag2xx_ReadPage(3, cc)) return false;
    t.kind = TagInfo::NTAG;
    t.ntagDataBytes = (uint16_t)cc[2] * 8;
    switch (cc[2]) {
      case 0x12: t.name = "NTAG213"; break;
      case 0x3E: t.name = "NTAG215"; break;
      case 0x6D: t.name = "NTAG216"; break;
      default:   t.name = "NTAG2xx"; break;
    }
    uint16_t overhead = 19;  // worst-case NDEF overhead (envelope.h)
    t.cap = t.ntagDataBytes > overhead ? t.ntagDataBytes - overhead : 0;
    return true;
  }

  if (t.uidLen == 4) {
    // MIFARE Classic. 4K iff sector 32 (block 128) authenticates. A failed
    // auth desyncs the card's crypto state, so reselect before retrying.
    if (nfc.mifareclassic_AuthenticateBlock(t.uid, t.uidLen, 128, 0,
                                            (uint8_t*)DEFAULT_KEY)) {
      t.kind = TagInfo::CLASSIC_4K;
      t.name = "MIFARE4K";
      t.cap = envelope::ZJMS_CAP_4K;
      return true;
    }
    uint8_t uid2[7], uid2Len = 0;
    if (!nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid2, &uid2Len,
                                 PROBE_TIMEOUT_MS))
      return false;
    if (nfc.mifareclassic_AuthenticateBlock(t.uid, t.uidLen, 4, 0,
                                            (uint8_t*)DEFAULT_KEY)) {
      t.kind = TagInfo::CLASSIC_1K;
      t.name = "MIFARE1K";
      t.cap = envelope::ZJMS_CAP_1K;
      return true;
    }
    t.name = "MIFARE-locked";  // non-default keys: not one of ours
    t.cap = 0;
    return true;
  }
  return false;
}

// Classic: read/write `count` bytes linearly across the ZJMS block map,
// authenticating whenever the sector changes. offsetBlocks skips the first
// N mapped blocks (unused for now; header and payload are contiguous).
static bool classicSpan(TagInfo& t, bool write, uint8_t* buf, uint32_t count) {
  uint16_t nBlocks = (uint16_t)((count + 15) / 16);
  uint16_t maxBlocks = t.kind == TagInfo::CLASSIC_4K ? envelope::ZJMS_BLOCKS_4K
                                                     : envelope::ZJMS_BLOCKS_1K;
  if (nBlocks > maxBlocks) return false;
  int lastSector = -1;
  uint8_t block16[16];
  for (uint16_t i = 0; i < nBlocks; i++) {
    uint16_t blk = envelope::zjmsBlock(i);
    int sector = envelope::sectorOfBlock(blk);
    if (sector != lastSector) {
      if (!nfc.mifareclassic_AuthenticateBlock(t.uid, t.uidLen, blk, 0,
                                               (uint8_t*)DEFAULT_KEY))
        return false;
      lastSector = sector;
    }
    uint32_t off = (uint32_t)i * 16;
    uint32_t n = count - off < 16 ? count - off : 16;
    if (write) {
      memset(block16, 0, 16);
      memcpy(block16, buf + off, n);
      if (!nfc.mifareclassic_WriteDataBlock(blk, block16)) return false;
    } else {
      if (!nfc.mifareclassic_ReadDataBlock(blk, block16)) return false;
      memcpy(buf + off, block16, n);
    }
  }
  return true;
}

// Read the tag in the field and decode its payload into out.
// Returns a station::Err code; fills *n on success.
static int readTagPayload(TagInfo& t, uint8_t* out, uint16_t outCap,
                          uint16_t* n) {
  if (t.kind == TagInfo::NTAG) {
    // Read the whole data area, then parse. TODO: NTAG FAST_READ for speed.
    uint16_t total = t.ntagDataBytes;
    if (total > sizeof areaBuf) total = sizeof areaBuf;
    for (uint16_t off = 0; off < total; off += 4) {
      if (!nfc.ntag2xx_ReadPage(4 + off / 4, areaBuf + off))
        return station::ERR_READ_FAIL;
    }
    const uint8_t* pl;
    uint16_t plLen;
    if (!envelope::parseNdef(areaBuf, total, &pl, &plLen))
      return station::ERR_READ_FAIL;
    if (plLen > outCap) return station::ERR_READ_FAIL;
    memcpy(out, pl, plLen);
    *n = plLen;
    return station::OK;
  }
  if (t.kind == TagInfo::CLASSIC_1K || t.kind == TagInfo::CLASSIC_4K) {
    uint8_t hdr[16];
    if (!classicSpan(t, false, hdr, 16)) return station::ERR_READ_FAIL;
    if (memcmp(hdr, envelope::ZJMS_MAGIC, 4) != 0)
      return station::ERR_READ_FAIL;
    uint16_t len = (uint16_t)hdr[4] | ((uint16_t)hdr[5] << 8);
    if (len > t.cap || len > outCap) return station::ERR_READ_FAIL;
    // Re-read header + payload contiguously into a scratch span over `out`.
    // (Header is 6 bytes; reuse out with room for the header shift.)
    static uint8_t span[3500 + 16];
    if (!classicSpan(t, false, span, (uint32_t)envelope::ZJMS_HEADER_BYTES + len))
      return station::ERR_READ_FAIL;
    memcpy(out, span + envelope::ZJMS_HEADER_BYTES, len);
    *n = len;
    return station::OK;
  }
  return station::ERR_READ_FAIL;
}

static int writeTagPayload(TagInfo& t, const uint8_t* payload, uint16_t n) {
  if (n > t.cap) return station::ERR_TOO_LARGE;
  if (t.kind == TagInfo::NTAG) {
    uint16_t total = envelope::buildNdef(payload, n, areaBuf, sizeof areaBuf);
    if (total == 0 || total > t.ntagDataBytes) return station::ERR_TOO_LARGE;
    uint16_t padded = (uint16_t)((total + 3) & ~3u);
    memset(areaBuf + total, 0, padded - total);
    for (uint16_t off = 0; off < padded; off += 4) {
      if (!nfc.ntag2xx_WritePage(4 + off / 4, areaBuf + off))
        return station::ERR_WRITE_FAIL;
    }
    return station::OK;
  }
  if (t.kind == TagInfo::CLASSIC_1K || t.kind == TagInfo::CLASSIC_4K) {
    static uint8_t span[3500 + 16];
    memcpy(span, envelope::ZJMS_MAGIC, 4);
    span[4] = (uint8_t)(n & 0xFF);
    span[5] = (uint8_t)(n >> 8);
    memcpy(span + envelope::ZJMS_HEADER_BYTES, payload, n);
    if (!classicSpan(t, true, span, (uint32_t)envelope::ZJMS_HEADER_BYTES + n))
      return station::ERR_WRITE_FAIL;
    return station::OK;
  }
  return station::ERR_WRITE_FAIL;
}

}  // namespace tags

// ------------------------------------------------------- write station

static bool stProbe(void*, char* chip, size_t chipCap, char* uid,
                    size_t uidCap, uint16_t* cap) {
  tags::TagInfo t;
  if (!tags::selectTag(t, PROBE_TIMEOUT_MS)) return false;
  snprintf(chip, chipCap, "%s", t.name);
  size_t u = 0;
  for (uint8_t i = 0; i < t.uidLen && u + 2 < uidCap; i++)
    u += snprintf(uid + u, uidCap - u, "%02x", t.uid[i]);
  *cap = t.cap;
  return true;
}

static int stWrite(void*, const uint8_t* payload, uint16_t n) {
  tags::TagInfo t;
  if (!tags::selectTag(t, PROBE_TIMEOUT_MS)) return station::ERR_NO_TAG;
  return tags::writeTagPayload(t, payload, n);
}

static int stRead(void*, uint8_t* out, uint16_t cap, uint16_t* n) {
  tags::TagInfo t;
  if (!tags::selectTag(t, PROBE_TIMEOUT_MS)) return station::ERR_NO_TAG;
  return tags::readTagPayload(t, out, cap, n);
}

static void stEmit(void*, const char* s) { stationOut->print(s); }

station::TagOps tagOps{nullptr, stProbe, stWrite, stRead};
station::WriteStation ws(tagOps, stEmit, nullptr, lineBuf, sizeof lineBuf,
                         stationBuf, sizeof stationBuf);

// ----------------------------------------------------- link mode switching

// SD low: hand the SO/SI pins from the SPI slave to a PIO UART and serve the
// write station over it (DESIGN.md §4.5). The GBA is not connected in this
// mode, so tearing the SPI slave down is safe.
static void enterLaptopMode() {
  pio_sm_set_enabled(linkPio, linkSm, false);  // stop serving the GBA
  linkUart->begin(115200);                     // claim SO/SI as a PIO UART
  linkMode = MODE_LAPTOP;
  stationOut = linkUart;
  scanState = IDLE;
  ws.setBusy(false);
  dbg("mode: laptop write station (SD low, link = UART 115200)");
}

// SD high: release the UART and restart the SPI slave at bit 0.
static void enterGbaMode() {
  linkUart->end();  // release SO/SI
  pio_gpio_init(linkPio, PIN_SI);
  pio_gpio_init(linkPio, PIN_SO);
  pio_sm_set_consecutive_pindirs(linkPio, linkSm, PIN_SI, 1, true);
  pio_sm_set_consecutive_pindirs(linkPio, linkSm, PIN_SO, 1, false);
  pio_sm_clear_fifos(linkPio, linkSm);
  pio_sm_restart(linkPio, linkSm);
  pio_sm_exec(linkPio, linkSm, pio_encode_jmp(linkProgOffset));
  pio_sm_set_enabled(linkPio, linkSm, true);
  linkMode = MODE_GBA;
  stationOut = &Serial;
  linkPreload(proto.status());
  dbg("mode: GBA link (SD high, link = SPI slave)");
}

// Sample SD between transactions and switch roles once it settles (§4.5).
// Debounced so a noisy plug event doesn't flap the PIO reconfiguration.
static void serviceMode(uint32_t now) {
  static bool lastRaw = false;
  static uint32_t sinceMs = 0;
  static const uint32_t DEBOUNCE_MS = 50;
  bool raw = (gpio_get(PIN_SD) == 0);  // adapter grounds SD => laptop
  if (raw != lastRaw) {
    lastRaw = raw;
    sinceMs = now;
    return;
  }
  if ((uint32_t)(now - sinceMs) < DEBOUNCE_MS) return;
  if (raw && linkMode == MODE_GBA && scanState == IDLE) enterLaptopMode();
  else if (!raw && linkMode == MODE_LAPTOP) enterGbaMode();
}

// ------------------------------------------------------------ scan flow

static bool tryScanOnce() {
  tags::TagInfo t;
  if (!tags::selectTag(t, PROBE_TIMEOUT_MS)) {
    ackedUidLen = 0;  // field is empty: the committed card left, debounce releases
    return false;
  }
  if (t.uidLen == ackedUidLen && memcmp(t.uid, ackedUid, t.uidLen) == 0)
    return false;  // §8.1: the just-committed card still resting on the pad
  // announce the read the moment the tag is selected — the payload pull
  // takes seconds, and the GBA shows "Reading..." for its real duration
  proto.setStatus(linkproto::ST_READING);
  uint16_t n = 0;
  int e = tags::readTagPayload(t, cardBuf, sizeof cardBuf, &n);
  if (e != station::OK) {
    dbg("tag %s rejected (err=%s)", t.name, station::errName(e));
    proto.setStatus(linkproto::ST_SCANNING);  // back to hunting
    return false;  // transient failure: retry on the very next probe
  }
  memcpy(pendingUid, t.uid, t.uidLen);
  pendingUidLen = t.uidLen;
  cardLen = n;
  dbg("read %u bytes from %s", n, t.name);
  return true;
}

// ------------------------------------------------------------ lifecycle

// The LED is a power light: solid on whenever the firmware runs. A card
// read acknowledges by winking it OFF for 500ms (loop() restores it).
static uint32_t ledRestoreAt = 0;

void setup() {
  Serial.begin(115200);
  pinMode(PIN_STATUS_LED, OUTPUT);
  digitalWrite(PIN_STATUS_LED, HIGH);

  // SO/SI strap (physical pin 2): open = crossed cable, ground = straight.
  pinMode(PIN_LINKMODE, INPUT_PULLUP);
  delay(1);  // let the pull-up settle before sampling
  bool crossed = digitalRead(PIN_LINKMODE);
  PIN_SO = crossed ? 7 : 8;
  PIN_SI = crossed ? 8 : 7;
  static SerialPIO uart(PIN_SI, PIN_SO, 256);
  linkUart = &uart;

  linkSetup();

  SPI.setRX(PIN_PN532_MISO);  // PCB routes MISO off the SPI0 default (GP16)
  nfc.begin();
  uint32_t ver = nfc.getFirmwareVersion();
  static char info[40];  // V-reply identity fields; outlives setup()
  size_t n = 0;
  if (ver) {
    nfc.SAMConfig();
    n = snprintf(info, sizeof info, "pn532=%lu.%lu",
                 (ver >> 16) & 0xFF, (ver >> 8) & 0xFF);
    dbg("PN532 fw %lu.%lu ready", (ver >> 16) & 0xFF, (ver >> 8) & 0xFF);
  } else {
    n = snprintf(info, sizeof info, "pn532=absent");
    dbg("PN532 NOT FOUND - check wiring/DIP switches (SPI mode)");
  }
  snprintf(info + n, sizeof info - n, " link=%s",
           crossed ? "crossed" : "straight");
  ws.setInfo(info);
  dbg("gba-card-reader up; link on SC=%u SO=%u SI=%u (%s)",
      PIN_SC, PIN_SO, PIN_SI, crossed ? "crossed" : "straight");
}

void loop() {
  uint32_t now = millis();
  if (ledRestoreAt && (int32_t)(now - ledRestoreAt) >= 0) {
    digitalWrite(PIN_STATUS_LED, HIGH);
    ledRestoreAt = 0;
  }
  serviceMode(now);

  if (linkMode == MODE_LAPTOP) {
    // Laptop owns the link port: run only the write station over the UART.
    while (linkUart->available()) ws.feed((char)linkUart->read());
    return;
  }

  proto.tick(now);
  linkResyncIfIdle();

  while (Serial.available()) ws.feed((char)Serial.read());

  if (proto.takeScanRequest()) {
    scanState = WINDOW;
    windowStartMs = now;
    ws.setBusy(true);
    dbg("scan window open");
  }
  if (proto.takeAck()) {
    // the GBA accepted the payload: this is the moment the §8.1 debounce
    // remembers the card (DESIGN.md "wait for GBA ACK -> remember UID")
    memcpy(ackedUid, pendingUid, sizeof ackedUid);
    ackedUidLen = pendingUidLen;
    dbg("payload ACKed by GBA");
  }
  if (proto.takeSleepRequest()) {
    // the GBA closed its scan dialog: end the window now instead of
    // waiting out the timeout (same path — DESIGN.md §7.2 SLEEP)
    if (scanState == WINDOW) {
      scanState = IDLE;
      ws.setBusy(false);
      dbg("scan window closed by GBA");
    }
  }

  if (scanState == WINDOW) {
    if ((uint32_t)(now - windowStartMs) > SCAN_WINDOW_MS) {
      scanState = IDLE;
      proto.setStatus(linkproto::ST_SLEEPING);
      ws.setBusy(false);
      dbg("scan window timed out");
    } else if (tryScanOnce()) {
      proto.setPayload(cardBuf, cardLen);  // status -> READY
      scanState = IDLE;
      ws.setBusy(false);
      digitalWrite(PIN_STATUS_LED, LOW);   // wink off to acknowledge the tap
      ledRestoreAt = now + 500;
    }
  }
}

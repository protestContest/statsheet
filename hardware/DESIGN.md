# GBA NFC Card Reader — Design Doc

**Status:** draft v2 — 2026-07-10 (implementation-ready)
**Author:** Zack (with design assistance from Claude)

## 1. Overview

A handheld NFC card reader that connects to a Game Boy Advance via the link
port. Players tap physical cards (standard TCG-size cards or DM-printed cards
with NFC stickers) against the reader; the card's data payload (up to ~1KB,
e.g. a D&D item/stat block) is transferred to a running GBA game.

Interaction model: tap a card → reader beeps/blinks → card appears in-game.
No jig, no aiming, works in any lighting, one card at a time.

### Goals

- Read up to ~1KB of structured data from a physical card in under a second.
- Handheld, battery-powered, hot-pluggable — survives cable yanks and
  power-cycling either device with no reboot ritual.
- Cards are cheap to create at home: print card face, write a sticker, done.
  DM can invent a new card mid-campaign.
- The reader doubles as the card **write station**: payload bytes in over USB
  serial, written to a tag — no phone required (§8.3).
- Trigger-based, low-power operation: the NFC side sleeps until the GBA
  requests a scan.
- All commodity parts, all 3.3V logic, no custom PCB required for v1.

### Non-goals

- Reading multiple cards at once / reading through a deck.
- Writing data back to cards **from the GBA** (card writes happen only via
  the USB write station).
- Multiboot ROM upload over the link cable.
- Counterfeit resistance.

## 2. Key decisions and why

| Decision | Rationale |
|---|---|
| NFC instead of QR/barcode | Optical decoding of ~1KB QR (version 22+) is at the ragged edge of cheap scan engines handheld; NFC has no optics — no focus/lighting/aiming/print-size problems. Card face stays 100% art. Cards become rewritable. Same tech as amiibo/Skylanders. |
| ISO14443A chip family (NTAG216 + MIFARE Classic 4K), not ST25DV/DESFire | ST25DV (ISO15693) effectively doesn't exist as retail stickers. DESFire's price premium buys crypto we never use — the only "security" property we rely on is the UID (debounce), which every chip has. Classic 4K is the ISO14443A cost-per-byte floor (~3.4KB at ~$0.40–0.80); its broken crypto and flaky phone support don't matter because our own write station is the writer. |
| PN532 reader module | ~$6, mature libraries, UART/SPI/I2C, 3.3V, reads both NTAG and Classic natively (sector auth with default keys is simpler than DESFire APDUs). |
| Raspberry Pi Pico as bridge MCU | RP2040 PIO implements a rock-solid SPI slave against the GBA's clock with zero interrupt-latency worries. $4. v2 can shrink to an RP2040-Zero/XIAO with identical firmware. |
| GBA as SPI master, polling | Slaves can't speak first; GBA polls a status byte once per frame (VBlank). Stateless polling doubles as the hot-plug recovery mechanism. |
| Trigger-based scanning | GBA sends CMD_SCAN when gameplay wants a card; PN532 stays powered down otherwise. Long standby, no accidental reads. |
| 2×AA power for v1 | No charger board, no LiPo handling, ~60–80h runtime at ~30mA. VSYS accepts 1.8–5.5V. v2 goes LiPo. |

## 3. System architecture

```
 [NFC card/sticker]
        ) ) )  13.56MHz ISO14443A
 ┌──────────────────────────────────────────────┐
 │  READER                                      │
 │  PN532 ──SPI──> RP2040 (Pico)                │
 │                   │  PIO SPI slave           │
 │  2×AA ─switch─> VSYS                         │
 └───────────────────│──────────────────────────┘
                     │ link cable (SC/SO/SI/SD/GND)
                ┌────▼────┐
                │   GBA   │  SIO Normal mode (SPI), master, 256 kHz
                │  game   │  polls once per frame via gba-link-connection
                └─────────┘
```

Data flow: PN532 detects tag → Pico identifies chip type, reads NDEF payload,
validates, buffers → GBA's next STATUS poll sees "ready" → GBA streams the
payload over 2–3 frames, checks CRC, ACKs → Pico clears buffer, resumes.

## 4. Hardware

### 4.1 Bill of materials (v1)

| Item | Notes | ~Cost |
|---|---|---|
| Raspberry Pi Pico | Pico 2 / RP2350 also fine | $4 |
| PN532 NFC module | Elechouse V3 style (red board); DIP switch → SPI | $6–8 |
| GBA link-port plug or breakout | insideGadgets / Tindie / AliExpress; breakout board easiest for prototyping | $3–8 |
| 2×AA holder + cells | Alkaline or NiMH | $3 |
| Schottky diode (1N5817) | Battery→VSYS backfeed protection (optional if disciplined about the power switch during USB use — see §4.3) | $0.10 |
| Power switch, LED, wire | LED = "tag read OK" indicator, on from day one | $2 |
| NFC tags | Mix of NTAG216 stickers (~$0.30) and MIFARE Classic 4K ("S70") stickers/cards (~$0.40–0.80) | ~$15 for a starter pile |
| Enclosure | v1: project box or cardboard; see §11 | $0–10 |
| GBA + link cable | on hand | — |

### 4.2 GBA link port pinout and wiring

GBA link connector (looking at the port):

| Pin | Signal | Role (Normal mode) | Pico pin (PCB) |
|---|---|---|---|
| 1 | VCC 3.3V | **do not use** — can't source our ~100mA | — |
| 2 | SO | GBA data out (master out) | GP8 (PIO in) |
| 3 | SI | GBA data in (master in) | GP7 (PIO out) |
| 4 | SD | mode-select: laptop adapter grounds it (§4.5); floats high = GBA | GP9 |
| 5 | SC | clock, GBA drives | GP6 (PIO clock in) |
| 6 | GND | common ground — required | GND |

PN532 on SPI0: GP20 MISO / GP21 CS / GP18 SCK / GP19 MOSI. MISO is off the
arduino-pico SPI0 default (GP16), so the firmware sets `SPI.setRX(20)` —
GP20 is a valid SPI0 RX mux. Status LED GP15 (or onboard GP25). Assignments
match the PCB routing (moved from the pre-PCB provisional pins 2026-07-24).

**Wiring gotchas**
- Link cables cross SO↔SI internally, and third-party cables are
  inconsistent about SC/SD. **Beep out every conductor end-to-end with a
  multimeter; never trust wire colors.** (A plug/pigtail wired directly, with
  no cable in the path, avoids this entirely.)
- Everything is 3.3V — no level shifters anywhere.
- Grounds tie together through the link cable GND. Non-negotiable.

### 4.3 Power

- 2×AA → power switch → (Schottky diode) → Pico VSYS. Pico's buck-boost runs
  VSYS 1.8–5.5V, so cells are usable nearly to empty.
- PN532 powered from Pico 3V3 OUT (scan burst ~150mA fits the regulator's
  ~300mA budget).
- Budget: ~25–40mA Pico awake + ~100–150mA PN532 field-on + ~1mA PN532
  powered down. Trigger-based scanning (§7/§8) keeps the PN532 down except
  during a GBA-requested scan window, so average draw is the Pico idling
  (~10–25mA; less if the RP2040 sleeps between link IRQs). 2×AA ≈ 60–80h+.
- USB backfeed: plugging USB while batteries are switched in trickle-charges
  the cells (alkalines may leak if left for hours). Mitigate with the
  Schottky, NiMH cells, or the discipline of switching off before plugging in.

### 4.4 v2 miniaturization (future)

Goal: pod mounted on top of the GBA off the link plug, e-Reader / wireless
adapter style.

- MCU: Waveshare RP2040-Zero / Seeed XIAO RP2040 / Pimoroni Tiny 2040
  (~21×18mm, castellated). **Identical firmware** — PIO code ports as-is.
- Battery: 400–500mAh LiPo pouch (~30×35×5mm) + postage-stamp TP4056 USB-C
  charger. 2–3 sessions per charge at measured v1 draw.
- NFC: keep a full-size antenna — the coil IS the tap pad; shrinking it costs
  read range. Fight thickness, not footprint. "Mini" PN532 boards (~30×30mm)
  exist if needed.
- Layout: antenna as top face; LiPo offset toward back edge away from the
  antenna center (metal-free zone); MCU + charger beside.
- Endgame option: single custom PCB (RP2040 + PN532 + PCB-trace antenna +
  charger + link pads). ST/NXP publish antenna design app notes. Only if PCB
  design sounds fun — modules get ~85% of the size win.

### 4.5 Link-port serial adapter (laptop write path, optional)

An alternate transport for the write station (§8.2): drive the card-writing
protocol over the **link port** instead of the Pico's USB, so the device can
expose a single connector. Useful for the v2 pod (§4.4), which hides the USB
port. The reader presents one male link plug that mates with either the GBA
(female socket) or a laptop adapter (female socket) — same plug, two hosts,
never both at once.

**Adapter:** a female GBA link socket wired to a 3.3V USB-serial cable
(FTDI/CP2102-class — **3.3V signal levels, not a 5V adapter**; everything
downstream is 3.3V with no shifters). Three signal wires plus a mode strap:

| Adapter wire | → link socket pin | → Pico pin / role |
|---|---|---|
| USB-serial TX | 2 (SO) | GP8 — UART RX (already an input in SPI mode) |
| USB-serial RX | 3 (SI) | GP7 — UART TX (already an output in SPI mode) |
| GND | 6 (GND) | GND |
| tie to GND | 4 (SD) | GP9 — mode-select |

The TX/RX-to-pin mapping is chosen so **GP8 stays an input and GP7 stays an
output in both roles** — only the PIO program swaps (SPI slave ↔ PIO UART),
the pin directions don't. Build it as a direct plug-into-socket (no link
*cable* in the path) to avoid the SO↔SI crossover of §4.2. Leave the
adapter's VCC unconnected — the reader runs on its own battery/USB; feeding
its 3.3V into VSYS is possible but carries the §4.3 backfeed caveats.

**SD mode-select:** GP9 has a Pico pull-up, so with nothing attached — or a
GBA, which leaves SD unused — it floats high → **GBA / SPI mode**. The laptop
adapter grounds SD → low → **laptop / UART write mode**: the Pico stops the
PIO SPI slave, starts a PIO UART (115200) on the same pins, and feeds the
bytes straight into the existing write-station parser (§8.2). The default
(floating) is GBA mode, the common case; the failure mode of a disconnected
strap is the safe one. Mode is sampled at idle between transactions, and the
two hosts are already mutually exclusive (§8.2 `busy`). Caveat: a third-party
link cable that connects SD through could false-trigger — the direct-plug
adapter and single-plug topology keep SD under our control; a physical GBA/PC
switch is the fallback if SD proves unreliable in practice.

## 5. NFC tags

### 5.1 Chip selection

| Chip | Usable | Envelope | Form factors | Use for |
|---|---|---|---|---|
| NTAG216 | ~870 B | NDEF (Type 2) | stickers everywhere, cheap | default; ~82% of measured spell corpus |
| MIFARE Classic 4K | ~3.4 KB | raw sector layout (§6) | "S70" cards/stickers, cheapest $/byte | payloads >870 B |

Both are ISO14443A → one PN532 reads both; tag type is identified at tap time
from ATQA/SAK, firmware branches. The GBA never knows which chip it was.

**Classic 4K caveats, accepted deliberately** (it was initially ruled out for
these; the requirements changed): its CRYPTO1 crypto is broken — irrelevant,
we run factory default keys (FFFFFFFFFFFF) as plain storage; it's not an NFC
Forum tag type — irrelevant, our write station is the writer and our reader
the reader (phone fallback for Classic is Android-with-NXP-chipset at best;
iPhone never). Sector trailers eat ~1/4 of raw capacity → ~3.4KB usable.

Sizing ground truth (242-spell 2024 PHB wizard corpus through the packer):
~82% fit NTAG216; largest (Wish) is 2.2KB packed = 63% of Classic 4K; action
code shifts the split (worst case ~48 spells migrate tiers) but nothing
approaches the 4K ceiling.

ST25DV16K/64K (2–8KB, ISO15693) only re-enters the picture if going all-cards
and >4KB; requires swapping PN532 → PN5180. DESFire EV3 does the job but its
price premium is crypto we don't use. Both parked.

### 5.2 Sourcing

- NTAG216 stickers: Shop NFC, GoToTags, Amazon (verify chip in listing —
  "NFC sticker" defaults to NTAG213/144B, too small).
- MIFARE Classic 4K ("S70"): cards are commodity access-control stock;
  stickers exist but 1K dominates listings — verify "4K"/"S70" explicitly.
  Xinyetong/Alibaba, id-card shops, GoToTags. Clones are ubiquitous and fine
  for our use.
- Blank CR80 cards (85.6×54mm rigid PVC — NOT TCG size): all of the above.
  Standard TCG card is 63×88mm; Yu-Gi-Oh mini is 59×86mm. A 25–30mm sticker
  fits either with room to spare.

### 5.3 Card creation workflow

1. DM prints/has a card (any card stock).
2. Produce the payload bytes (game-defined format — out of scope here, §6).
3. Write payload to sticker via the reader's USB write-station mode (§8.2);
   phone tools (NFC Tools / Web-NFC form) remain a fallback for NTAG only —
   Classic 4K cards are written by our own tools exclusively.
4. Stick on card, roughly centered.

**Handling rules:** no metallic/foil inks or foil stock near the sticker; no
metal tables/tins during reads; tap one card at a time (anti-collision exists
but picking one tag from a stack is unreliable); adjacent stickers stacked
exactly on top of each other in a binder can detune — consistent center
placement + single-card taps makes it moot. Leave tags rewritable for a home
game (NTAG supports lock/password-protect if ever needed).

## 6. Payload contract (opaque bytes)

The reader does not interpret card data. Its contract with the GBA game:

- **Envelope, NTAG216:** the payload is the contents of the first NDEF record
  matching the agreed record type: NFC Forum external type **`zjm:stat`**
  (the one constant shared with the GBA game and writing tools; lets phone
  tools interoperate).
- **Envelope, MIFARE Classic 4K (raw sector layout):** no NDEF. Sector 0 is
  untouched (manufacturer block). Data begins at sector 1, block 4:
  magic `"ZJMS"` (4 bytes) + u16 LE payload length + payload bytes, written
  across data blocks in order, **skipping every sector trailer**. All sectors
  keep factory default keys (A/B = FFFFFFFFFFFF), default access bits; reads
  authenticate with key A. Usable: ~3.4KB. Write station owns this layout.
- **Delivery:** the payload bytes are handed to the GBA verbatim — no
  parsing, no versioning, no schema knowledge on the Pico. Length-prefixed
  and CRC16-protected by the link protocol (§7), which covers transport
  integrity only. The GBA never learns which chip or envelope was used.
- **Limits:** NTAG216 → ~870B; Classic 4K → ~3.4KB. The link protocol's
  16-bit length field imposes no practical ceiling.
- Data format, versioning, compression, and validation of *meaning* are the
  GBA game's concern, out of scope here. (Currently: a single bisquik v0
  resource data block, LZSS or uncompressed — packed by `tools/write-card`.)

## 7. Link protocol

### 7.1 Physical layer

- GBA SIO **Normal mode** (SPI-like), 8-bit transfers, GBA is master,
  **256 kHz** (2 MHz exists; not worth the margin loss over a hacked cable).
- Clock polarity / bit order per GBATEK — take framing constants from
  GBATEK / gba-link-connection docs, not trial and error.
- No chip-select line exists → framing recovery is our job (§9).

### 7.2 Command set

Strict command→response pairs; the slave's reply to command N arrives in
transfer N+1 (SPI slave preload). All bytes 8-bit.

| Cmd | Name | Reply (next transfer) |
|---|---|---|
| 0x01 | STATUS | 0xA0 sleeping / 0xA1 scanning / 0xA2 data ready / 0xA3 reading (tag selected, payload pull under way) |
| 0x02 | LEN_HI | payload length high byte |
| 0x03 | LEN_LO | payload length low byte |
| 0x04 | NEXT | next payload byte (repeat N times) |
| 0x05 | CRC_HI | CRC16 high byte |
| 0x06 | CRC_LO | CRC16 low byte |
| 0x07 | ACK | 0xA7; Pico clears buffer, returns to sleep |
| 0x08 | SCAN | 0xA1; wake PN532, open a scan window |
| 0x09 | SLEEP | 0xA0; end any scan window, field off, return to sleep |

- **Reserved values:** 0x00 and 0xFF are never valid status/reply framing
  values — they're what a floating or stuck line reads as (§9).
- Status values chosen with distinctive high bits so desync is detectable.
- A scan window ends on: tag read (→ data ready), window timeout (~30s,
  tunable → back to sleeping), another SCAN (restarts the window), or a
  SLEEP command (→ sleeping immediately).
- SLEEP lets the GBA close a scan window it opened without waiting out the
  timeout — the game sends it when the player dismisses the scan dialog
  without reading a tag, so the field powers off at once. It's a no-op
  from SLEEP (already asleep) and from READY (a read already sleeps on
  ACK), so it's always safe to send.

### 7.3 Timing

- GBA polls STATUS once per frame in VBlank (~60Hz; one transfer ≈ 31µs —
  negligible).
- On "data ready": burst reads. A few hundred transfers fit in one VBlank at
  256kHz → 1KB moves in 2–3 frames. Retries invisible to the player.

## 8. Pico firmware

**Stack:** C/C++ on Arduino-Pico core (earlephilhower) or raw Pico SDK.
Adafruit_PN532 for the NFC side. PIO program as the GBA-facing SPI slave
(hardware shifts bits against the GBA clock; CPU feeds/drains FIFOs, so
interrupt latency is a non-issue). MicroPython acceptable only for step-1
PN532 experiments.

Precedent that this link approach works far beyond our needs: afska's
`gba-remote-play` (video streaming to GBA over SIO from a Raspberry Pi) and
the `gba-link-connection` library ecosystem.

### 8.1 Structure

Two loosely-coupled halves (single core + IRQs is sufficient; dual-core is
available if convenient):

**NFC loop (main loop)**
```
SLEEP:    PN532 powered down; link service stays live (GBA can poll STATUS)
          CMD_SCAN → SCANNING
SCANNING: field on → InListPassiveTarget (short timeout, loop)
          window expires (~30s) → field off → SLEEP
          CMD_SLEEP → field off → SLEEP
          tag found → identify by SAK/ATQA
            NTAG:    Type 2 block reads → NDEF payload
            Classic 4K: key-A auth per sector (default keys) → block reads
                        of the raw layout (§6), trailers skipped
          validate envelope (NDEF record type `zjm:stat`, sane length — §6)
          → buffer payload, state=READY, field off, blink LED
READY:    wait for GBA ACK → remember UID → SLEEP
          (debounce: the ACKed UID doesn't retrigger while the tag stays in
          the field; it releases when a probe finds the field empty. Failed
          reads remember nothing — they retry on the next probe.)
```

**Link service (PIO + IRQ)**
- PIO state machine: 8 bits in / 8 bits out per GBA transfer.
- IRQ handler: read received command byte → preload next response byte into
  PIO TX FIFO.
- Response state machine indexed by last command; any unknown byte → reply
  with a benign "resync" value and reset to expecting STATUS.

### 8.2 USB write-station mode (required, v1)

The reader is also the card-writing tool — no phone in the pipeline. A
desktop script sends payload bytes over the always-present USB serial
console; the Pico writes the tag held to the antenna using the per-chip
envelope from §6 (NDEF `zjm:stat` on NTAG; raw ZJMS layout on Classic 4K,
which only our tools can write).

The write-station parser (`write_station.h`) consumes a plain byte stream, so
its transport is interchangeable: the same `V/P/W/R` line protocol runs over
the Pico's USB CDC (default) **or** over a UART on the link port via the §4.5
adapter, selected by the SD strap. The link-UART path lets a single connector
serve both the GBA and the laptop; the parser itself is unchanged.

**CDC protocol** (line-oriented text; payloads hex-encoded; every reply is a
single line starting `OK`/`ERR`; debug output is prefixed `#` and ignored by
tooling — protocol and debug console share the one serial port):

| Command | Reply | Purpose |
|---|---|---|
| `V` | `OK gba-card-reader proto=1 pn532=<maj.min\|absent>` | identify device / protocol version / NFC health (the boot banner scrolls by unseen, so V carries it) |
| `P` | `OK chip=<type> uid=<hex> cap=<n>` / `ERR no-tag` | probe tag + capacity |
| `W <hex>` | `OK wrote=<n>` / `ERR <code>` | write payload via §6 envelope |
| `R` | `OK <hex>` / `ERR <code>` | read payload back |

Error codes: `no-tag`, `too-large`, `bad-hex`, `write-fail`, `read-fail`,
`busy` (scan window active — modes are mutually exclusive).

**Desktop tools** (Python; PEP 723 inline deps, runnable via `uv run`;
shared logic in `tools/cardlib.py`):

- `tools/write-card <file>` — the write station client. Autodetects the
  Pico port by USB VID, polls `P` until a large-enough tag is present,
  writes, verifies via `R` read-back. A card *text* file (starts with `=`)
  is compiled to the card binary first (`../bisquik/support/card
  authoring.md` and `card format.md`); any other file is written verbatim.
  Either way the payload wraps as a single v0 resource data block
  (`../bisquik/support/res archive.md`): LZSS (never distance-1, per v0)
  with uncompressed fallback — one scheme, no nesting. `--check` reports
  sizes vs both tag budgets with no hardware; `--store` forces the outer
  block uncompressed.
- `tools/pack-card <file.txt>` — compile card text to a `.card` binary
  without writing anything to a tag (round-trip verified on every run);
  `--check` for sizing.

The reader firmware stays payload-agnostic — compiling and packing are
purely tool-side.

### 8.3 Permanent affordances

- USB serial debug console stays in the build forever — it's the only window
  into the middle of the system at the game table, and the USB port is free
  while running on battery.
- LED blink on successful tag read from day one (isolates "which half is
  silent" during integration).

## 9. Robustness: disconnect / hot-plug design

Designed in at three layers. Target: any unplug scenario costs at most one
discarded payload read and a re-tap; no reboot ritual ever.

### 9.1 Electrical — floating pins

- Pico internal pull-ups on SC (matches GBA idle-high clock) and pulls on
  data-in → "disconnected" is a clean quiet idle, not phantom clock noise.
- GBA side: with nothing attached its SI floats high → reads 0xFF. Hence
  reserved values: STATUS reply of 0xFF (floating) or 0x00 (stuck) ⇒ GBA
  shows "reader not connected" instead of interpreting noise.

### 9.2 Bit layer — framing desync

No CS line means a mid-byte cable yank leaves the PIO N bits into a shift and
every later byte misaligned ("consistent but wrong values" symptom).
**Idle-gap resync**, UART-style: a byte at 256kHz takes ~31µs; if SC is idle
>1ms while PIO is mid-byte, CPU restarts the PIO state machine to bit 0.
GBA's once-per-frame polling naturally provides the idle gaps, so desync
self-heals within one poll cycle. ~15 lines of code.

### 9.3 Protocol layer — no state waits forever

- **Pico:** multi-byte transaction stalls >100ms → abort to READY. Payload
  buffer cleared **only by explicit ACK**, so a half-finished read is free —
  the GBA just restarts from STATUS and streams again.
- **GBA:** per-transaction timeout + CRC16 check; on failure, fall back to
  the STATUS poll. The polling loop IS the recovery mechanism — no connection
  state to rebuild; "unplugged an hour then replugged" ≡ "never unplugged."
- CRC catches the marginal-connection case (loose plug corrupting bits
  without disconnecting): bad CRC → discard → re-read, invisible at 2–3
  frames per attempt.

Both sides are **stateless between transactions**; the only durable state
(the card payload) sits in the Pico's buffer until ACKed.

## 10. Build & test plan

> **Implementation status (2026-07-10):** initial implementation complete
> ahead of hardware — see `firmware/README.md`. Pico firmware compiles clean
> for rp2040 (arduino-cli); protocol/envelope/write-station logic and the
> GBA driver (`gba/card_reader.h`) are unit-tested natively, including an
> end-to-end simulated-link test of the real GBA driver against the real
> firmware protocol (pipelining, CRC-retry, absent-reader). Hardware-only
> unknowns are flagged in the README bring-up checklist (clock polarity /
> bit order being the big one).

Each step independently testable; don't start N+1 until N is boring.

1. **NFC alone.** Pico + PN532 on the bench, USB serial. Print UIDs, then
   NTAG NDEF payloads. Build the USB write-station mode (§8.2) here too —
   it's how all test cards get made, and writing exercises the same NFC
   plumbing. All NFC bugs die here with printf.
2. **Link alone.** PIO SPI slave echo test. GBA runs a gba-link-connection
   LinkSPI test ROM displaying sent/received bytes. All timing/polarity bugs
   die here with nothing else in the loop.
3. **Marry them.** Implement the §7 command protocol over the working link,
   fed from the working NFC buffer. End-to-end: tap card → data on GBA screen.
4. **Classic 4K + hardening.** Sector-auth read/write path for the raw ZJMS
   layout, UID debounce, CRC retry, idle-gap resync, timeouts.

**Abuse test checklist (step 2–3 exit criteria):**
- [ ] Boot GBA first, then Pico. And vice versa. And both with no cable.
- [ ] Yank cable mid-payload-transfer; replug; next poll succeeds.
- [ ] Power-cycle Pico mid-transfer; GBA recovers to "reader not connected"
      then reconnects.
- [ ] Loose-plug wiggle during transfer → CRC catches it, retry succeeds.
- [ ] Tap same card twice (debounce); tap two different cards back-to-back.
- [ ] SCAN with no tap → window times out; STATUS returns to sleeping.
- [ ] NTAG213 (too small) and unknown/garbage tag → rejected cleanly.

**GBA side:** devkitARM + libgba or Butano; gba-link-connection `LinkSPI`
master mode; card-reader driver ≈ 50-line state machine polled in VBlank.
Real-hardware testing required for link work (emulators won't model this);
flashcart, or multiboot over the link as a stretch convenience.

## 11. Enclosure

- **v0 (firmware dev):** cardboard and tape. Answers ergonomics for free.
- **v1 (first game night):** off-the-shelf ABS project box + drill. Layout
  constraint: PN532 flat against the inside top face (tap surface), antenna
  zone marked outside; **AA cells at the opposite end from the antenna**
  (metal detunes); USB cutout for reflashing; switch thumbable; zip-tie
  strain relief on the cable exit.
- **v2:** 3D-printed GBA-top pod per §4.4. Model PCBs as bounding boxes
  (community Pico/PN532 models exist), print the bottom tray alone first to
  test-fit, standoffs not glue.

## 12. Open questions / future work

Resolved 2026-07-09: record type is `zjm:stat`; scanning is trigger-based
(CMD_SCAN + low-power sleep); the USB write station is required v1 scope;
GBA→card write-back and multiboot are explicitly unsupported (§1 non-goals).
Resolved 2026-07-10: big-card chip is MIFARE Classic 4K, not DESFire (§5);
raw ZJMS sector layout specified (§6); CDC write protocol implemented in
`tools/write-card` with `--check` sizing mode; payload packing is bisquik v0
resource blocks, LZSS single-scheme; sizing validated against the full
242-spell 2024 PHB wizard corpus (~82% NTAG216 / rest Classic 4K, max 63%).
Resolved 2026-07-14: optional laptop write path over the link port (§4.5) — a
3.3V USB-serial adapter with an SD-strap mode-select between GBA/SPI and
laptop/UART, running a PIO UART that reuses the §8.2 write-station protocol on
the same GP8/GP7 pins (directions unchanged across modes).

Remaining:

- Confirm pin assignments (§4.2) at firmware bring-up.
- Tune scan-window length (~30s default) and sleep depth (RP2040 busy-idle
  vs sleep between link IRQs) against real battery behavior.
- v2 pod: LiPo + RP2040-Zero + printed mount; possibly custom PCB (§4.4).

# Firmware — GBA NFC card reader

Pico firmware + GBA driver for the design in `../DESIGN.md`. Written and
unit-tested ahead of hardware; the items under **Bring-up** below are the
things only real hardware can confirm.

## Layout

```
firmware/gba-card-reader/    Arduino sketch (Pico side)
  gba-card-reader.ino        glue: PIO SPI slave, PN532 ops, scan window, CDC,
                             SD mode-select (GBA/SPI <-> laptop/UART, §4.5)
  link_protocol.h            GBA command protocol state machine   [tested]
  envelope.h                 NDEF + ZJMS tag envelopes            [tested]
  write_station.h            USB write-station protocol           [tested]
  crc16.h                    CRC16/CCITT-FALSE                    [tested]
firmware/test/               native unit tests (no hardware)
gba/card_reader.h            GBA-side driver (transport-agnostic) [tested]
gba/example/main.cpp         reference integration (gba-link-connection)
```

## Build (Pico)

Arduino-Pico core (earlephilhower) + Adafruit PN532 library:

```sh
arduino-cli config add board_manager.additional_urls \
  https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json
arduino-cli core install rp2040:rp2040
arduino-cli lib install "Adafruit PN532"
arduino-cli compile --fqbn rp2040:rp2040:rpipico firmware/gba-card-reader
arduino-cli upload  --fqbn rp2040:rp2040:rpipico -p /dev/cu.usbmodem* firmware/gba-card-reader
```

(Arduino IDE works too: install the RP2040 core via Boards Manager and the
Adafruit PN532 library, open the sketch folder.)

## Tests (run on your Mac, no hardware)

```sh
cd firmware/test
c++ -std=c++17 -I../gba-card-reader test_main.cpp -o test_main && ./test_main
c++ -std=c++17 -I../gba-card-reader -I../../gba test_e2e.cpp -o test_e2e && ./test_e2e
```

`test_e2e.cpp` runs the real GBA driver against the real firmware protocol
through a simulated link — the command pipelining, CRC retry, and
absent-reader paths are all exercised there.

## Bring-up checklist (DESIGN.md §10)

Milestone 1 — NFC alone (Pico + PN532, USB only):
- [ ] `# PN532 fw x.y ready` appears on the serial console (else check the
      module's DIP switches are set to SPI, and the SPI wiring: MISO=GP16,
      SS=GP17, SCK=GP18, MOSI=GP19)
- [ ] `./tools/write-card <file>` writes an NTAG216 sticker and verifies
- [ ] Same against a MIFARE Classic 4K card (ZJMS raw layout)

Milestone 2 — link alone (GBA + LinkSPI echo ROM):
- [ ] **Clock polarity / bit order**: the firmware assumes SPI mode 3,
      MSB-first (`MSB_FIRST` in the .ino). If the GBA sees consistent-but-
      wrong bytes, flip it and/or swap the wait edges in `linkSetup()`.
      Confirm against GBATEK "SIO Normal Mode" before trusting either.
- [ ] Yank-the-cable abuse tests from DESIGN.md §10

Milestone 3 — end to end: press A on the GBA, tap a card, see the payload.

Milestone 4 — link-port serial (laptop write path, DESIGN.md §4.5):
- [ ] With the 3.3V USB-serial adapter grounding SD, `# mode: laptop write
      station` appears; `./tools/write-card --port <adapter>` writes a tag
      over the link UART (same `V/P/W/R` protocol as USB).
- [ ] Unground SD (or unplug the adapter) → `# mode: GBA link` returns and
      the GBA path works again. Toggle a few times; the PIO SPI-slave and PIO
      UART must hand the SO/SI pins back and forth cleanly.
- [ ] Confirm no false switch while a GBA is attached (SD should read high
      through the link cable; watch for the cable-connects-SD caveat in §4.5).

## Known deferred items (marked TODO in code)

- NTAG reads use page-at-a-time reads (~0.5s for a full 888B tag);
  switch to FAST_READ if tap latency annoys.
- PN532 hard power-down between scan windows (currently it just isn't
  polled; measure idle current before bothering).
- SD mode-select is implemented (§4.5) but unexercised on hardware — the
  GBA/SPI <-> laptop/UART handoff is a Milestone 4 bring-up item. The
  `write-card`/`read-card` tools autodetect the Pico's USB port, so writing
  over the adapter needs an explicit `--port <adapter-tty>`.

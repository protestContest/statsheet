#pragma once
#include "kit.h"

/*
The NFC card-reader link driver (../hardware/DESIGN.md §7): SIO Normal mode,
8-bit transfers, GBA as master at 256kHz, one STATUS poll per frame. A C
port of the tested reference driver (../hardware/gba/card_reader.h).

The scan dialog owns the interaction: ReaderScan opens a scan window (and
re-opens it when the reader's ~30s window times out back to sleeping),
ReaderPoll runs once per frame, and ReaderSleep closes the window when the
player dismisses the dialog. When ReaderPoll returns READER_READY the
payload has been streamed, CRC16-verified, and ACKed; ReaderPayload hands
it over. Emulators don't model the link — on them (and with no reader
attached) the line floats and the state reads READER_ABSENT.
*/

typedef enum {
  READER_ABSENT,    // STATUS reads 0x00/0xFF: nothing live on the cable
  READER_SLEEPING,  // reader idle; ReaderScan opens a window
  READER_SCANNING,  // scan window open, waiting for a tap
  READER_READING,   // card detected; the next poll streams the payload —
                    // one frame of headroom for the UI to paint "Reading..."
  READER_READY,     // ReaderPayload holds a verified payload
} ReaderState;

#define READER_MAX_PAYLOAD 3402  // Classic 4K ZJMS capacity

void InitReader(void);        // configure SIO Normal 8-bit master; idempotent
ReaderState ReaderPoll(void); // once per frame; streams the payload on READY
void ReaderScan(void);        // open/refresh a scan window (discards pending)
void ReaderSleep(void);       // close the window early; safe from any state
u8 *ReaderPayload(u32 *len);  // the verified payload, valid after READER_READY

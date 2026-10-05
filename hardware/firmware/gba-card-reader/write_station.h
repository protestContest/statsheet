#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>

// USB write-station CDC protocol (DESIGN.md §8.2).
//
// Line-oriented text over the USB serial console. Commands V/P/W/R; every
// reply is one line starting "OK"/"ERR"; debug output elsewhere in the
// firmware must be prefixed "# " so tooling can skip it.
//
// Tag operations are injected as callbacks so this parses/dispatches without
// hardware — unit-tested natively against fake ops.

namespace station {

enum Err {
  OK = 0,
  ERR_NO_TAG,
  ERR_TOO_LARGE,
  ERR_BAD_HEX,
  ERR_WRITE_FAIL,
  ERR_READ_FAIL,
  ERR_BUSY,
};

inline const char* errName(int e) {
  switch (e) {
    case ERR_NO_TAG:     return "no-tag";
    case ERR_TOO_LARGE:  return "too-large";
    case ERR_BAD_HEX:    return "bad-hex";
    case ERR_WRITE_FAIL: return "write-fail";
    case ERR_READ_FAIL:  return "read-fail";
    case ERR_BUSY:       return "busy";
    default:             return "unknown";
  }
}

struct TagOps {
  void* ctx;
  // Fill chip name, hex UID, and usable payload capacity. False if no tag.
  bool (*probe)(void* ctx, char* chip, size_t chipCap,
                char* uid, size_t uidCap, uint16_t* cap);
  // Write payload to the tag in the field (per-chip envelope). Err code.
  int (*write)(void* ctx, const uint8_t* payload, uint16_t n);
  // Read payload back. Err code; sets *n.
  int (*read)(void* ctx, uint8_t* out, uint16_t cap, uint16_t* n);
};

class WriteStation {
 public:
  using EmitFn = void (*)(void* ctx, const char* line);  // line without \n

  WriteStation(TagOps ops, EmitFn emit, void* emitCtx,
               char* lineBuf, size_t lineCap,
               uint8_t* payloadBuf, uint16_t payloadCap)
      : ops_(ops), emit_(emit), emitCtx_(emitCtx),
        line_(lineBuf), lineCap_(lineCap),
        buf_(payloadBuf), bufCap_(payloadCap) {}

  // Scan-window active: W/R/P answer ERR busy (modes are mutually exclusive).
  void setBusy(bool b) { busy_ = b; }

  // Extra identity fields appended to the V reply (e.g. "pn532=1.6" /
  // "pn532=absent"), set once at setup; the boot banner scrolls by before
  // any host attaches, so V is where health must be visible.
  void setInfo(const char* s) { info_ = s; }

  // Feed one received character; dispatches on newline.
  void feed(char c) {
    if (c == '\r') return;
    if (c != '\n') {
      if (lineLen_ < lineCap_ - 1) line_[lineLen_++] = c;
      else overflow_ = true;  // keep consuming until newline
      return;
    }
    line_[lineLen_] = 0;
    bool over = overflow_;
    lineLen_ = 0;
    overflow_ = false;
    if (line_[0] == 0) return;
    if (over) { fail(ERR_BAD_HEX); return; }
    dispatch();
  }

 private:
  void dispatch() {
    switch (line_[0]) {
      case 'V': {
        char out[96];
        snprintf(out, sizeof out, "OK gba-card-reader proto=1%s%s",
                 info_ ? " " : "", info_ ? info_ : "");
        emitLine(out);
        return;
      }
      case 'P': cmdProbe(); return;
      case 'W': cmdWrite(); return;
      case 'R': cmdRead(); return;
      default:  emitLine("ERR unknown-command"); return;
    }
  }

  void cmdProbe() {
    if (busy_) { fail(ERR_BUSY); return; }
    char chip[24], uid[24];
    uint16_t cap = 0;
    if (!ops_.probe(ops_.ctx, chip, sizeof chip, uid, sizeof uid, &cap)) {
      fail(ERR_NO_TAG);
      return;
    }
    char out[96];
    snprintf(out, sizeof out, "OK chip=%s uid=%s cap=%u", chip, uid, cap);
    emitLine(out);
  }

  void cmdWrite() {
    if (busy_) { fail(ERR_BUSY); return; }
    const char* hex = line_ + 1;
    while (*hex == ' ') hex++;
    int n = decodeHex(hex, buf_, bufCap_);
    if (n < 0) { fail(n == -2 ? ERR_TOO_LARGE : ERR_BAD_HEX); return; }
    if (n == 0) { fail(ERR_BAD_HEX); return; }
    int e = ops_.write(ops_.ctx, buf_, (uint16_t)n);
    if (e != OK) { fail(e); return; }
    char out[32];
    snprintf(out, sizeof out, "OK wrote=%d", n);
    emitLine(out);
  }

  void cmdRead() {
    if (busy_) { fail(ERR_BUSY); return; }
    uint16_t n = 0;
    int e = ops_.read(ops_.ctx, buf_, bufCap_, &n);
    if (e != OK) { fail(e); return; }
    // Emit "OK <hex>" — encode in chunks to keep stack use trivial.
    emitRaw("OK ");
    static const char* D = "0123456789abcdef";
    char chunk[65];
    uint16_t ci = 0;
    for (uint16_t i = 0; i < n; i++) {
      chunk[ci++] = D[buf_[i] >> 4];
      chunk[ci++] = D[buf_[i] & 0xF];
      if (ci == 64) { chunk[ci] = 0; emitRaw(chunk); ci = 0; }
    }
    chunk[ci] = 0;
    emitRaw(chunk);
    emitRaw("\n");
  }

  // -1 bad hex, -2 too large, else byte count.
  static int hexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  }
  int decodeHex(const char* s, uint8_t* out, uint16_t cap) {
    int n = 0;
    while (s[0]) {
      int hi = hexVal(s[0]);
      if (hi < 0) return -1;
      int lo = hexVal(s[1]);
      if (lo < 0) return -1;  // odd length lands here (s[1]=='\0')
      if (n >= cap) return -2;
      out[n++] = (uint8_t)((hi << 4) | lo);
      s += 2;
    }
    return n;
  }

  void fail(int e) {
    char out[32];
    snprintf(out, sizeof out, "ERR %s", errName(e));
    emitLine(out);
  }
  void emitLine(const char* s) { emitRaw(s); emitRaw("\n"); }
  void emitRaw(const char* s) { emit_(emitCtx_, s); }

  TagOps ops_;
  EmitFn emit_;
  void* emitCtx_;
  char* line_;
  size_t lineCap_;
  size_t lineLen_ = 0;
  bool overflow_ = false;
  uint8_t* buf_;
  uint16_t bufCap_;
  bool busy_ = false;
  const char* info_ = nullptr;
};

}  // namespace station

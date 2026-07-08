#include "kit.h"

static void Wake(void)
{
  DisableInterrupts(INT_KEYPAD);
  REG_KEYCNT = 0;
}

void SleepUntil(u16 keys)
{
  REG_KEYCNT = keys | 0xC000;
  OnInterrupt(INT_KEYPAD, Wake);
  Stop();
}

void WaitForInput(void)
{
  while ((~REG_KEYINPUT) & BTN_ANY) {}

  REG_KEYCNT = BTN_ANY | 0x4000;
  OnInterrupt(INT_KEYPAD, Wake);
  IntrWait(true, INT_KEYPAD);
}

#define AUTOKEY_DELAY 20  // ticks a key is held before repeating starts
#define AUTOKEY_RATE  5   // ticks between repeats

static u16 keys = 0;
static u16 lastKeys = 0;
static u32 autokeyStart = 0;
static u32 autoKeyTime = AUTOKEY_DELAY;

// The repeat timer is global, not per-key: any new press re-arms it. Holding
// one key and tapping another therefore restarts the held key's repeat, which
// is fine for one-finger D-pad use.
u16 GetInput(void)
{
  lastKeys = keys;
  keys = ~REG_KEYINPUT;

  if (KeyPressed(BTN_ANY)) {
    autokeyStart = TickCount();
    autoKeyTime = AUTOKEY_DELAY;
  } else if (TickCount() - autokeyStart > autoKeyTime) {
    autokeyStart = TickCount();
    autoKeyTime = AUTOKEY_RATE;
  }

  return keys;
}

// Collapse the press/release edge so no button reads as newly pressed until the
// next GetInput. A modal that exits mid-frame calls this so the input that
// dismissed it isn't misread by the handler resuming underneath it.
void FlushInput(void)
{
  lastKeys = keys;
}

bool KeyPressed(u16 btn)
{
  return (lastKeys ^ keys) & keys & btn;
}

bool KeyReleased(u16 btn)
{
  return (lastKeys ^ keys) & lastKeys & btn;
}

// Pulses true for exactly one tick per repeat period, so it must be checked
// every frame, after that frame's GetInput call.
static bool AutoKey(u16 btn)
{
  if (!(btn & keys)) return false;
  return TickCount() - autokeyStart == autoKeyTime;
}

// True when the key was just pressed or is auto-repeating. Use for keys that
// should repeat while held (cursor movement, value adjustment); keep
// KeyPressed for one-shot keys (commit, cancel, page cycling).
bool KeyFired(u16 btn)
{
  return KeyPressed(btn) || AutoKey(btn);
}

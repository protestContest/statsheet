#include "kit.h"

#define MGBA_LOG_FATAL 0
#define MGBA_LOG_ERROR 1
#define MGBA_LOG_WARN 2
#define MGBA_LOG_INFO 3
#define MGBA_LOG_DEBUG 4

#define REG_DEBUG_ENABLE (volatile u16*) 0x4FFF780
#define REG_DEBUG_FLAGS (volatile u16*) 0x4FFF700
#define REG_DEBUG_STRING (char*) 0x4FFF600

/* Signal mGBA to enable debugging features */
bool EnableDebug(void)
{
  *REG_DEBUG_ENABLE = 0xC0DE; // get it? "CODE"
  return *REG_DEBUG_ENABLE == 0x1DEA; // get it? "IDEA"
}

/* mGBA debug logging */
void Log(char *msg)
{
  u32 len = StrLen(msg);
  Copy(msg, REG_DEBUG_STRING, len+1);
  *REG_DEBUG_FLAGS = MGBA_LOG_INFO | 0x100;
}

void LogNum(i32 num)
{
  char msg[16] = {0};
  NumToString(num, msg);
  Log(msg);
}

void LogHex(u32 hex)
{
  char msg[16] = {0};
  HexToString(hex, msg);
  Log(msg);
}

/* Show an error screen */
void Error(char *msg)
{
  if (msg) Log(msg);  // emulator logs see the failure even when headless
  // an assert inside a clipped child view must still draw on the whole screen
  DrawState full = {{0, 0}, {0, 0, SCREEN_W, SCREEN_H}};
  SetDrawState(&full);
  SetBackground(DK_GRAY);
  ClearScreen();
  HideLayer(DISP_OBJ);

  // stop.tga must stay uncompressed in the manifest: Error can run inside the
  // out-of-memory path, so fetching this resource must never allocate
  TGA *stop = GetResource("stop.tga");
  ShowImage(stop, SCREEN_W/2 - stop->width/2, SCREEN_H/4 - stop->height/2);

  if (msg) {
    FontInfo info;
    GetFontInfo(&info);
    u32 width = TextWidth(msg);
    u32 height = TextHeight(msg);
    SetColor(WHITE);
    MoveTo(SCREEN_W/2 - width/2, 3*SCREEN_H/4 - height/2 + info.ascent);
    Print(msg);
  }

  IntrWait(true, 0);
}

// The game registers a resolver that names the card code currently
// running ("Card.attr" or nil), shown on the assert screen and logged.
// A callback so the low-level kit needn't reference the card layer.
static char *(*g_crashCtxFn)(void) = 0;

void SetCrashContextFn(char *(*fn)(void))
{
  g_crashCtxFn = fn;
}

void AssertFail(char *file, u32 line, char *expr)
{
  char msg[256] = {0};
  CopyStr("Assertion failed\n^:^\n^", msg);
  FormatStr(msg, file, 256);
  FormatInt(msg, line, 256);
  FormatStr(msg, expr, 256);
  // the resolver calls GetString etc., which could itself assert — guard
  // against recursing into AssertFail forever
  static bool resolving = false;
  char *ctx = 0;
  if (g_crashCtxFn && !resolving) {
    resolving = true;
    ctx = g_crashCtxFn();
    resolving = false;
  }
  if (ctx) {  // the card code that was running, if any
    char *end = msg + StrLen(msg);
    end = StrCat(end, "\nin ");
    *StrCat(end, ctx) = 0;
    Log("in card code:");
    Log(ctx);
  }
  Error(msg);
}

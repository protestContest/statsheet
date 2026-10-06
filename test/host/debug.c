#include "kit.h"
#include "harness.h"
#include <stdio.h>
#include <stdlib.h>

/*
The kit's debug layer (src/kit/debug.c), for the harness: logs go to the
test transcript, and an error or failed assert ends the test process with
the message and the card code that was running.
*/

bool EnableDebug(void) { return true; }

void Log(char *msg) { HarnessLog("log", msg); }

void LogNum(i32 num)
{
  char buf[16];
  snprintf(buf, sizeof buf, "%d", num);
  Log(buf);
}

void LogHex(u32 hex)
{
  char buf[16];
  snprintf(buf, sizeof buf, "0x%08X", hex);
  Log(buf);
}

static char *(*crashContext)(void) = 0;

void SetCrashContextFn(char *(*fn)(void)) { crashContext = fn; }

void Error(char *msg)
{
  HarnessAbort("error", msg ? msg : "(no message)");
}

void AssertFail(char *file, u32 line, char *expr)
{
  static bool resolving = false;
  char *ctx = 0;
  if (crashContext && !resolving) {
    resolving = true;
    ctx = crashContext();
    resolving = false;
  }
  char msg[512];
  snprintf(msg, sizeof msg, "%s:%u: %s%s%s", file, line, expr,
      ctx ? " in " : "", ctx ? ctx : "");
  HarnessAbort("assert", msg);
}

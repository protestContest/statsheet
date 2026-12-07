#pragma once
#include "kit.h"

/*
The engine test harness. Each test runs in its own process, forked from a
booted engine, so a crash or a failed assert ends only that test. Dialogs
the engine opens are answered from a queue of scripted answers; every
prompt and alert is recorded in a transcript tests can check.

  TEST(name) { ... }                      a test
  KNOWN_FAIL(name, "bug", "expect") { ... }
      a test of a known bug (BUGS.md): it passes while it fails with a
      message containing `expect`, fails if it fails any other way, and is
      reported as FIXED once it stops failing (then make it a TEST)
*/

typedef void (*TestFn)(void);
void RegisterTest(char *name, TestFn fn, char *knownBug, char *expect);

#define TEST(name) \
  static void test_##name(void); \
  __attribute__((constructor)) static void register_##name(void) \
  { RegisterTest(#name, test_##name, 0, 0); } \
  static void test_##name(void)

#define KNOWN_FAIL(name, bug, expect) \
  static void test_##name(void); \
  __attribute__((constructor)) static void register_##name(void) \
  { RegisterTest(#name, test_##name, bug, expect); } \
  static void test_##name(void)

// checks: a failure ends the test with the message
void Fail(char *file, u32 line, char *fmt, ...);
#define CHECK(cond) \
  do { if (!(cond)) Fail(__FILE__, __LINE__, "%s", #cond); } while (0)
#define CHECK_EQ(a, b) \
  do { i32 a_ = (i32)(a), b_ = (i32)(b); \
    if (a_ != b_) Fail(__FILE__, __LINE__, "%s == %d, expected %d", #a, a_, b_); \
  } while (0)

// Scripted answers, consumed in order by the dialogs:
//   RunConfirm: nonzero = yes; RunButtons: the button's index (-1 = [B]); RunMenu: the item index (-1 = cancel);
//   RunNumberPrompt: the number; RunMultiChoose: a bitmask of checked rows
//   (-1 = cancel); RunKeyboard: ignored (the text is "Test");
//   RunAbilityBumps: one answer per ability, its points (-1 first = cancel);
//   a checklist: the row to select (-1 = [B]), Done by default.
void Answer(i32 value);
void LoadTestCard(char *name);  // test/cards/<name>.txt, as a scan
// With no answer queued, a dialog fails the test (strict, the default) or
// takes its safe default (lenient: no, cancel, the initial number).
void Lenient(bool on);
// lenient, with a player's plausible picks instead of the safe defaults
void AutoPlay(bool on);
// the transcript: every prompt and alert, one per line
bool Transcript(char *substring);  // true when any line contains it
u32 TranscriptCount(char *substring);  // how many lines contain it
void PrintTranscript(void);

// the harness's own hooks for the platform layer
void HarnessLog(char *kind, char *msg);
// the last roll the harness answered (valid while it's open)
extern struct Roll *lastRoll;
// the next roll's dice all land on value instead of a random one
void RollAs(i32 value);
void HarnessAbort(char *kind, char *msg);

// Isolated runs: fn(arg) in a child process of the current one. Returns 0
// when it returned normally, else the failure message (static, overwritten
// by the next call).
char *Isolated(void (*fn)(void *), void *arg);

// engine helpers
i32 StatOf(char *name);  // a stat's effective value
i32 ProfOf(char *kind, char *name);     // kind name ^Prof
void GiveProf(char *kind, char *name);  // one proficiency grant (kind name 1 ^GainProf)
// runs statlang as card code would; returns the top of the stack (0 if empty)
i32 EvalCode(char *code);
void EraseSaveMemory(void);

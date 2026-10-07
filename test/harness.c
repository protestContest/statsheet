#include "harness.h"
#include "ui.h"
#include "view.h"
#include "views.h"
#include "sprite.h"
#include "traps.h"
#include "stats.h"
#include "card.h"
#include "instance.h"
#include "spells.h"
#include "effect.h"
#include "feature.h"
#include "item.h"
#include "save.h"
#include "calc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>

/* Registry */

typedef struct {
  char *name;
  TestFn fn;
  char *knownBug;
  char *expect;
} Test;

static Test tests[512];
static u32 numTests = 0;

void RegisterTest(char *name, TestFn fn, char *knownBug, char *expect)
{
  if (numTests < ArrayCount(tests)) {
    tests[numTests++] = (Test){name, fn, knownBug, expect};
  }
}

/* Results: a child reports its failure message through a pipe */

static int resultFd = -1;
static bool verbose = false;

static void Report(char *msg)
{
  if (resultFd >= 0) {
    ssize_t n = write(resultFd, msg, strlen(msg));
    (void)n;
  }
}

void Fail(char *file, u32 line, char *fmt, ...)
{
  char msg[600];
  int n = snprintf(msg, sizeof msg, "%s:%u: ", file, line);
  va_list args;
  va_start(args, fmt);
  vsnprintf(msg + n, sizeof msg - n, fmt, args);
  va_end(args);
  if (verbose) PrintTranscript();
  Report(msg);
  _exit(1);
}

void HarnessAbort(char *kind, char *msg)
{
  char buf[600];
  snprintf(buf, sizeof buf, "%s: %s", kind, msg);
  if (verbose) PrintTranscript();
  Report(buf);
  _exit(2);
}

// runs fn(arg) in a child; 0 on success, else the message
char *Isolated(void (*fn)(void *), void *arg)
{
  static char msg[600];
  int fds[2];
  if (pipe(fds) != 0) return "harness: pipe failed";
  fflush(stdout);
  fflush(stderr);
  pid_t pid = fork();
  if (pid == 0) {
    close(fds[0]);
    resultFd = fds[1];
    alarm(20);
    fn(arg);
    _exit(0);
  }
  close(fds[1]);
  ssize_t len = 0, n;
  while ((n = read(fds[0], msg + len, sizeof msg - 1 - len)) > 0) len += n;
  msg[len] = 0;
  close(fds[0]);
  int status;
  waitpid(pid, &status, 0);
  if (WIFEXITED(status) && WEXITSTATUS(status) == 0) return 0;
  if (WIFSIGNALED(status)) {
    int sig = WTERMSIG(status);
    snprintf(msg, sizeof msg, "%s", sig == SIGALRM ? "timed out (an input loop?)"
        : sig == SIGSEGV ? "crashed (segfault)" : strsignal(sig));
  }
  if (!msg[0]) snprintf(msg, sizeof msg, "failed");
  return msg;
}

/* Transcript */

static char *transcript[256];
static u32 transcriptLen = 0;

void HarnessLog(char *kind, char *msg)
{
  char line[400];
  snprintf(line, sizeof line, "%s: %s", kind, msg ? msg : "");
  for (char *c = line; *c; c++) if (*c == '\n') *c = ' ';
  if (transcriptLen < ArrayCount(transcript)) {
    transcript[transcriptLen++] = strdup(line);
  }
}

bool Transcript(char *substring)
{
  for (u32 i = 0; i < transcriptLen; i++) {
    if (strstr(transcript[i], substring)) return true;
  }
  return false;
}

void PrintTranscript(void)
{
  for (u32 i = 0; i < transcriptLen; i++) {
    fprintf(stderr, "    | %s\n", transcript[i]);
  }
}

/* Scripted answers */

static i32 answers[256];
static u32 numAnswers = 0, nextAnswer = 0;
static bool lenient = false;

void Answer(i32 value)
{
  if (numAnswers < ArrayCount(answers)) answers[numAnswers++] = value;
}

void Lenient(bool on) { lenient = on; }

// the next scripted answer, or the default when lenient
static i32 NextAnswer(char *prompt, i32 fallback)
{
  if (nextAnswer < numAnswers) return answers[nextAnswer++];
  if (lenient) return fallback;
  Fail(__FILE__, __LINE__, "unscripted prompt: %s", prompt);
  return fallback;
}

/* The dialogs, answered from the script (ld --wrap) */

bool __wrap_RunConfirm(char *text, char *yesLabel, char *noLabel)
{
  HarnessLog("confirm", text);
  return NextAnswer(text, 0) != 0;
}

i32 __wrap_RunNumberPrompt(char *title, i32 initial, i32 min, i32 max)
{
  HarnessLog("number", title);
  i32 n = NextAnswer(title, initial);
  return n < min ? min : n > max ? max : n;
}

bool __wrap_RunKeyboard(char *title, char *text, u32 maxLen)
{
  HarnessLog("keyboard", title);
  NextAnswer(title, 0);
  strncpy(text, "Test", maxLen);
  text[maxLen] = 0;
  return true;
}

bool __wrap_RunMultiChoose(char *title, char *noun, char **labels, u32 num,
    u32 cap, bool *checked, bool *disabled)
{
  HarnessLog("choose", title);
  i32 mask = NextAnswer(title, -1);
  if (mask == -1) return false;
  for (u32 i = 0; i < num && i < 32; i++) checked[i] = (mask >> i) & 1;
  return true;
}

void __wrap_Alert(char *text)
{
  HarnessLog("alert", text);
}

// A view the engine runs modally. Menus are answered from the script (their
// type is recognized by draw function); any other view is dismissed at once.
static ViewDrawFn menuDraw = 0;
static ViewDrawFn checklistDraw = 0;

// a checklist runs the answered rows until one closes it; the default answer
// is its last row (Done)
static void AnswerChecklist(Checklist *cl)
{
  for (u32 guard = 0; guard < 64; guard++) {
    char prompt[300];
    int n = snprintf(prompt, sizeof prompt, "%s:", cl->title ? cl->title : "checklist");
    for (u32 i = 0; i < cl->numItems && n < (int)sizeof prompt - 1; i++) {
      n += snprintf(prompt + n, sizeof prompt - n, " [%s%s]",
          cl->done[i] ? "x " : "", cl->items[i].label ? cl->items[i].label : "");
    }
    HarnessLog("checklist", prompt);
    i32 idx = NextAnswer(prompt, (i32)cl->numItems - 1);
    if (idx < 0 || (u32)idx >= cl->numItems) return;  // dismissed with [B]
    cl->run((u32)idx);
    if (cl->close) return;
  }
  Fail(__FILE__, __LINE__, "a checklist never closed");
}

void __wrap_Run(View *view)
{
  if (view->draw && view->draw == menuDraw) {
    Menu *menu = (Menu*)view;
    char prompt[300];
    int n = snprintf(prompt, sizeof prompt, "%s:", menu->title ? menu->title : "menu");
    for (u32 i = 0; i < menu->numItems && n < (int)sizeof prompt - 1; i++) {
      n += snprintf(prompt + n, sizeof prompt - n, " [%s]",
          menu->items[i].label ? menu->items[i].label : "");
    }
    HarnessLog("menu", prompt);
    i32 idx = NextAnswer(prompt, menu->numItems ? 0 : -1);
    if (idx >= 0 && (u32)idx < menu->numItems && !menu->items[idx].disabled) {
      menu->selected = (u32)idx;
      menu->chosen = true;
      if (menu->items[idx].handler) menu->items[idx].handler();
    } else {
      menu->chosen = false;
    }
    return;
  }
  if (view->draw && view->draw == checklistDraw) {
    AnswerChecklist((Checklist*)view);
    return;
  }
  HarnessLog("view", "dismissed");
}

/* Engine helpers */

i32 StatOf(char *name)
{
  Stat *s = GetStat(name);
  if (!s) Fail(__FILE__, __LINE__, "no stat %s", name);
  return StatEffective(s);
}

i32 EvalCode(char *code)
{
  CalcState state;
  InitCalcState(&state);
  state.pc = (u8*)code;
  Eval(&state);
  i32 top = state.top ? state.stack[state.top - 1] : 0;
  FreeContext(&state);
  return top;
}

/* Boot and run */

static void Boot(void)
{
  EraseSaveMemory();
  InitKit();
  InitUI();
  InitSpritesheet("sprites.tga");
  InitTraps();
  InitStats();
  InitCards();
  InitInstances();
  InitSpells();
  InitEffects();
  InitFeatures();
  InitItems();
  InitSaves();
  ReserveStrings(512);

  Menu probe;
  MenuItem item = {"probe", 0, 0, false, false};
  InitMenu(&probe, &item, 1);
  menuDraw = probe.asView.draw;
  Checklist cprobe;
  bool cdone[1];
  InitChecklist(&cprobe, "probe", &item, cdone, 1, nil);
  checklistDraw = cprobe.asView.draw;
}

static void RunTest(void *arg)
{
  alarm(600);  // a test may loop over every card, each with its own limit
  ((Test*)arg)->fn();
}

static bool Selected(Test *t, int argc, char **argv)
{
  if (argc < 2) return true;
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], t->name) == 0) return true;
  }
  return false;
}

int main(int argc, char **argv)
{
  setvbuf(stdout, 0, _IONBF, 0);
  char *v = getenv("VERBOSE");
  if (v && *v) verbose = true;
  Boot();

  u32 passed = 0, failed = 0, known = 0, fixed = 0;
  for (u32 i = 0; i < numTests; i++) {
    Test *t = &tests[i];
    if (!Selected(t, argc, argv)) continue;
    char *msg = Isolated(RunTest, t);
    if (t->knownBug) {
      if (msg && !strstr(msg, t->expect)) {
        failed++;
        printf("  FAIL   %s (known: %s)\n         failed differently: %s\n",
            t->name, t->knownBug, msg);
      } else if (msg) {
        known++;
        if (verbose) printf("  known  %s: %s\n", t->name, msg);
      } else {
        fixed++;
        printf("  FIXED  %s (%s): make it a TEST\n", t->name, t->knownBug);
      }
    } else if (msg) {
      failed++;
      printf("  FAIL   %s\n         %s\n", t->name, msg);
    } else {
      passed++;
      if (verbose) printf("  pass   %s\n", t->name);
    }
  }
  printf("%u passed, %u failed, %u known failing, %u fixed\n",
      passed, failed, known, fixed);
  return failed || fixed ? 1 : 0;
}

#include "harness.h"
#include "roll.h"
#include "ui.h"
#include "view.h"
#include "views.h"
#include "sprite.h"
#include "traps.h"
#include "stats.h"
#include "card.h"
#include "instance.h"
#include "damage.h"
#include "prof.h"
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
  } else {
    fprintf(stderr, "harness: %s\n", msg);  // outside a test: setup failed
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
  char line[2100];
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

u32 TranscriptCount(char *substring)
{
  u32 n = 0;
  for (u32 i = 0; i < transcriptLen; i++) n += strstr(transcript[i], substring) != 0;
  return n;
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
static bool autoPlay = false;

// a test card packed by make test (build/test/tag-<name>.bin), committed as a
// scan so the engine knows it
void LoadTestCard(char *name)
{
  char path[96];
  snprintf(path, sizeof path, "build/test/tag-%s.bin", name);
  FILE *f = fopen(path, "rb");
  if (!f) Fail(__FILE__, __LINE__, "no %s", path);
  static u8 payload[4096];
  u32 len = (u32)fread(payload, 1, sizeof payload, f);
  fclose(f);
  u8 *wrapped = Alloc(len + 4);
  *(u32*)wrapped = len << 8;
  Copy(payload, wrapped + 4, len);
  CardPreview p = PreviewCardPayload(wrapped, len + 4);
  CommitPreview(&p);
}

void Answer(i32 value)
{
  if (numAnswers < ArrayCount(answers)) answers[numAnswers++] = value;
}

void Lenient(bool on) { lenient = on; }

// a player's plausible answers in place of the lenient defaults: yes, the
// first enabled item, the first rows up to the cap, points on the first
// abilities, and every checklist row in order before Done
void AutoPlay(bool on) { autoPlay = lenient = on; }

static bool Scripted(void) { return nextAnswer < numAnswers; }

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
  return NextAnswer(text, autoPlay) != 0;
}

// the button's index (-1 = [B]); the last one, unscripted
i32 __wrap_RunButtons(char *text, char **labels, u32 num, u32 start)
{
  char prompt[512];
  int n = snprintf(prompt, sizeof prompt, "%s", text);
  for (u32 i = 0; i < num && n < (int)sizeof prompt - 1; i++) {
    n += snprintf(prompt + n, sizeof prompt - n, " [%s]", labels[i]);
  }
  HarnessLog("buttons", prompt);
  return NextAnswer(prompt, autoPlay ? (i32)start : (i32)num - 1);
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
  if (autoPlay && !Scripted()) {
    u32 on = 0;
    for (u32 i = 0; i < num; i++) on += checked[i];
    for (u32 i = 0; i < num && on < (cap ? cap : 1); i++) {
      if (checked[i] || (disabled && disabled[i])) continue;
      checked[i] = true;
      on++;
    }
    return true;
  }
  i32 mask = NextAnswer(title, -1);
  if (mask == -1) return false;
  for (u32 i = 0; i < num && i < 32; i++) {
    if (disabled && disabled[i]) continue;  // dimmed: can't be toggled
    checked[i] = (mask >> i) & 1;
  }
  return true;
}

// one answer per ability: the points it gets (-1 first = cancel)
bool __wrap_RunAbilityBumps(u32 *abilities, i16 *lo, i16 *start, u32 n, i16 points,
    i16 perAbility, i16 cap, i16 *out)
{
  HarnessLog("bumps", "Ability Scores");
  if (autoPlay && !Scripted()) {
    i16 left = points;
    for (u32 i = 0; i < n; i++) {
      i16 give = Min(left, perAbility ? perAbility : left);
      if (cap) give = Min(give, (i16)Max(0, cap - start[i]));
      out[i] = give;
      left -= give;
    }
    return true;
  }
  for (u32 i = 0; i < n; i++) {
    i32 v = NextAnswer(GetString(abilities[i]), i ? 0 : -1);
    if (v < 0) return false;
    out[i] = (i16)v;
  }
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
static void AutoChecklist(Checklist *cl)
{
  // each (row, label) runs once; then Done
  static char tried[400][48];
  u32 numTried = 0;

  for (u32 guard = 0; guard < 400; guard++) {
    i32 idx = (i32)cl->numItems - 1;
    for (u32 i = 0; i + 1 < cl->numItems; i++) {
      if (cl->done[i]) continue;
      char key[48];
      snprintf(key, sizeof key, "%u %s", i, cl->items[i].label ? cl->items[i].label : "");
      bool seen = false;
      for (u32 k = 0; k < numTried && !seen; k++) seen = !strcmp(tried[k], key);
      if (seen) continue;
      if (numTried < ArrayCount(tried)) strcpy(tried[numTried++], key);
      idx = (i32)i;
      break;
    }
    HarnessLog("checklist", cl->items[idx].label ? cl->items[idx].label : "?");
    cl->run((u32)idx);
    if (cl->close || idx == (i32)cl->numItems - 1) return;
  }
}

static void AnswerChecklist(Checklist *cl)
{
  if (autoPlay && !Scripted()) { AutoChecklist(cl); return; }
  for (u32 guard = 0; guard < 64; guard++) {
    char prompt[2048];
    int n = snprintf(prompt, sizeof prompt, "%s:", cl->title ? cl->title : "checklist");
    for (u32 i = 0; i < cl->numItems && n < (int)sizeof prompt - 1; i++) {
      n += snprintf(prompt + n, sizeof prompt - n, " [%s%s%s%s]",
          cl->done[i] ? "x " : "", cl->items[i].label ? cl->items[i].label : "",
          cl->items[i].detail ? " | " : "", cl->items[i].detail ? cl->items[i].detail : "");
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
    char prompt[2048];
    int n = snprintf(prompt, sizeof prompt, "%s:", menu->title ? menu->title : "menu");
    for (u32 i = 0; i < menu->numItems && n < (int)sizeof prompt - 1; i++) {
      n += snprintf(prompt + n, sizeof prompt - n, " [%s]",
          menu->items[i].label ? menu->items[i].label : "");
    }
    HarnessLog("menu", prompt);
    i32 first = -1;
    for (u32 i = 0; i < menu->numItems && first < 0; i++) {
      if (!menu->items[i].disabled) first = (i32)i;
    }
    i32 idx = NextAnswer(prompt, autoPlay ? first : menu->numItems ? 0 : -1);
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

/*
The roll dialog, answered: each prompt lists the offers, then the primary
buttons — Roll while a die is unrolled, else the verdicts (Fail/Pass,
Miss/Hit) or OK. The default answer is Roll, then the suggested verdict;
-1 is [B]. Every state of the roll goes to the transcript:
"roll <title>: <groups> | <dice> | <flags>".
*/
static void LogRoll(Roll *roll)
{
  char line[300];
  int n = snprintf(line, sizeof line, "%s:", roll->title ? roll->title : "Roll");
  for (u32 i = 0; i < VecCount(roll->groups) && n < (int)sizeof line - 1; i++) {
    RollGroup *g = &roll->groups[i];
    if (g->num) n += snprintf(line + n, sizeof line - n, " %dd%d", g->num, g->die);
    if (g->num && g->mod) n += snprintf(line + n, sizeof line - n, "%+d", g->mod);
    if (!g->num) n += snprintf(line + n, sizeof line - n, " %+d", g->mod);
  }
  n += snprintf(line + n, sizeof line - n, " |");
  for (u32 i = 0; i < VecCount(roll->dice) && n < (int)sizeof line - 1; i++) {
    n += snprintf(line + n, sizeof line - n, " %d", (int)roll->dice[i].value);
  }
  n += snprintf(line + n, sizeof line - n, " |%s%s%s", roll->flags & ROLL_ADV ? " Adv" : "",
      roll->flags & ROLL_DISADV ? " Disadv" : "", roll->flags & ROLL_CRIT ? " Crit" : "");
  if (roll->dc) n += snprintf(line + n, sizeof line - n, " DC %d", (int)roll->dc);
  if (roll->info && n < (int)sizeof line - 1) snprintf(line + n, sizeof line - n, " info \"%s\"", roll->info);
  HarnessLog("roll", line);
}

Roll *lastRoll;  // the last roll the harness answered, for tests to read

static i32 rollAs;

void RollAs(i32 value)
{
  rollAs = value;
}

void __wrap_RunRollDialog(Roll *roll)
{
  for (u32 guard = 0; guard < 64; guard++) {
    lastRoll = roll;
    CollectRollOffers(roll);
    LogRoll(roll);
    bool rolled = AllRolled(roll) && VecCount(roll->dice);
    u32 offers = VecCount(roll->offers);
    char prompt[2048];
    int n = snprintf(prompt, sizeof prompt, "%s buttons:", roll->title ? roll->title : "Roll");
    for (u32 i = 0; i < offers && n < (int)sizeof prompt - 1; i++) {
      n += snprintf(prompt + n, sizeof prompt - n, " [%s]", GetString(roll->offers[i].label));
    }
    i32 suggest;
    RollTotal(roll, &suggest);
    bool verdicts = rolled && roll->judge != JUDGE_NONE;
    char *a = !rolled ? "Roll" : verdicts ? (roll->judge == JUDGE_HIT ? "Miss" : "Fail") : "OK";
    char *b = verdicts ? (roll->judge == JUDGE_HIT ? "Hit" : "Pass") : nil;
    n += snprintf(prompt + n, sizeof prompt - n, " [%s]%s%s%s", a, b ? " [" : "", b ? b : "", b ? "]" : "");
    HarnessLog("roll buttons", prompt);
    i32 fallback = (i32)offers + (verdicts && suggest >= 1 ? 1 : 0);
    i32 pick = NextAnswer(prompt, fallback);
    if (pick < 0) { roll->dismissed = true; return; }
    if ((u32)pick < offers) {
      RollOffer offer = roll->offers[pick];
      RunRollOffer(roll, &offer);
      if (roll->ended) return;
      continue;
    }
    if (!rolled) {
      for (u32 i = 0; rollAs && i < VecCount(roll->dice); i++) {
        if (!roll->dice[i].value) roll->dice[i].value = rollAs;
      }
      rollAs = 0;
      RollDiceNow(roll);
      if (roll->ended) return;  // roll.after's ^EndRoll
      continue;
    }
    roll->verdict = !verdicts ? -1 : (u32)pick == offers ? 0
                  : roll->judge == JUDGE_HIT && suggest == 2 ? 2 : 1;
    roll->ended = true;
    LogRoll(roll);
    return;
  }
  Fail(__FILE__, __LINE__, "a roll never closed");
}

/* Engine helpers */

i32 StatOf(char *name)
{
  Stat *s = GetStat(name);
  if (!s) Fail(__FILE__, __LINE__, "no stat %s", name);
  return StatEffective(s);
}

static u32 ProfKindHash(char *kind) { return (u32)ProfKindOf(HashStr(kind)); }

i32 ProfOf(char *kind, char *name)
{
  return ProfTier(ProfKindHash(kind), InternString(name, StrLen(name)));
}

void GiveProf(char *kind, char *name)
{
  GainProf(ProfKindHash(kind), InternString(name, StrLen(name)), 1, 1);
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

/*
The fixture every test starts from: a level-6 wizard's numbers (the ROM's
stats start at no character: Level 0, scores 10).
*/
static void Fixture(void)
{
  static const struct { char *stat; i32 value; } fixture[] = {
    {"Level", 6}, {"STRBase", 9}, {"DEXBase", 12}, {"CONBase", 14}, {"INTBase", 18},
    {"WISBase", 14}, {"Gold", 25},
  };
  for (u32 i = 0; i < ArrayCount(fixture); i++) UpdateStat(GetStat(fixture[i].stat), fixture[i].value);
  GiveProf("Skill", "Arcana");
  GiveProf("Skill", "History");
  GiveProf("Skill", "Investigation");
}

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
  InitDamage();
  InitSaves();
  FreezeStrings(256);
  Fixture();

  Menu probe;
  MenuItem item = {.label = "probe"};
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

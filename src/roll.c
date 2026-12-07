#include "roll.h"
#include "context.h"
#include "damage.h"
#include "gear.h"
#include "kit.h"
#include "hooks.h"
#include "instance.h"
#include "stats.h"
#include "traps.h"
#include "ui.h"
#include "views.h"

#define maxRollDepth 4   // nested rolls past this are refused (a card bug)
#define maxDice      40  // per group, after crit doubling

static Roll *top = nil;  // the innermost open roll
static u32 depth = 0;
static bool seeded = false;

#define Pop(state) ((state)->stack[--(state)->top])
#define Push(state, v) do { Assert((state)->top < ArrayCount((state)->stack)); \
  (state)->stack[(state)->top++] = (v); } while (0)

// the innermost open roll the verbs change: nil, with an alert, when none
// is open or it's closing (roll.verdict)
static Roll *Innermost(void)
{
  if (!top || top->closing) {
    Alert("No roll is open");
    return nil;
  }
  return top;
}

/*
ability dc ^SaveNote: the next damage roll is for the target's save. Its info
line asks for it, and the cards' save.actions join its offers. It lapses with
the flow that asked (its frame).
*/
static char *saveNote;
static Frame *saveNoteFrame;

static char *SaveText(char *prefix, u32 ability, i32 dc)
{
  char buf[96];
  char *end = buf + sizeof buf - 1;
  char *c = StrAppend(buf, end, prefix);
  c = StrAppend(StrAppend(c, end, GetString(ability)), end, " save, DC ");
  c = NumToString(dc, c);
  return GetString(InternString(buf, (u32)(c - buf)));
}

void TrapSaveNote(CalcState *state)
{
  Assert(state->top >= 2);
  i32 dc = Pop(state);
  saveNote = SaveText("Target: ", (u32)Pop(state), dc);
  saveNoteFrame = CurrentFrame();
}

void DropSaveNote(Frame *frame)
{
  if (saveNoteFrame == frame) saveNote = nil;
}

static void TakeSaveNote(Roll *roll)
{
  if (!saveNote) return;
  Frame *f = CurrentFrame();
  while (f && f != saveNoteFrame) f = f->parent;
  if (f == saveNoteFrame) {
    roll->info = saveNote;
    roll->targetSave = true;
  }
  saveNote = nil;
}

Roll *OpenRoll(u32 kind, char *title)
{
  if (depth >= maxRollDepth) {
    Alert("Too many rolls inside each other");
    return nil;
  }
  NotePrompt();  // a roll is a question too (a damage change's own)
  Roll *roll = Alloc(sizeof(Roll));
  *roll = (Roll){0};
  roll->below = top;
  roll->kind = kind;
  roll->title = title;
  roll->verdict = -1;
  roll->test = kind == HashStr("Check") || kind == HashStr("Save")
            || kind == HashStr("Attack") || kind == HashStr("DeathSave");
  if (kind == HashStr("Damage")) TakeSaveNote(roll);
  roll->frame = OpenFrame(true);
  SetField(roll->frame, HashStr("Kind"), (i32)kind);
  SetField(roll->frame, HashStr("Source"), (i32)CurrentSourceId());
  top = roll;
  depth++;
  return roll;
}

void CloseRoll(Roll *roll)
{
  Assert(roll == top);
  top = roll->below;
  depth--;
  CloseFrame(roll->frame);
  FreeVec(roll->groups);
  FreeVec(roll->dice);
  FreeVec(roll->offers);
  FreeVec(roll->flagBits);
  FreeVec(roll->flagCards);
  Free(roll);
}

void SetRollField(Roll *roll, char *key, i32 value)
{
  SetField(roll->frame, HashStr(key), value);
  if (StrEq(key, "DC")) roll->dc = value;
}

void SetRollFlag(Roll *roll, u32 bit, u32 card)
{
  roll->flags |= bit;
  for (u32 i = 0; i < VecCount(roll->flagBits); i++) {
    if (roll->flagBits[i] == bit && roll->flagCards[i] == card) return;
  }
  if (!card) return;
  VecPush(roll->flagBits, bit);
  VecPush(roll->flagCards, card);
}

static void AddGroupFrom(Roll *roll, i16 num, i16 die, i16 mod, u32 type,
    u32 source, u32 sourceCard)
{
  RollGroup g;
  g.num = (i16)Max(-maxDice, Min(maxDice, num));
  g.die = die;
  g.mod = (i16)Max(-99, Min(99, mod));
  g.uid = roll->nextUid++;
  g.type = type;
  g.source = source;
  g.sourceCard = sourceCard;
  VecPush(roll->groups, g);
}

// a group the roll's caller adds: its source is the running instance (or
// the spell card mid-cast)
void AddRollGroup(Roll *roll, i16 num, i16 die, i16 mod, u32 type)
{
  AddGroupFrom(roll, num, die, mod, type, CurrentSourceId(),
      EntityCardId(CurrentEntity()));
}

RollGroup *GroupByUid(Roll *roll, u16 uid)
{
  for (u32 i = 0; i < VecCount(roll->groups); i++) {
    if (roll->groups[i].uid == uid) return &roll->groups[i];
  }
  return nil;
}

// a test with exactly one of Advantage and Disadvantage rolls a second d20
static bool TwoTestDice(Roll *roll)
{
  u32 mode = roll->flags & (ROLL_ADV | ROLL_DISADV);
  return roll->test && (mode == ROLL_ADV || mode == ROLL_DISADV)
      && VecCount(roll->groups) && roll->groups[0].num == 1 && roll->groups[0].die == 20;
}

static i16 GroupDice(Roll *roll, u32 g)
{
  RollGroup *group = &roll->groups[g];
  i16 n = (i16)Abs(group->num);
  if (!roll->test && (roll->flags & ROLL_CRIT)) n *= 2;  // crit doubles every die
  if (g == 0 && TwoTestDice(roll)) n = 2;
  return Min(n, maxDice);
}

/*
The dice derive from the groups and flags. Editing reconciles: a die that
still exists at the same size (same group, same ordinal) keeps its value
and fresh bit; new dice are unrolled; the rest are dropped.
*/
void ReconcileDice(Roll *roll)
{
  RollDie *old = roll->dice;
  roll->dice = 0;
  for (u32 g = 0; g < VecCount(roll->groups); g++) {
    RollGroup *group = &roll->groups[g];
    i16 n = GroupDice(roll, g);
    for (i16 k = 0; k < n; k++) {
      RollDie die = {0, group->die, group->uid, (u8)k, false, false};
      die.test = roll->test && g == 0 && group->die == 20;
      for (u32 i = 0; i < VecCount(old); i++) {
        if (old[i].group == group->uid && old[i].ordinal == k && old[i].size == group->die) {
          die.value = old[i].value;
          die.fresh = old[i].fresh;
        }
      }
      VecPush(roll->dice, die);
    }
  }
  FreeVec(old);
}

bool AllRolled(Roll *roll)
{
  for (u32 i = 0; i < VecCount(roll->dice); i++) {
    if (!roll->dice[i].value) return false;
  }
  return true;
}

i32 KeptTestDie(Roll *roll)
{
  i32 first = -1, second = -1;
  for (u32 i = 0; i < VecCount(roll->dice); i++) {
    if (!roll->dice[i].test) continue;
    if (first < 0) first = (i32)i; else second = (i32)i;
  }
  if (second < 0) return first;
  i32 a = roll->dice[first].value, b = roll->dice[second].value;
  bool keepFirst = (roll->flags & ROLL_ADV) ? a >= b : a <= b;
  return keepFirst ? first : second;
}

static i32 Sign(Roll *roll, RollDie *die)
{
  RollGroup *g = GroupByUid(roll, die->group);
  return g && g->num < 0 ? -1 : 1;
}

/*
The interpretation: a test keeps one test d20 (the higher with Advantage,
the lower with Disadvantage) and adds every other die and modifier; a pool
sums its dice and modifiers. The suggestion is the verdict the dialog
pre-selects: total against the DC (10 when the app doesn't know it), or
for an attack a hit unless the kept
d20 is a 1 (2 when it's a 20).
*/
i32 RollTotal(Roll *roll, i32 *suggest)
{
  i32 kept = KeptTestDie(roll);
  i32 total = 0;
  for (u32 i = 0; i < VecCount(roll->dice); i++) {
    RollDie *die = &roll->dice[i];
    if (die->test && (i32)i != kept) continue;
    total += Sign(roll, die)*die->value;
  }
  for (u32 g = 0; g < VecCount(roll->groups); g++) total += roll->groups[g].mod;

  i32 nat = kept >= 0 ? roll->dice[kept].value : 0;
  *suggest = -1;  // no verdict: nothing to suggest
  if (roll->judge == JUDGE_DC) *suggest = total >= (roll->dc ? roll->dc : 10) ? 1 : 0;
  if (roll->judge == JUDGE_HIT) *suggest = nat == 1 ? 0 : nat == 20 ? 2 : 1;
  // a death save's natural 20 and 1 are the rule's (model.md "Death saves")
  if (roll->kind == HashStr("DeathSave") && (nat == 20 || nat == 1)) *suggest = nat == 20;
  return total;
}

// roll every unrolled die (marked fresh; the rest lose the bit), then the
// fix-ups. Not from inside roll.after: a fix-up rerolls privately.
void RollDiceNow(Roll *roll)
{
  if (roll->inAfter) return;
  if (!seeded) { SeedRandom(TickCount()); seeded = true; }
  for (u32 i = 0; i < VecCount(roll->dice); i++) {
    RollDie *die = &roll->dice[i];
    die->fresh = die->value == 0;
    if (die->fresh) die->value = 1 + (i32)(Random() % (u32)die->size);
  }
  roll->inAfter = true;
  FireHook("roll.after");
  roll->inAfter = false;
}

/*
roll.actions, save.actions: each callback answers a list of offers {label
action detail enabled}, possibly {}. Same-label offers collapse to one (the
first); the owner is the card that answered.
*/
static void GatherOffers(char *hook, RollOffer **offers)
{
  u32 hookId = HashStr(hook);
  HookSnap *snap = SnapshotHookVec(hookId);
  for (u32 n = 0; n < VecCount(snap); n++) {
    if (!HookStillLive(hookId, snap[n].code, snap[n].owner)) continue;
    void *prev = SetCurrentEntity(snap[n].owner);
    CalcState st;
    InitCalcState(&st);
    st.pc = snap[n].code;
    Eval(&st);
    Assert(st.top == 1 && st.auxTop == 0);
    i32 *list = GetList(&st, st.stack[0]);
    for (u32 i = 0; i < VecCount(list); i++) {
      i32 *rec = GetList(&st, list[i]);
      Assert(VecCount(rec) >= 2);
      RollOffer offer = {(u32)rec[0], (u8*)rec[1], VecCount(rec) >= 3 ? (u32)rec[2] : 0,
          VecCount(rec) >= 4 ? rec[3] != 0 : true, snap[n].owner, hookId, snap[n].code};
      bool dup = false;
      for (u32 k = 0; k < VecCount(*offers); k++) {
        if ((*offers)[k].label == offer.label) dup = true;
      }
      if (!dup) VecPush(*offers, offer);
    }
    st.top = 0;
    FreeContext(&st);
    SetCurrentEntity(prev);
  }
  FreeVec(snap);
}

void CollectRollOffers(Roll *roll)
{
  VecTrunc(roll->offers, 0);
  GatherOffers("roll.actions", &roll->offers);
  if (roll->targetSave) GatherOffers("save.actions", &roll->offers);
}

// an offer's action runs as its owner (still assigned, or it's stale)
void RunRollOffer(Roll *roll, RollOffer *offer)
{
  if (!HookStillLive(offer->hookId, offer->code, offer->owner)) return;
  void *prev = SetCurrentEntity(offer->owner);
  CalcState st;
  InitCalcState(&st);
  st.pc = offer->action;
  Eval(&st);
  Assert(st.top == 0 && st.auxTop == 0);
  FreeContext(&st);
  SetCurrentEntity(prev);
}

// a known DC shows in the info line ("Keep Concentration on Bless, DC 10")
static void ShowDC(Roll *roll)
{
  if (roll->judge != JUDGE_DC || !roll->dc || roll->kind == HashStr("DeathSave")) return;
  char buf[96];
  char *end = buf + sizeof buf - 1;
  char *c = buf;
  if (roll->info) c = StrAppend(StrAppend(c, end, roll->info), end, ", ");
  c = StrAppend(c, end, "DC ");
  c = NumToString(roll->dc, c);
  roll->info = GetString(InternString(buf, (u32)(c - buf)));
}

i32 RunRoll(Roll *roll)
{
  ReconcileDice(roll);
  // worn armor with the stealth property: Disadvantage on Stealth checks
  i32 skill;
  u32 armor;
  if (roll->kind == HashStr("Check") && ChainField(HashStr("Skill"), &skill)
      && (u32)skill == HashStr("Stealth") && (armor = WearingStealthyArmor())) {
    SetRollFlag(roll, ROLL_DISADV, armor);
  }
  ShowDC(roll);
  bool outer = BeginVeto();
  FireHook("roll.before");
  if (EndVeto(outer)) roll->dismissed = true;  // ^Prevent cancels the roll
  if (!roll->ended && !roll->dismissed) RunRollDialog(roll);
  if (roll->dismissed) return -1;
  // the verdict's rules (Circle of Power on a pass, Graze on a miss): in the
  // roll's context, once it's picked, whether by a button or ^EndRoll
  if (roll->judge != JUDGE_NONE && roll->ended && roll->verdict >= 0) {
    roll->closing = true;
    FireHook1("roll.verdict", roll->verdict);
  }
  i32 suggest;
  return RollTotal(roll, &suggest);
}

// verbs ------------------------------------------------------------------

// num die mod type ^AddDice: a group with Self as its source; its dice
// start unrolled
void TrapAddDice(CalcState *state)
{
  Assert(state->top >= 4);
  u32 type = (u32)Pop(state);
  i32 mod = Pop(state), die = Pop(state), num = Pop(state);
  Roll *roll = Innermost();
  if (!roll) return;
  AddRollGroup(roll, (i16)num, (i16)die, (i16)mod, type);
  ReconcileDice(roll);
}

static RollDie *DieAt(Roll *roll, i32 index)
{
  AssertMsg(index >= 0 && (u32)index < VecCount(roll->dice), "no such die");
  return &roll->dice[index];
}

// die value ^SetDie
void TrapSetDie(CalcState *state)
{
  Assert(state->top >= 2);
  i32 value = Pop(state), index = Pop(state);
  Roll *roll = Innermost();
  if (!roll) return;
  RollDie *die = DieAt(roll, index);
  die->value = Max(1, Min(die->size, value));
}

// die ^UnrollDie
void TrapUnrollDie(CalcState *state)
{
  Assert(state->top >= 1);
  i32 index = Pop(state);
  Roll *roll = Innermost();
  if (!roll) return;
  RollDie *die = DieAt(roll, index);
  die->value = 0;
  die->fresh = false;
}

static u32 FlagBit(u32 hash)
{
  if (hash == HashStr("Advantage")) return ROLL_ADV;
  if (hash == HashStr("Disadvantage")) return ROLL_DISADV;
  if (hash == HashStr("Crit")) return ROLL_CRIT;
  AssertMsg(false, "unknown roll flag");
  return 0;
}

// flag ^SetFlag: set-only, recording Self's card as a source ("Set by")
void TrapSetFlag(CalcState *state)
{
  Assert(state->top >= 1);
  u32 bit = FlagBit((u32)Pop(state));
  Roll *roll = Innermost();
  if (!roll) return;
  SetRollFlag(roll, bit, EntityCardId(CurrentEntity()));
  ReconcileDice(roll);
}

void TrapRollDice(CalcState *state)
{
  (void)state;
  Roll *roll = Innermost();
  if (roll) RollDiceNow(roll);
}

/*
text ^RollNote: a rule to read on the innermost roll, appended to its info
line after ", " like the DC; the same text twice shows once. From
roll.before: the dialog lays out the line as it opens.
*/
void TrapRollNote(CalcState *state)
{
  Assert(state->top >= 1);
  char *text = GetString((u32)Pop(state));
  Roll *roll = Innermost();
  if (!roll || !text || !*text) return;
  u32 n = StrLen(text);
  for (char *p = roll->info; p && *p; ) {
    char *e = p;
    while (*e && !(e[0] == ',' && e[1] == ' ')) e++;
    u32 i = 0;
    while (i < n && p + i < e && p[i] == text[i]) i++;
    if (i == n && p + n == e) return;
    p = *e ? e + 2 : e;
  }
  char buf[256];
  char *end = buf + sizeof buf - 1;
  char *c = buf;
  if (roll->info) c = StrAppend(StrAppend(c, end, roll->info), end, ", ");
  c = StrAppend(c, end, text);
  roll->info = GetString(InternString(buf, (u32)(c - buf)));
}

// verdict ^EndRoll: close the innermost roll with that verdict
void TrapEndRoll(CalcState *state)
{
  Assert(state->top >= 1);
  i32 verdict = Pop(state);
  Roll *roll = Innermost();
  if (!roll) return;
  roll->verdict = verdict;
  roll->ended = true;
}

// filter ^PickDie -- die: the player picks a rolled die (-1 cancelled).
// filter 0 offers every rolled die; a quote `die -- 0/1` dims the rest
void TrapPickDie(CalcState *state)
{
  Assert(state->top >= 1);
  i32 filter = Pop(state);
  Roll *roll = Innermost();
  if (!roll) { Push(state, -1); return; }
  u32 n = VecCount(roll->dice);
  bool *ok = Alloc((n ? n : 1)*sizeof(bool));
  for (u32 i = 0; i < n; i++) {
    ok[i] = roll->dice[i].value != 0;
    if (!ok[i] || !filter) continue;
    Push(state, (i32)i);
    CallQuote(state, (u8*)filter);
    Assert(state->top >= 1);
    ok[i] = Pop(state) != 0;
  }
  i32 die = RunDiePicker(roll, ok);
  Free(ok);
  Push(state, die);
}

// readers ----------------------------------------------------------------

static void PushDieList(CalcState *state, bool testOnly)
{
  i32 *list = 0;
  VecMakeRoom(list, 1);
  for (u32 i = 0; top && i < VecCount(top->dice); i++) {
    if (!testOnly || top->dice[i].test) VecPush(list, (i32)i);
  }
  Push(state, (i32)AddList(state, list));
}

void TrapDice(CalcState *state) { PushDieList(state, false); }
void TrapTestDice(CalcState *state) { PushDieList(state, true); }

// die field ^DieInfo -- value
void TrapDieInfo(CalcState *state)
{
  Assert(state->top >= 2);
  u32 field = (u32)Pop(state);
  i32 index = Pop(state);
  Roll *roll = top;
  if (!roll || index < 0 || (u32)index >= VecCount(roll->dice)) { Push(state, 0); return; }
  RollDie *die = DieAt(roll, index);
  i32 v = 0;
  if (field == HashStr("value")) v = die->value;
  else if (field == HashStr("size")) v = die->size;
  else if (field == HashStr("fresh")) v = die->fresh;
  else if (field == HashStr("test")) v = die->test;
  else if (field == HashStr("group") || field == HashStr("source") || field == HashStr("type")) {
    for (u32 g = 0; g < VecCount(roll->groups); g++) {
      if (roll->groups[g].uid != die->group) continue;
      v = field == HashStr("group") ? (i32)g : field == HashStr("source")
        ? (i32)roll->groups[g].source : (i32)roll->groups[g].type;
    }
  } else AssertMsg(false, "unknown die field");
  Push(state, v);
}

void TrapHasFlag(CalcState *state)
{
  Assert(state->top >= 1);
  u32 bit = FlagBit((u32)Pop(state));
  Push(state, top && (top->flags & bit) ? 1 : 0);
}

void TrapRollValue(CalcState *state)
{
  i32 suggest;
  Push(state, top ? RollTotal(top, &suggest) : 0);
}

// builders ---------------------------------------------------------------

static char *InfoText(u32 info) { return info ? GetString(info) : nil; }

static char *Interned(char *a, char *b)
{
  char buf[40];
  u32 n = 0;
  for (char *p = a; *p && n < 38; p++) buf[n++] = *p;
  for (char *p = b; *p && n < 38; p++) buf[n++] = *p;
  return GetString(InternString(buf, n));
}

static i32 Judged(Roll *roll)
{
  i32 value = RunRoll(roll);
  i32 verdict = roll->dismissed ? -1 : roll->judge == JUDGE_NONE ? value : roll->verdict;
  CloseRoll(roll);
  return verdict;
}

i32 SaveRoll(u32 ability, i32 dc, u32 info)
{
  char *ab = GetString(ability);
  Roll *roll = OpenRoll(HashStr("Save"), Interned(ab, " Save"));
  if (!roll) return -1;
  roll->info = InfoText(info);
  roll->judge = JUDGE_DC;  // every save ends Pass or Fail; a DC only suggests
  SetRollField(roll, "Ability", (i32)ability);
  if (dc) SetRollField(roll, "DC", dc);
  AddRollGroup(roll, 1, 20, (i16)StatValue(Interned("Save", ab)), 0);
  return Judged(roll);
}

/*
ability dc ^TargetSave -- result: a save another creature makes. The player
reports it, Pass or Fail, with the cards' save.actions beside (Portent
replaces the d20); an offer runs and the question stands.
*/
i32 TargetSave(u32 ability, i32 dc)
{
  char *card = EntityCardName(CurrentEntity());
  char text[96];
  char *end = text + sizeof text - 1;
  text[0] = 0;
  char *c = text;
  if (card) c = StrAppend(StrAppend(c, end, card), end, "\n");
  StrAppend(c, end, SaveText("Target: ", ability, dc));
  for (;;) {
    RollOffer *offers = 0;
    GatherOffers("save.actions", &offers);
    char *labels[8];
    u32 at[8], n = 0;
    for (u32 i = 0; i < VecCount(offers) && n < ArrayCount(labels) - 2; i++) {
      if (!offers[i].enabled) continue;
      at[n] = i;
      labels[n++] = GetString(offers[i].label);
    }
    labels[n] = "Fail";
    labels[n + 1] = "Pass";
    i32 pick = RunButtons(text, labels, n + 2, n);
    bool offered = pick >= 0 && (u32)pick < n;
    if (offered) RunRollOffer(nil, &offers[at[pick]]);
    FreeVec(offers);
    if (!offered) return pick < 0 ? -1 : pick - (i32)n;
  }
}

void TrapTargetSave(CalcState *state)
{
  Assert(state->top >= 2);
  i32 dc = Pop(state);
  u32 ability = (u32)Pop(state);
  Push(state, TargetSave(ability, dc));
}

// a death save: a d20 against DC 10 (riders read the tallies from the stats)
i32 DeathSaveRoll(i32 *nat)
{
  *nat = 0;
  Roll *roll = OpenRoll(HashStr("DeathSave"), "Death Save");
  if (!roll) return -1;
  roll->judge = JUDGE_DC;
  SetRollField(roll, "DC", 10);
  AddRollGroup(roll, 1, 20, (i16)StatValue("SaveBonus"), 0);  // a save: SaveBonus applies
  RunRoll(roll);
  i32 kept = KeptTestDie(roll);
  if (!roll->dismissed && kept >= 0) *nat = roll->dice[kept].value;
  i32 verdict = roll->dismissed ? -1 : roll->verdict;
  CloseRoll(roll);
  return verdict;
}

// the skills' abilities, in Skills[] order (stats.c)
static const char *skillAbility[NUM_SKILLS] = {
  "DEX", "WIS", "INT", "STR", "CHA", "INT", "WIS", "CHA", "INT",
  "WIS", "INT", "WIS", "CHA", "CHA", "INT", "DEX", "DEX", "WIS",
};
static const char *abilities[] = {"STR", "DEX", "CON", "INT", "WIS", "CHA"};

/*
A check: a skill (its stat name, "SleightOfHand"), "Initiative", or an
ability ("STR", a plain ability check: the modifier alone).
*/
i32 CheckRoll(u32 skill, i32 dc, u32 info)
{
  char *title = nil, *stat = nil;
  u32 ability = 0;
  for (u32 i = 0; i < NUM_SKILLS; i++) {
    if (HashStr(Skills[i].stat) != skill) continue;
    title = Skills[i].label;
    stat = Skills[i].stat;
    ability = HashStr((char*)skillAbility[i]);
  }
  for (u32 i = 0; i < ArrayCount(abilities); i++) {
    if (HashStr((char*)abilities[i]) != skill) continue;
    title = Interned((char*)abilities[i], " Check");
    stat = Interned("Mod", (char*)abilities[i]);
    ability = skill;
    skill = 0;  // a plain check has no skill
  }
  if (skill == HashStr("Initiative")) {
    title = "Initiative";
    stat = "Initiative";
    ability = HashStr("DEX");
  }
  AssertMsg(title, "unknown check");
  Roll *roll = OpenRoll(HashStr("Check"), title);
  if (!roll) return -1;
  roll->info = InfoText(info);
  // every check ends Pass or Fail; initiative ends OK
  roll->judge = skill == HashStr("Initiative") ? JUDGE_NONE : JUDGE_DC;
  // the Skill field is the skill's name ("Sleight of Hand")
  SetRollField(roll, "Skill", skill ? (i32)HashStr(title) : 0);
  SetRollField(roll, "Ability", (i32)ability);
  if (dc) SetRollField(roll, "DC", dc);
  AddRollGroup(roll, 1, 20, (i16)StatValue(stat), 0);
  return Judged(roll);
}

// a tool check (model.md "Tool checks"): its Skill is the tool's name
i32 ToolRoll(char *title, u32 tool, u32 ability, i16 mod, i32 dc, char *info)
{
  Roll *roll = OpenRoll(HashStr("Check"), title);
  if (!roll) return -1;
  roll->info = info;
  roll->judge = JUDGE_DC;
  SetRollField(roll, "Skill", (i32)tool);
  SetRollField(roll, "Ability", (i32)ability);
  if (dc) SetRollField(roll, "DC", dc);
  AddRollGroup(roll, 1, 20, mod, 0);
  return Judged(roll);
}

static i32 Pooled(Roll *roll)
{
  i32 value = RunRoll(roll);
  CloseRoll(roll);
  return value;
}

/*
A heal roll always has a target: the caller's, or the player's answer
before it opens: whether they're one of its targets. You and Both apply the
total to you; Other only shows it.
*/
i32 HealRoll(i16 num, i16 die, i16 mod, u32 target, u32 source)
{
  if (!target) {
    static char *labels[] = {"Yes", "No"};
    i32 pick = RunButtons("Are you a target?", labels, 2, 0);
    if (pick < 0) return -1;
    target = HashStr(pick == 0 ? "You" : "Other");
  }
  char *title = source == HashStr("HitDie") ? "Hit Die" : EntityCardName(CurrentEntity());
  Roll *roll = OpenRoll(HashStr("Heal"), title ? title : "Healing");
  if (!roll) return -1;
  SetRollField(roll, "Target", (i32)target);
  if (!source) {  // set by what started the heal: a cast, an item, else a feat
    Instance *self = SelfInstance();
    source = HashStr(CastField(HashStr("Spell")) ? "Spell" : self && self->def->type == 'I' ? "Item" : "Feat");
  }
  SetRollField(roll, "HealSource", (i32)source);
  AddRollGroup(roll, num, die, mod, 0);
  i32 total = Pooled(roll);
  if (total >= 0 && target != HashStr("Other")) Heal(total);
  return total;
}

// spend a Hit Die and roll it, healing die + CON modifier ("minimum of 0");
// -1 when none are left or the roll is dismissed (the die stays unspent)
i32 SpendHitDie(void)
{
  if (StatValue("NumHitDie") <= 0 || StatValue("HitDieType") <= 0) return -1;
  i32 healed = HealRoll(1, (i16)StatValue("HitDieType"), (i16)StatValue("ModCON"),
      HashStr("You"), HashStr("HitDie"));
  if (healed < 0) return -1;
  UpdateStat(GetStat("NumHitDie"), StatValue("NumHitDie") - 1);
  return healed;
}

// ^SpendHitDie -- healed
void TrapSpendHitDie(CalcState *state)
{
  Push(state, SpendHitDie());
}

// the action menu's Roll Dice: generic dice, its spec kept across visits
void RunGenericRoll(void)
{
  static RollGroup kept[8];
  static u32 numKept = 0;
  Roll *roll = OpenRoll(HashStr("Generic"), "Roll Dice");
  if (!roll) return;
  if (!numKept) AddRollGroup(roll, 1, 20, 0, 0);
  for (u32 i = 0; i < numKept; i++) {
    AddGroupFrom(roll, kept[i].num, kept[i].die, kept[i].mod, 0, 0, 0);
  }
  RunRoll(roll);
  numKept = Min(VecCount(roll->groups), ArrayCount(kept));
  for (u32 i = 0; i < numKept; i++) kept[i] = roll->groups[i];
  CloseRoll(roll);
}

// ability dc info ^SaveRoll -- verdict
void TrapSaveRoll(CalcState *state)
{
  Assert(state->top >= 3);
  u32 info = (u32)Pop(state);
  i32 dc = Pop(state);
  u32 ability = (u32)Pop(state);
  Push(state, SaveRoll(ability, dc, info));
}

// skill dc info ^CheckRoll -- verdict
void TrapCheckRoll(CalcState *state)
{
  Assert(state->top >= 3);
  u32 info = (u32)Pop(state);
  i32 dc = Pop(state);
  u32 skill = (u32)Pop(state);
  Push(state, CheckRoll(skill, dc, info));
}

char *const damageTypes[NUM_DAMAGE_TYPES] = {
  "None", "Acid", "Bludgeoning", "Cold", "Fire", "Force", "Lightning",
  "Necrotic", "Piercing", "Poison", "Psychic", "Radiant", "Slashing",
  "Thunder",
};

// a damage roll titled title, its first group num die mod of type
i32 DamageRoll(char *title, i16 num, i16 die, i16 mod, u32 type, bool crit)
{
  Roll *roll = OpenRoll(HashStr("Damage"), title);
  if (!roll) return -1;
  if (crit) roll->flags |= ROLL_CRIT;
  AddRollGroup(roll, (i16)Max(0, num), die, mod, type);
  return Pooled(roll);
}

// num die mod type ^DamageRoll -- total
void TrapDamageRoll(CalcState *state)
{
  Assert(state->top >= 4);
  u32 type = (u32)Pop(state);
  i32 mod = Pop(state), die = Pop(state), num = Pop(state);
  char *title = EntityCardName(CurrentEntity());
  Push(state, DamageRoll(title ? title : "Damage", (i16)num, (i16)die, (i16)mod, type, false));
}

// num die mod target ^HealRoll -- total
void TrapHealRoll(CalcState *state)
{
  Assert(state->top >= 4);
  u32 target = (u32)Pop(state);
  i32 mod = Pop(state), die = Pop(state), num = Pop(state);
  Push(state, HealRoll((i16)num, (i16)die, (i16)mod, target, 0));
}

// groups title ^RollPool -- total: generic dice, {num die mod} each
// {{num die mod type} …} ^DamageRolls -- total: one damage roll, a group per
// record, for damage of several types (Ice Storm, Meteor Swarm)
void TrapDamageRolls(CalcState *state)
{
  Assert(state->top >= 1);
  i32 *groups = GetList(state, Pop(state));
  char *title = EntityCardName(CurrentEntity());
  Roll *roll = OpenRoll(HashStr("Damage"), title ? title : "Damage");
  if (!roll) { Push(state, -1); return; }
  for (u32 i = 0; i < VecCount(groups); i++) {
    i32 *g = GetList(state, groups[i]);
    Assert(VecCount(g) == 4);
    AddRollGroup(roll, (i16)Max(0, g[0]), (i16)g[1], (i16)g[2], (u32)g[3]);
  }
  Push(state, Pooled(roll));
}

// groups title ^RollValues -- {values}: the same roll as ^RollPool, shown,
// returning each die's value (0 when dismissed), for rules that read the
// dice (Mirror Image's "a 3 or higher")
void TrapRollValues(CalcState *state)
{
  Assert(state->top >= 2);
  u32 title = (u32)Pop(state);
  i32 *groups = GetList(state, Pop(state));
  Roll *roll = OpenRoll(HashStr("Generic"), title ? GetString(title) : "Roll");
  if (!roll) { Push(state, 0); return; }
  for (u32 i = 0; i < VecCount(groups); i++) {
    i32 *g = GetList(state, groups[i]);
    Assert(VecCount(g) >= 3);
    AddRollGroup(roll, (i16)g[0], (i16)g[1], (i16)g[2], 0);
  }
  i32 result = 0;
  if (RunRoll(roll) >= 0) {
    i32 *values = 0;
    VecMakeRoom(values, 1);
    for (u32 i = 0; i < VecCount(roll->dice); i++) VecPush(values, roll->dice[i].value);
    result = (i32)AddList(state, values);
  }
  CloseRoll(roll);
  Push(state, result);
}

void TrapRollPool(CalcState *state)
{
  Assert(state->top >= 2);
  u32 title = (u32)Pop(state);
  i32 *groups = GetList(state, Pop(state));
  Roll *roll = OpenRoll(HashStr("Generic"), title ? GetString(title) : "Roll");
  if (!roll) { Push(state, -1); return; }
  for (u32 i = 0; i < VecCount(groups); i++) {
    i32 *g = GetList(state, groups[i]);
    Assert(VecCount(g) >= 3);
    AddRollGroup(roll, (i16)g[0], (i16)g[1], (i16)g[2], 0);
  }
  Push(state, Pooled(roll));
}

/*
An attack: the attack roll (Hit/Miss), then on a hit the damage roll, a
child of the attack's frame, carrying a natural 20's crit. Returns the
verdict: 2 crit, 1 hit, 0 miss, -1 dismissed. num 0 rolls no damage.
*/
i32 RunAttackSpec(AttackSpec *a)
{
  Frame *frame = OpenFrame(false);
  SetField(frame, HashStr("Attack"), (i32)HashStr(a->name));
  if (a->attackType) SetField(frame, HashStr("AttackType"), (i32)a->attackType);
  if (a->attackKind) SetField(frame, HashStr("AttackKind"), (i32)a->attackKind);
  if (a->weapon) SetField(frame, HashStr("Weapon"), (i32)a->weapon);
  if (a->ability) SetField(frame, HashStr("Ability"), (i32)a->ability);
  if (a->from) SetField(frame, HashStr("AttackFrom"), (i32)a->from);
  i32 verdict = -1;
  Roll *roll = OpenRoll(HashStr("Attack"), a->name);
  if (roll) {
    roll->judge = JUDGE_HIT;
    // Heavy under 13: its weapon set it
    if (a->disadvantage) SetRollFlag(roll, ROLL_DISADV, InstanceById(a->weapon) ? InstanceById(a->weapon)->def->id : 0);
    AddRollGroup(roll, 1, 20, a->toHit, 0);
    verdict = Judged(roll);
  }
  bool damage = false;
  for (u32 i = 0; i < a->numGroups; i++) damage = damage || a->groups[i].num > 0 || a->groups[i].mod;
  if (verdict >= 1 && damage) {
    Roll *dmg = OpenRoll(HashStr("Damage"), a->name);
    if (dmg) {
      if (verdict == 2) dmg->flags |= ROLL_CRIT;
      for (u32 i = 0; i < a->numGroups; i++) {
        DamageGroup *g = &a->groups[i];
        AddRollGroup(dmg, (i16)Max(0, g->num), g->die, g->mod, g->type);
      }
      Pooled(dmg);
    }
  }
  CloseFrame(frame);
  return verdict;
}

i32 RunAttack(char *name, i16 toHit, i16 num, i16 die, i16 mod, u32 type,
    u32 attackType, u32 attackKind)
{
  AttackSpec a = {0};
  a.name = name;
  a.toHit = toHit;
  a.attackType = attackType;
  a.attackKind = attackKind;
  a.groups[0] = (DamageGroup){num, die, mod, type};
  a.numGroups = 1;
  return RunAttackSpec(&a);
}

// name kind num die mod type ^SpellAttack -- verdict (kind "melee"/"ranged")
void TrapSpellAttack(CalcState *state)
{
  Assert(state->top >= 6);
  u32 type = (u32)Pop(state);
  i32 mod = Pop(state), die = Pop(state), num = Pop(state);
  u32 kind = (u32)Pop(state);
  u32 name = (u32)Pop(state);
  Push(state, RunAttack(GetString(name), (i16)CalcFetch(HashStr("SpellAttackMod")),
      (i16)Max(0, num), (i16)die, (i16)mod, type, HashStr("spell"), kind));
}

#include "cast.h"
#include "context.h"
#include "effect.h"
#include "hooks.h"
#include "instance.h"
#include "kit.h"
#include "spells.h"
#include "stats.h"
#include "ui.h"
#include "views.h"

#define Pop(state) ((state)->stack[--(state)->top])
#define Push(state, v) do { Assert((state)->top < ArrayCount((state)->stack)); \
  (state)->stack[(state)->top++] = (v); } while (0)

/*
A way to cast the spell. The built-in methods cast at a fixed level (a slot
row spends a slot of it); a card's offer runs its action (`spell -- level`),
which pays and returns the level, or -1 to cancel.
*/
typedef struct {
  char *label;
  i16 level;      // a built-in method's level
  bool slot;      // spends a slot of that level
  bool enabled;
  u8 *action;     // a card's offer; nil for a built-in method
  void *owner;    // the offering card, Self while the action runs
} Method;

static char *slotLabels[] = {
  "Cast", "Level 1", "Level 2", "Level 3", "Level 4", "Level 5", "Level 6",
  "Level 7", "Level 8", "Level 9",
};

static u32 hMaterial;

static void AddBuiltins(Method **methods, Card *spell, i16 maxLevel)
{
  i16 level = (i16)SpellLevel(spell);
  if (level == 0) {
    VecPush(*methods, ((Method){slotLabels[0], 0, false, true, nil, nil}));
    return;
  }
  // a level you have slots of; a spent one shows dimmed
  for (i16 n = level; n <= Min(MaxSlotLevel(), maxLevel); n++) {
    if (SlotsTotal(n) <= 0) continue;
    VecPush(*methods, ((Method){slotLabels[n], n, true, SlotsAvailable(n) > 0, nil, nil}));
  }
  if ((SpellAttrs(spell) & SPELL_RITUAL) && SpellPrepared(spell->id)) {
    VecPush(*methods, ((Method){"Ritual", level, false, true, nil, nil}));
  }
}

// cast.methods: each card answers {label action detail enabled} offers
static void AddCardMethods(Method **methods, Card *spell)
{
  u32 hookId = HashStr("cast.methods");
  HookSnap *snap = SnapshotHookVec(hookId);
  for (u32 n = 0; n < VecCount(snap); n++) {
    if (!HookStillLive(hookId, snap[n].code, snap[n].owner)) continue;
    void *prev = SetCurrentEntity(snap[n].owner);
    CalcState st;
    InitCalcState(&st);
    st.stack[st.top++] = (i32)spell->id;
    st.pc = snap[n].code;
    Eval(&st);
    Assert(st.top == 1 && st.auxTop == 0);
    i32 *list = GetList(&st, st.stack[0]);
    for (u32 i = 0; i < VecCount(list); i++) {
      i32 *rec = GetList(&st, list[i]);
      Assert(VecCount(rec) >= 2);
      bool enabled = VecCount(rec) >= 4 ? rec[3] != 0 : true;
      Method m = {GetString((u32)rec[0]), 0, false, enabled, (u8*)rec[1], snap[n].owner};
      bool dup = false;
      for (u32 k = 0; k < VecCount(*methods); k++) {
        if (StrEq((*methods)[k].label, m.label)) dup = true;
      }
      if (!dup) VecPush(*methods, m);
    }
    FreeContext(&st);
    SetCurrentEntity(prev);
  }
  FreeVec(snap);
}

static Method *menuMethods;

static bool MethodCharges(Menu *menu, u32 index, i32 *total, i32 *used)
{
  (void)menu;
  Method *m = &menuMethods[index];
  if (!m->slot) return false;
  *total = SlotsTotal(m->level);
  *used = SlotsUsed(m->level);
  return *total > 0;
}

static void MethodSelect(Menu *menu, i32 index)
{
  (void)menu;
  if (menuMethods[index].owner) ShowCardDetail(menuMethods[index].owner);
}

// the one enabled method runs directly; otherwise the player picks (spent
// slot levels show dimmed, so an upcast is visible). False when none or
// backed out.
static bool ChooseMethod(Card *spell, i16 maxLevel, Method *out)
{
  Method *methods = 0;
  AddBuiltins(&methods, spell, maxLevel);
  AddCardMethods(&methods, spell);
  u32 count = VecCount(methods), enabled = 0;
  for (u32 i = 0; i < count; i++) enabled += methods[i].enabled;
  i32 choice = -1;
  if (count == 1 && enabled == 1) {
    choice = 0;
  } else if (count == 0) {
    Alert("Not castable");
  } else {
    MenuItem *items = Alloc(count * sizeof(MenuItem));
    i16 chargesW = 0;
    for (u32 i = 0; i < count; i++) {
      items[i] = (MenuItem){.label = methods[i].label, .disabled = !methods[i].enabled};
      if (methods[i].slot) chargesW = Max(chargesW, ChargesWidth(SlotsTotal(methods[i].level)));
    }
    menuMethods = methods;
    Menu menu;
    InitMenu(&menu, items, count);
    menu.onSelect = MethodSelect;
    menu.rowCharges = MethodCharges;
    for (u32 i = 0; i < count; i++) {
      if (methods[i].enabled) { menu.selected = i; break; }
    }
    if (chargesW) WidenMenu(&menu, (i16)(chargesW + 10));
    choice = RunMenu(&menu);
    Free(items);
    menuMethods = 0;
    if (choice >= 0 && !methods[choice].enabled) choice = -1;
  }
  if (choice >= 0) *out = methods[choice];
  FreeVec(methods);
  return choice >= 0;
}

static bool PricedInGP(char *text)
{
  for (; *text; text++) {
    if (text[0] == 'G' && text[1] == 'P') return true;
  }
  return false;
}

// the gate: the cards' cast.before first (they can set the NoConcentration
// mark the built-ins read), then the built-in confirms
static bool Gate(Card *spell, i16 level, bool fromSlot)
{
  bool outer = BeginVeto();
  FireHook2("cast.before", (i32)spell->id, level);
  if (EndVeto(outer)) return false;

  static char msg[80];
  char *end = msg + sizeof msg - 1;
  u32 conc = ConcentratingOn();
  if ((SpellAttrs(spell) & SPELL_CONC) && conc && !MarkedUpChain(HashStr("NoConcentration"))) {
    StrAppend(StrAppend(msg, end, "Breaks concentration on "), end, GetString(conc));
    if (!RunConfirm(msg, "Cast", "Don't Cast")) return false;
  }
  if (fromSlot && level > 0 && !SpellPrepared(spell->id)) {
    StrAppend(StrAppend(msg, end, GetString(spell->id)), end, " isn't prepared!");
    if (!RunConfirm(msg, "Cast", "Don't Cast")) return false;
  }
  if (!hMaterial) hMaterial = HashStr("material");
  // a costly component (one the text prices in GP) confirms; the rest are
  // the M flag's plain business
  u32 material = CardStringHash(spell, hMaterial);
  if (material && PricedInGP(GetString(material))) {
    StrAppend(StrAppend(msg, end, "Requires "), end, GetString(material));
    if (!RunConfirm(msg, "Cast", "Don't Cast")) return false;
  }
  return true;
}

// a card's method pays as its owner and returns the level (-1 cancels)
static i32 Pay(Card *spell, Method *m)
{
  if (!m->action) {
    if (m->slot && !ExpendSlot(m->level)) return -1;
    return m->level;
  }
  void *prev = SetCurrentEntity(m->owner);
  CalcState st;
  InitCalcState(&st);
  st.stack[st.top++] = (i32)spell->id;
  CallQuote(&st, m->action);
  Assert(st.top == 1 && st.auxTop == 0);
  i32 level = st.stack[0];
  FreeContext(&st);
  SetCurrentEntity(prev);
  return level < 0 ? -1 : Max(level, SpellLevel(spell));
}

// the learned instance runs the spell's code; a spell you don't know (a
// scroll, Wish's duplicate) runs as its card
static void *SpellSelf(Card *spell)
{
  Instance *inst = InstanceById(SpellInstance(spell->id));
  return inst ? (void*)inst : (void*)spell;
}

// the cast's frame; a learned spell's variant is its spellcasting ability
static Frame *OpenCast(Card *spell)
{
  Frame *frame = OpenFrame(true);
  SetField(frame, HashStr("Spell"), (i32)spell->id);
  SetField(frame, HashStr("Source"), (i32)CurrentSourceId());
  Instance *learned = InstanceById(SpellInstance(spell->id));
  if (learned && learned->variant) SetField(frame, HashStr("Ability"), (i32)learned->variant);
  return frame;
}

static void Announce(Frame *frame, Card *spell, i16 level, i16 slotLevel)
{
  SetField(frame, HashStr("CastLevel"), level);
  FireHook2("cast.after", (i32)spell->id, slotLevel);
}

/*
Resolve: Concentration first (unless the NoConcentration mark is set), then
the generic Spell row for a lasting spell (E flag), then onuse. Instances
the spell's code creates take the Concentration as their Source, so ending
it ends them; otherwise their Source is the spell.
*/
static void ResolveIn(Card *spell, i16 level)
{
  u32 conc = 0;
  if ((SpellAttrs(spell) & SPELL_CONC) && !MarkedUpChain(HashStr("NoConcentration"))) {
    Effect *e = AddEffect(HashStr("Concentration"), spell->id, 0);
    conc = e ? e->id : 0;
  }
  if (SpellAttrs(spell) & SPELL_EFFECT) AddEffect(HashStr("Spell"), spell->id, conc);
  char *onUse = CardCode(spell, HashStr("onuse"));
  if (!onUse) return;
  void *self = SpellSelf(spell);
  void *prev = SetCurrentEntity(self);
  SourceOverride prevSource = OverrideSource(conc ? self : nil, conc);
  CalcState st;
  InitCalcState(&st);
  st.stack[st.top++] = level;
  st.pc = (u8*)onUse;
  Eval(&st);
  Assert(st.top == 0 && st.auxTop == 0);
  FreeContext(&st);
  RestoreSource(prevSource);
  SetCurrentEntity(prev);
}

static i16 RunCast(Card *spell, i16 maxLevel, bool resolve)
{
  Frame *frame = OpenCast(spell);
  Method m;
  i32 level = -1;
  if (ChooseMethod(spell, maxLevel, &m)
      && Gate(spell, m.action ? (i16)SpellLevel(spell) : m.level, m.slot)) {
    level = Pay(spell, &m);
    if (level >= 0) {
      Announce(frame, spell, (i16)level, m.slot ? (i16)level : 0);
      if (resolve) ResolveIn(spell, (i16)level);
    }
  }
  CloseFrame(frame);
  return (i16)level;
}

i16 Cast(Card *spell)
{
  return RunCast(spell, 9, true);
}

i16 Prepay(Card *spell, i16 maxLevel)
{
  return RunCast(spell, maxLevel, false);
}

i16 CastAt(Card *spell, i16 level)
{
  level = (i16)Max(level, SpellLevel(spell));
  Frame *frame = OpenCast(spell);
  bool ok = Gate(spell, level, false);
  if (ok) {
    Announce(frame, spell, level, 0);
    ResolveIn(spell, level);
  }
  CloseFrame(frame);
  return ok ? level : -1;
}

void Resolve(Card *spell, i16 level)
{
  Frame *frame = OpenCast(spell);
  SetField(frame, HashStr("Stored"), 1);
  SetField(frame, HashStr("CastLevel"), level);
  ResolveIn(spell, level);
  CloseFrame(frame);
}

static Card *PopSpell(CalcState *state)
{
  u32 id = (u32)Pop(state);
  Card *spell = FindSpell(id);
  if (!spell) Alert("Unknown spell");
  return spell;
}

void TrapCast(CalcState *state)
{
  Assert(state->top >= 1);
  Card *spell = PopSpell(state);
  Push(state, spell ? Cast(spell) : -1);
}

void TrapCastAt(CalcState *state)
{
  Assert(state->top >= 2);
  i16 level = (i16)Pop(state);
  Card *spell = PopSpell(state);
  Push(state, spell ? CastAt(spell, level) : -1);
}

void TrapPrepay(CalcState *state)
{
  Assert(state->top >= 2);
  i16 maxLevel = (i16)Pop(state);
  Card *spell = PopSpell(state);
  Push(state, spell ? Prepay(spell, maxLevel) : -1);
}

void TrapResolve(CalcState *state)
{
  Assert(state->top >= 2);
  i16 level = (i16)Pop(state);
  Card *spell = PopSpell(state);
  if (spell) Resolve(spell, level);
}

void TrapExpendSlot(CalcState *state)
{
  Assert(state->top >= 1);
  bool spent = ExpendSlot((i16)Pop(state));
  Push(state, spent);
}

#include "cast.h"
#include "combat.h"
#include "context.h"
#include "effect.h"
#include "hooks.h"
#include "instance.h"
#include "item.h"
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
  // a ritual takes 10 minutes longer: not in a fight
  if ((SpellAttrs(spell) & SPELL_RITUAL) && SpellPrepared(spell->id) && !InCombat()) {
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
    MenuItem *items = NewMenuItems(count);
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

static bool SameText(char *a, char *b)  // whatever their case
{
  for (; *a && *b; a++, b++) {
    char x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;
    if (x != y) return false;
  }
  return !*a && !*b;
}

// an item counts as an option when its name or a tag matches and its own
// price is at least the option's
static bool Qualifies(Item *item, MaterialOption *o)
{
  if (item->removing || (i32)item->price < o->price) return false;
  if (SameText(GetString(item->def->id), o->name)) return true;
  u32 n;
  i32 *tags = CardList(item->def, HashStr("tags"), &n);
  for (u32 i = 0; i < n; i++) {
    if (SameText(GetString((u32)tags[i]), o->name)) return true;
  }
  return false;
}

// the option an item answers for the part, or nil
static MaterialOption *Answers(Item *item, MaterialPart *part)
{
  for (u32 k = 0; k < part->numOptions; k++) {
    if (Qualifies(item, &part->options[k])) return &part->options[k];
  }
  return nil;
}

// every unit of the item is spoken for (a stack of two Diamonds answers two parts)
static bool Reserved(u32 *taken, u32 n, Item *item)
{
  u32 units = 0;
  for (u32 i = 0; i < n; i++) units += taken[i] == item->id;
  return units >= item->count;
}

/*
The priced materials (model.md "Spellcasting", the gate): every part needs
its own qualifying item (Warding Bond's two rings are two parts), any of a
part's options doing. Parts with nothing carried are listed in one confirm.
A consumed part is a menu of its qualifying items with their prices, plus
Skip; the picks are removed once the cast is paid (consume, zero-ended).
Returns false to cancel the cast.
*/
static bool MaterialGate(Card *spell, u32 *consume)
{
  Material m;
  consume[0] = 0;
  if (!MaterialOf(spell, &m) || MarkedUpChain(HashStr("NoMaterial"))) return true;
  u32 taken[ArrayCount(m.parts)];
  u32 numTaken = 0;
  static char missing[160];
  char *end = missing + sizeof missing - 1;
  char *c = missing;
  for (u32 p = 0; p < m.numParts; p++) {
    if (!m.parts[p].options[0].price) continue;  // only a priced material matters
    Item *found = nil;
    for (u32 i = 0; i < NumItems() && !found; i++) {
      Item *item = ItemAt(i);
      if (!Reserved(taken, numTaken, item) && Answers(item, &m.parts[p])) found = item;
    }
    if (found) { taken[numTaken++] = found->id; continue; }
    char part[64];
    DescribePart(&m.parts[p], part, sizeof part);
    c = StrAppend(StrAppend(c, end, c == missing ? "No " : ",\nno "), end, part);
  }
  if (c != missing) {
    StrAppend(c, end, ".\nCast anyway?");
    if (!RunConfirm(missing, "Cast", "Don't Cast")) return false;
  }
  // the consumed parts: the player picks which item each uses up
  u32 numConsume = 0;
  numTaken = 0;
  for (u32 p = 0; p < m.numParts; p++) {
    if (!m.parts[p].options[0].price) continue;
    Item *found[12];
    u32 n = 0;
    bool consumed = false;
    for (u32 i = 0; i < NumItems() && n < ArrayCount(found); i++) {
      Item *item = ItemAt(i);
      MaterialOption *o = Reserved(taken, numTaken, item) ? nil : Answers(item, &m.parts[p]);
      if (!o) continue;
      found[n++] = item;
      consumed = consumed || o->consumed;
    }
    if (!n) continue;
    if (!consumed) { taken[numTaken++] = found[0]->id; continue; }
    MenuItem items[ArrayCount(found) + 1] = {0};
    static char prices[ArrayCount(found)][12];
    for (u32 i = 0; i < n; i++) {
      items[i].label = InstanceLabel(found[i]);
      char *t = NumToString((i32)found[i]->price, prices[i]);
      StrAppend(t, prices[i] + sizeof prices[i] - 1, " GP");
      items[i].detail = prices[i];
    }
    items[n].label = "Skip";
    char title[64];
    DescribePart(&m.parts[p], title, sizeof title);
    Menu menu;
    InitMenuTitled(&menu, title, items, n + 1);
    i32 pick = RunMenu(&menu);
    if (pick < 0) return false;
    if ((u32)pick < n) {
      taken[numTaken++] = found[pick]->id;
      consume[numConsume++] = found[pick]->id;
    }
  }
  consume[numConsume] = 0;
  return true;
}

// the materials the gate picked, used up once the cast went ahead
static void ConsumeMaterials(u32 *ids)
{
  for (; *ids; ids++) {
    Item *item = ItemById(*ids);
    if (!item) continue;
    if (item->count > 1) { item->count--; NotifyItemState(); }
    else RemoveItemInstance(item);
  }
}

// the gate: the cards' cast.before first (they can set the NoConcentration
// mark the built-ins read), then the built-in confirms; consume gets the
// material items to use up once the cast is paid (zero-ended)
static bool Gate(Card *spell, i16 level, bool fromSlot, u32 *consume)
{
  consume[0] = 0;
  bool outer = BeginVeto();
  FireHook2("cast.before", (i32)spell->id, level);
  if (EndVeto(outer)) return false;

  // armor you aren't trained with: no spellcasting
  if (EffectCount(HashStr("Untrained Armor"))
      && !RunConfirm("You can't cast in armor you aren't trained with", "Cast anyway", "Cancel")) {
    return false;
  }
  // the shared Can't Cast and Can't Speak effects: one confirm. Read here,
  // after every card's cast.before, so a NoVerbal mark is always set in time
  if (EffectCount(HashStr("Can't Cast"))) {
    if (!RunConfirm("Can't cast spells", "Cast anyway", "Cancel")) return false;
  } else if ((SpellAttrs(spell) & SPELL_V) && EffectCount(HashStr("Can't Speak"))
             && !MarkedUpChain(HashStr("NoVerbal"))) {
    if (!RunConfirm("Can't speak: this spell has a Verbal component", "Cast anyway", "Cancel")) {
      return false;
    }
  }

  static char msg[200];  // a material's text runs long (Astral Projection)
  char *end = msg + sizeof msg - 1;
  u32 conc = ConcentratingOn();
  if ((SpellAttrs(spell) & SPELL_CONC) && conc && !MarkedUpChain(HashStr("NoConcentration"))) {
    StrAppend(StrAppend(msg, end, "Breaks concentration on "), end, GetString(conc));
    if (!RunConfirm(msg, "Cast", "Don't Cast")) return false;
  }
  // one spell slot per turn (2024), but a slot paid inside another cast
  // (Contingency's stored spell) is part of that one
  if (fromSlot && level > 0 && SlotSpentThisTurn() && !OuterCastOpen()
      && !RunConfirm("You've already spent a spell slot this turn", "Cast", "Don't Cast")) {
    return false;
  }
  if (fromSlot && level > 0 && !SpellPrepared(spell->id)) {
    StrAppend(StrAppend(msg, end, GetString(spell->id)), end, " isn't prepared!");
    if (!RunConfirm(msg, "Cast", "Don't Cast")) return false;
  }
  return MaterialGate(spell, consume);
}

// a card's method pays as its owner and returns the level (-1 cancels)
static i32 Pay(Card *spell, Method *m)
{
  if (!m->action) {
    if (m->slot && !ExpendSlot(m->level)) return -1;
    if (m->slot) NoteSlotSpent();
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
/*
A cast's scope: its context frame (a learned spell's variant is its
spellcasting ability); Self, the learned instance or, for a spell you don't
know, a temporary one; and the prepared window: an unprepared spell's
prepared-scope hooks run during its own cast.
*/
typedef struct {
  Frame *frame;
  Instance *self;
  bool temp;
  bool window;
} CastScope;

static CastScope OpenCast(Card *spell)
{
  CastScope c = {0};
  c.frame = OpenFrame(true);
  SetField(c.frame, HashStr("Spell"), (i32)spell->id);
  SetField(c.frame, HashStr("Source"), (i32)CurrentSourceId());
  c.self = InstanceById(SpellInstance(spell->id));
  // the learned spell's ability, else the class's (model.md "Spellcasting
  // ability")
  u32 ability = c.self && c.self->variant ? c.self->variant : (u32)StatValue("SpellAbility");
  if (ability) SetField(c.frame, HashStr("Ability"), (i32)ability);
  if (!c.self) {
    c.self = OpenTempInstance(spell);
    c.temp = true;
  }
  if (!SpellPrepared(spell->id)) {
    RegisterCardHooks(spell, SCOPE_PREPARED, spell);
    c.window = true;
  }
  return c;
}

static void CloseCast(Card *spell, CastScope *c)
{
  if (c->window) UnregisterCardHooks(spell, SCOPE_PREPARED, spell);
  if (c->temp) CloseTempInstance(c->self);
  CloseFrame(c->frame);
}

// the spell resolving now: ^EndSpell from its onuse ends it once onuse returns
static Instance *resolvingSelf;
static bool endRequested;

bool EndSpellInCast(Instance *self)
{
  if (!resolvingSelf || self != resolvingSelf) return false;
  endRequested = true;
  return true;
}

static void Announce(Frame *frame, Card *spell, i16 level, i16 slotLevel)
{
  SetField(frame, HashStr("CastLevel"), level);
  FireHook2("cast.after", (i32)spell->id, slotLevel);
}

static void RunOnUse(Card *spell, Instance *self, i16 level, char *onUse, u32 holder)
{
  // a temporary instance runs as the spell's card, which SelfInstance maps
  // back to it, so names and hooks read as the spell's
  void *entity = self->id ? (void*)self : (void*)spell;
  void *prev = SetCurrentEntity(entity);
  SourceOverride prevSource = OverrideSource(holder ? entity : nil, holder);
  Instance *outerSelf = resolvingSelf;
  bool outerEnd = endRequested;
  resolvingSelf = self;
  endRequested = false;
  CalcState st;
  InitCalcState(&st);
  st.stack[st.top++] = level;
  st.pc = (u8*)onUse;
  Eval(&st);
  Assert(st.top == 0 && st.auxTop == 0);
  FreeContext(&st);
  bool end = endRequested;
  resolvingSelf = outerSelf;
  endRequested = outerEnd;
  RestoreSource(prevSource);
  SetCurrentEntity(prev);
  Instance *h = holder ? InstanceById(holder) : nil;
  if (end && h) RemoveInstance(h);
}

/*
Resolve: Concentration first (unless the NoConcentration mark is set), then
the generic Spell row for a lasting spell (E flag), then onuse. Instances
the spell's code creates take the Concentration as their Source, or else the
Spell row, so ending either ends them; otherwise their Source is the spell.
^EndSpell in onuse ends that holder once onuse returns.
*/
static void ResolveIn(Card *spell, Instance *self, i16 level)
{
  u32 firstNew = PeekNextInstanceId();
  u32 holder = 0;
  if ((SpellAttrs(spell) & SPELL_CONC) && !MarkedUpChain(HashStr("NoConcentration"))) {
    Effect *e = AddEffect(HashStr("Concentration"), spell->id, 0);
    holder = e ? e->id : 0;
  }
  if (SpellAttrs(spell) & SPELL_EFFECT) {
    Effect *row = AddEffect(HashStr("Spell"), spell->id, holder);
    if (!holder && row) holder = row->id;
  }
  char *onUse = CardCode(spell, HashStr("onuse"));
  if (onUse) RunOnUse(spell, self, level, onUse, holder);
  for (u32 i = 0; i < NumActiveEffects(); i++) {  // it left an effect: show it
    Effect *e = ActiveEffectAt(i);
    if (e->id >= firstNew && !e->removing) ShowEffectsPage();
  }
}

static i16 RunCast(Card *spell, i16 maxLevel, bool resolve)
{
  if (resolve && !MayAct(SpellTime(spell))) return -1;
  CastScope c = OpenCast(spell);
  Method m;
  i32 level = -1;
  u32 consume[7];  // a material part each, zero-ended
  if (ChooseMethod(spell, maxLevel, &m)
      && Gate(spell, m.action ? (i16)SpellLevel(spell) : m.level, m.slot, consume)) {
    level = Pay(spell, &m);
    // the casting time, unless an entry paid already; a prepaid spell isn't
    // cast now (Contingency's casting pays)
    if (level >= 0 && resolve) SpendTime(SpellTime(spell));
    if (level >= 0) ConsumeMaterials(consume);
    if (level >= 0) {
      Announce(c.frame, spell, (i16)level, m.slot ? (i16)level : 0);
      if (resolve) ResolveIn(spell, c.self, (i16)level);
    }
  }
  CloseCast(spell, &c);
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
  CastScope c = OpenCast(spell);
  u32 consume[7];  // a material part each, zero-ended
  bool ok = Gate(spell, level, false, consume);
  if (ok) {  // no time: whatever called it pays (an item's Use, nothing for a glyph)
    ConsumeMaterials(consume);
    Announce(c.frame, spell, level, 0);
    ResolveIn(spell, c.self, level);
  }
  CloseCast(spell, &c);
  return ok ? level : -1;
}

void Resolve(Card *spell, i16 level)
{
  CastScope c = OpenCast(spell);
  SetField(c.frame, HashStr("Stored"), 1);
  SetField(c.frame, HashStr("CastLevel"), level);
  ResolveIn(spell, c.self, level);
  CloseCast(spell, &c);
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

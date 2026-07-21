#include "spells.h"
#include "feature.h"
#include "calc.h"
#include "effect.h"
#include "hooks.h"
#include "kit.h"
#include "stats.h"
#include "save.h"
#include "views.h"

// spell records are 'S' cards in the resident card layer (card.c); the
// attribute-name hashes below are what the accessors read by
static u32 hLevel, hAttrs, hSchool, hTime, hRange, hDuration;
static u32 hOnAdd, hOnUnconcentrate, hOnPrepare, hOnUnprepare, hOnUse;

Card *FindSpell(u32 id)  // as GetSpell, nil for ids not in the DB
{
  return FindCard('S', id);
}

// the entity when it's a spell card — one link of the kind chain
Card *SpellForEntity(void *entity)
{
  for (u32 i = 0; i < NumCardsOfType('S'); i++) {
    Card *c = CardOfTypeAt('S', i);
    if (c == (Card*)entity) return c;
  }
  return nil;
}

i32 SpellLevel(Card *spell)    { return CardInt(spell, hLevel, 0); }
u32 SpellAttrs(Card *spell)    { return (u32)CardInt(spell, hAttrs, 0); }
u32 SpellSchool(Card *spell)   { return CardStringHash(spell, hSchool); }
u32 SpellTime(Card *spell)     { return CardStringHash(spell, hTime); }
u32 SpellRange(Card *spell)    { return CardStringHash(spell, hRange); }
u32 SpellDuration(Card *spell) { return CardStringHash(spell, hDuration); }

// lifecycle expressions run with the spell card as the current entity
static void RunSpellCode(Card *spell, char *code)
{
  if (!code) return;
  void *prev = SetCurrentEntity(spell);
  CalcState st;
  InitCalcState(&st);
  st.pc = (u8*)code;
  Eval(&st);
  Assert(st.top == 0);
  FreeContext(&st);
  SetCurrentEntity(prev);
}

// as RunSpellCode, with one input pushed (onUse takes the cast level)
static void RunSpellCode1(Card *spell, char *code, i32 arg)
{
  if (!code) return;
  void *prev = SetCurrentEntity(spell);
  CalcState st;
  InitCalcState(&st);
  st.stack[st.top++] = arg;
  st.pc = (u8*)code;
  Eval(&st);
  Assert(st.top == 0);
  FreeContext(&st);
  SetCurrentEntity(prev);
}

void InitSpells(void)
{
  hLevel = HashStr("level");
  hAttrs = HashStr("attrs");
  hSchool = HashStr("school");
  hTime = HashStr("time");
  hRange = HashStr("range");
  hDuration = HashStr("duration");
  hOnAdd = HashStr("onadd");
  hOnUnconcentrate = HashStr("onunconcentrate");
  hOnPrepare = HashStr("onprepare");
  hOnUnprepare = HashStr("onunprepare");
  hOnUse = HashStr("onuse");

}

// known spells -----------------------------------------------------------

/*
The spellbook's contents: the database carries every wizard spell, and the
known list tracks which are in the character's book. Scanning a spell card
learns it (LearnSpell), and the save restores it per character.
*/
typedef struct {
  u32 id;
  u32 source;  // who learned it: a feature's source id, 0 for the player
               // (a scan, direct entry); the learner's revoke forgets it
} KnownSpell;
static KnownSpell *known = 0;  // vec
static u32 knownVersion = 0;

u32 KnownVersion(void)
{
  return knownVersion;
}

bool SpellKnown(u32 id)
{
  for (u32 i = 0; i < VecCount(known); i++) {
    if (known[i].id == id) return true;
  }
  return false;
}

// the spell's learner (a source id, 0 = the player); 0 when unknown
u32 SpellLearnedBy(u32 id)
{
  for (u32 i = 0; i < VecCount(known); i++) {
    if (known[i].id == id) return known[i].source;
  }
  return 0;
}

// concentration on the spell ended (any path — the effect-removal
// chokepoint calls this); the spell removes whatever its cast added
void SpellUnconcentrated(u32 spellId)
{
  Card *spell = FindSpell(spellId);
  if (spell) RunSpellCode(spell, CardCode(spell, hOnUnconcentrate));
}

// Learning is the spell's assignment: assigned-scope hooks register,
// onAdd fires. The entry records the learner (the current entity's
// source id — a savant's free spell, Spellcasting's picks — or 0 for
// the player's own scans), so revoking the learner forgets it.
void LearnSpell(u32 id)
{
  if (SpellKnown(id)) return;
  KnownSpell ks = { id, CurrentSourceId() };
  VecPush(known, ks);
  knownVersion++;
  Card *spell = FindSpell(id);
  if (spell) {
    RegisterCardHooks(spell, SCOPE_ASSIGNED, spell);
    RunSpellCode(spell, CardCode(spell, hOnAdd));
  }
  InvalidatePrepared();  // a learned cantrip joins the ready set
}

// <spellId> ^LearnSpell: add to the book (a no-op when known) — the
// statlang face of learning, for Spellcasting's setup picks
void TrapLearnSpell(CalcState *state)
{
  Assert(state->top >= 1);
  LearnSpell((u32)state->stack[--state->top]);
}

u32 NumSpells(void)
{
  return NumCardsOfType('S');
}

// the known list, for the save to iterate
u32 NumKnown(void) { return VecCount(known); }
u32 KnownSpellAt(u32 n) { Assert(n < VecCount(known)); return known[n].id; }
u32 KnownSourceAt(u32 n) { Assert(n < VecCount(known)); return known[n].source; }

Card *GetSpellAt(u32 n)
{
  return CardOfTypeAt('S', n);
}

Card *GetSpell(u32 id)
{
  Card *spell = FindCard('S', id);
  Assert(spell);
  return spell;
}

// prepared spells -------------------------------------------------------

/*
The prepared set is the union of every answer to the "preparedspells" hook
(see spells.h). The union is cached; InvalidatePrepared drops it when a
contributor changes — the user list here, a granted or revoked feature, or
an edited claim stat. Before Spellcasting is granted no callback answers,
so the union is empty; granting invalidates and the user list flows in.
*/

static u32 *prepared = 0;   // vec: the user-edited list
static u32 *unionIds = 0;   // vec: the collected union, while valid
static bool unionValid = false;
static u32 preparedVersion = 0;

u32 PreparedVersion(void)
{
  return preparedVersion;
}

u32 *UserPrepared(void)
{
  return prepared;
}

void InvalidatePrepared(void)
{
  unionValid = false;
  preparedVersion++;
}

static bool InUserList(u32 id)
{
  for (u32 i = 0; i < VecCount(prepared); i++) {
    if (prepared[i] == id) return true;
  }
  return false;
}

static bool InUnion(u32 id)
{
  for (u32 i = 0; i < VecCount(unionIds); i++) {
    if (unionIds[i] == id) return true;
  }
  return false;
}

/*
The union depends on whatever stats the callbacks reference (claim stats):
collection observes them, so editing a claim invalidates the cache without
the feature knowing anything about it.
*/
static u32 *unionDeps = 0;  // vec of observed stat ids

static void UnionStatChanged(void *ctx)
{
  InvalidatePrepared();
}

static void ObserveUnionDep(u32 id, void *ctx)
{
  for (u32 i = 0; i < VecCount(unionDeps); i++) {
    if (unionDeps[i] == id) return;
  }
  VecPush(unionDeps, id);
  ObserveStat(id, UnionStatChanged, &unionValid);
}

static bool InList(u32 *list, u32 id)
{
  for (u32 i = 0; i < VecCount(list); i++) {
    if (list[i] == id) return true;
  }
  return false;
}

static void CollectPrepared(void)
{
  u32 *oldUnion = unionIds;  // kept for the lifecycle diff below
  unionIds = 0;

  // re-derive the observed set; the callback set may have changed
  for (u32 i = 0; i < VecCount(unionDeps); i++) {
    UnobserveStat(unionDeps[i], &unionValid);
  }
  FreeVec(unionDeps);
  unionDeps = 0;

  // snapshot, like every firing: a callback may register or unregister
  HookSnap *snap = SnapshotHookVec(HashStr("preparedspells"));
  for (u32 n = 0; n < VecCount(snap); n++) {
    ScanSymbols(snap[n].code, ObserveUnionDep, nil);
    void *prev = SetCurrentEntity(snap[n].owner);  // claims are state
    CalcState st;
    InitCalcState(&st);
    st.pc = snap[n].code;
    Eval(&st);
    Assert(st.top == 1);
    i32 *ids = ClaimList(&st, st.stack[--st.top]);
    for (u32 i = 0; i < VecCount(ids); i++) {
      if (!InUnion((u32)ids[i])) VecPush(unionIds, (u32)ids[i]);
    }
    FreeVec(ids);
    FreeContext(&st);
    SetCurrentEntity(prev);
  }
  FreeVec(snap);
  unionValid = true;  // before the lifecycle: its code may query the set

  /*
  The recompute drives the prepare lifecycle: diff the new union against
  the old and fire the transitions. Membership is boolean, so a spell
  prepared by both the user list and a feature claim gets one window and
  no double-fire — only real transitions run. Leavers unwind first.
  */
  for (u32 i = 0; i < VecCount(oldUnion); i++) {
    if (InUnion(oldUnion[i])) continue;
    Card *spell = FindSpell(oldUnion[i]);  // empty claims put 0 in the union
    if (spell) {
      RunSpellCode(spell, CardCode(spell, hOnUnprepare));
      UnregisterCardHooks(spell, SCOPE_PREPARED, spell);
    }
  }
  for (u32 i = 0; i < VecCount(unionIds); i++) {
    if (InList(oldUnion, unionIds[i])) continue;
    Card *spell = FindSpell(unionIds[i]);
    if (spell) {
      RegisterCardHooks(spell, SCOPE_PREPARED, spell);
      RunSpellCode(spell, CardCode(spell, hOnPrepare));
    }
  }
  FreeVec(oldUnion);
}

bool SpellPrepared(u32 id)
{
  if (!unionValid) CollectPrepared();
  return InUnion(id);
}

// force the prepared union to recompute now, registering prepared-scope
// hooks — called after a boot seed or a save restore so an attack spell's
// listattacks offer is live before the spellbook is ever viewed
void EnsurePrepared(void)
{
  if (!unionValid) CollectPrepared();
}

bool SpellLocked(u32 id)
{
  return SpellPrepared(id) && !InUserList(id);
}

void PrepareSpell(u32 id)
{
  if (!SpellKnown(id)) return;  // the user list draws from the book
  if (InUserList(id) || SpellLocked(id)) return;
  VecPush(prepared, id);
  InvalidatePrepared();
}

void UnprepareSpell(u32 id)
{
  for (u32 i = 0; i < VecCount(prepared); i++) {
    if (prepared[i] == id) {
      VecDelete(prepared, i);
      InvalidatePrepared();
      return;
    }
  }
}

// Forget one spell — a remembered learn pick changed (a setup item's
// re-edit swapping a cantrip out). Unregisters its assigned hooks, drops
// it from the user prepared list, and invalidates the union.
void ForgetSpell(u32 id)
{
  for (u32 i = 0; i < VecCount(known); i++) {
    if (known[i].id != id) continue;
    Card *spell = FindSpell(id);
    if (spell) UnregisterCardHooks(spell, SCOPE_ASSIGNED, spell);
    VecDelete(known, i);
    knownVersion++;
    for (u32 n = 0; n < VecCount(prepared); n++) {
      if (prepared[n] == id) { VecDelete(prepared, n); break; }
    }
    InvalidatePrepared();
    return;
  }
}

// <minLevel> <maxLevel> ^Learned: how many spells in the level range the
// CURRENT entity learned — a setup row's remembered-check seed
// (Spellcasting's Cantrips, a savant's picks)
void TrapLearned(CalcState *state)
{
  Assert(state->top >= 2);
  i32 maxLevel = state->stack[--state->top];
  i32 minLevel = state->stack[--state->top];
  u32 source = CurrentSourceId();
  i32 count = 0;
  for (u32 i = 0; i < VecCount(known); i++) {
    if (known[i].source != source) continue;
    Card *spell = FindSpell(known[i].id);
    if (!spell) continue;
    i32 level = SpellLevel(spell);
    if (level >= minLevel && level <= maxLevel) count++;
  }
  state->stack[state->top++] = count;
}

// forget everything a learner added — its revoke's cascade (feature.c)
void ForgetSpellsBySource(u32 source)
{
  if (!source) return;
  for (u32 i = 0; i < VecCount(known); ) {
    if (known[i].source == source) ForgetSpell(known[i].id);
    else i++;
  }
}

/*
Forget the whole book — character creation's level-walk undo
(create_character.c). Unregisters each known spell's assigned hooks,
clears the user prepared list, and recomputes the union so the prepare
lifecycle unwinds cleanly; features contributing claims should be revoked
before the call.
*/
void ResetSpellbook(void)
{
  for (u32 i = 0; i < VecCount(known); i++) {
    Card *spell = FindSpell(known[i].id);
    if (spell) UnregisterCardHooks(spell, SCOPE_ASSIGNED, spell);
  }
  FreeVec(known);
  known = 0;
  knownVersion++;
  FreeVec(prepared);
  prepared = 0;
  InvalidatePrepared();
  EnsurePrepared();
}

// restore a known spell from a save (see save.c): register its assigned-scope
// hooks (no onAdd), and add it to the user prepared list if it was prepared.
// The prepared union recomputes lazily, registering its prepared-scope hooks.
void RestoreSpell(u32 id, bool isPrepared, u32 source)
{
  if (SpellKnown(id)) return;
  KnownSpell ks = { id, source };
  VecPush(known, ks);
  knownVersion++;
  Card *spell = FindSpell(id);
  if (spell) RegisterCardHooks(spell, SCOPE_ASSIGNED, spell);
  if (isPrepared) VecPush(prepared, id);
  InvalidatePrepared();  // restored cantrips join the ready set too
}

u32 NumPreparedOfKind(bool cantrips)
{
  u32 count = 0;
  for (u32 i = 0; i < VecCount(prepared); i++) {
    if (cantrips == (SpellLevel(GetSpell(prepared[i])) == 0)) count++;
  }
  return count;
}

// slots and casting -----------------------------------------------------

static char *SlotStatName(i16 level, bool used)
{
  static char name[16];
  char *cur = name;
  *cur++ = 'L';
  *cur++ = '0' + level;
  *cur = 0;  // StrCat appends at the terminator
  cur = StrCat(cur, used ? "SlotsUsed" : "Slots");
  *cur = 0;
  return name;
}

i32 SlotsAvailable(i16 level)
{
  if (!StatExists(SlotStatName(level, false))) return 0;
  if (!StatExists(SlotStatName(level, true))) return 0;
  i32 total = StatValue(SlotStatName(level, false));
  i32 usedCount = StatValue(SlotStatName(level, true));
  return Max(0, total - usedCount);
}

i32 SlotsTotal(i16 level)
{
  if (!StatExists(SlotStatName(level, false))) return 0;
  return StatValue(SlotStatName(level, false));
}

i32 SlotsUsed(i16 level)
{
  if (!StatExists(SlotStatName(level, true))) return 0;
  return StatValue(SlotStatName(level, true));
}

i16 MaxSlotLevel(void)
{
  i16 level = 0;
  while (level < 9 && StatExists(SlotStatName(level + 1, false))) level++;
  return level;
}

bool SpellCastable(Card *spell)
{
  i32 level = SpellLevel(spell);
  if (level == 0) return true;
  for (i16 n = (i16)level; n <= MaxSlotLevel(); n++) {
    if (SlotsAvailable(n) > 0) return true;
  }
  return false;
}

static i16 lastCastLevel = 0;
static bool castCancelled = false;

// the slot the most recent cast expended — how ^Cast reports the level
// after the offer's action has run
i16 LastCastLevel(void)
{
  return lastCastLevel;
}

// whether the most recent CastSpell was declined at its confirm gate —
// cleared by the cast flow before an offer's action runs, so a stale
// flag can't misreport an action that never reached CastSpell
bool LastCastCancelled(void)
{
  return castCancelled;
}

void ClearCastCancelled(void)
{
  castCancelled = false;
}

void CastSpell(Card *spell, i16 slotLevel)
{
  i32 level = SpellLevel(spell);
  castCancelled = false;

  // slotLevel > 0 expends that slot; 0 is a free cast at the spell's own
  // level; < 0 is a free cast at an explicit level (a Spell Scroll written
  // above the spell's base level: -N casts at level N). A free cast expends
  // nothing and reports 0 to "spellcast", so slot-triggered riders (Expert
  // Divination, Arcane Recovery gates) never fire on it.
  i32 castLevel = slotLevel > 0 ? slotLevel
      : slotLevel < 0 ? Max((i32)-slotLevel, level)
      : level;
  i16 slotUsed = slotLevel > 0 ? slotLevel : 0;

  // a Verbal component against a stopped tongue: confirm before anything
  // expends — the gate sits ahead of the slot, the "spellcast" hook, and
  // onuse, so declining cancels the whole cast (design.md "The
  // Spellbook"). Mute conditions delta the CantSpeak counter.
  if ((SpellAttrs(spell) & SPELL_V) && StatValue("CantSpeak") > 0) {
    if (!RunConfirm("Verbal component - you can't speak!", "Cast", "Don't Cast")) {
      castCancelled = true;
      return;
    }
  }

  // a Concentration cast replaces any concentration in force — the classic
  // table loss, so it confirms at the same gate, naming what breaks
  // (design.md "Concentration"). ^NoConcentration upcasts still replace,
  // so the confirm is right for them too.
  u32 concSpell = (SpellAttrs(spell) & SPELL_CONC) ? ConcentratingOn() : 0;
  if (concSpell) {
    static char msg[64];
    msg[0] = 0;
    char *cur = StrCat(msg, "Breaks concentration on ");
    *cur = 0;  // StrCat appends at the terminator
    cur = StrCat(cur, GetString(concSpell));
    *cur = 0;
    if (!RunConfirm(msg, "Cast", "Don't Cast")) {
      castCancelled = true;
      return;
    }
  }
  // An UNPREPARED leveled spell cast from a slot confirms first — the
  // table judgment call (a scroll copied mid-rest, a DM allowance) is
  // allowed, not silently blocked. Level-0 casts are exempt: rituals
  // are legitimately unprepared, cantrips and free casts are ready.
  if (level > 0 && slotLevel > 0 && !SpellPrepared(spell->id)) {
    static char msg[48];
    msg[0] = 0;
    char *cur = StrCat(msg, GetString(spell->id));
    *cur = 0;  // StrCat appends at the terminator
    cur = StrCat(cur, " isn't prepared!");
    *cur = 0;
    if (!RunConfirm(msg, "Cast", "Don't Cast")) {
      castCancelled = true;
      return;
    }
  }

  // a free cast (slotLevel <= 0) expends nothing
  if (level > 0 && slotLevel > 0) {
    Assert(slotLevel >= (i16)level && SlotsAvailable(slotLevel) > 0);
    Stat *usedStat = GetStat(SlotStatName(slotLevel, true));
    UpdateStat(usedStat, usedStat->value + usedStat->adj + 1);
  }
  lastCastLevel = (i16)castLevel;
  FireHook2("spellcast", spell->id, slotUsed);

  // the C and E attributes' automatic bookkeeping, before onuse so the
  // spell's code can react to it — ^NoConcentration drops the row just
  // installed here, a differently-named row omits E and adds its own.
  // Concentration installs first (replacing any in force, already
  // confirmed above); then the ongoing-spell row.
  if (SpellAttrs(spell) & SPELL_CONC) Concentrate(spell->id);
  if (SpellAttrs(spell) & SPELL_EFFECT) ApplySpellEffect(spell->id, castLevel);

  // the spell's own behavior: onuse runs on every cast, from any entry
  // point, with the effective level (a free cast is cast at spell level,
  // or a scroll's written level)
  char *onUse = CardCode(spell, hOnUse);
  if (onUse) {
    RunSpellCode1(spell, onUse, castLevel);
  }
}

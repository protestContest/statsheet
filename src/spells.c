#include "spells.h"
#include "calc.h"
#include "hooks.h"
#include "kit.h"
#include "stats.h"
#include "save.h"

// records point directly into the packed resource; lifecycle expressions
// are offsets into it (the record format in tools/rmake pack_spells.c)
static Spell *spellList = 0;
static u32 numSpells = 0;
static u8 *spellsBase = 0;

char *SpellCode(u32 offset)
{
  return offset ? (char*)(spellsBase + offset) : nil;
}

Spell *FindSpell(u32 id)  // as GetSpell, nil for ids not in the DB
{
  for (u32 i = 0; i < numSpells; i++) {
    if (spellList[i].id == id) return &spellList[i];
  }
  return nil;
}

// the entity when it's a spell record — one link of the kind chain
Spell *SpellForEntity(void *entity)
{
  for (u32 i = 0; i < numSpells; i++) {
    if (&spellList[i] == (Spell*)entity) return &spellList[i];
  }
  return nil;
}

// lifecycle expressions run with the spell record as the current entity
static void RunSpellCode(Spell *spell, char *code)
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
static void RunSpellCode1(Spell *spell, char *code, i32 arg)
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

// starter loadouts, until the known and prepared lists persist in the save
static char *seedKnown[] = {
  "Alarm", "Arcane Eye", "Augury", "Banishment", "Clairvoyance",
  "Comprehend Languages", "Counterspell", "Detect Magic", "Detect Thoughts",
  "Dimension Door", "Dispel Magic", "Faithful Hound", "Feather Fall",
  "Guidance", "Healing Word", "Hold Person", "Identify", "Invisibility",
  "Locate Creature", "Locate Object", "Mage Hand", "Magic Mouth",
  "Magic Weapon", "Mending", "Mind Spike", "Resistance", "See Invisibility",
  "Sending", "Shield", "Sleep", "Thunderwave", "Tongues", "Witch Bolt",
};

static char *seedPrepared[] = {
  "Mage Hand", "Guidance", "Mending",
  "Detect Magic", "Shield", "Sleep", "Augury", "Hold Person",
  "Invisibility", "Counterspell", "Dimension Door",
};

void InitSpells(void)
{
  u8 *data = GetResource("Spells");
  spellsBase = data;
  numSpells = *((u32*)data);
  spellList = (Spell*)(data + sizeof(u32));

  if (HasSave()) return;  // a saved game restores the known/prepared lists
  for (u32 i = 0; i < ArrayCount(seedKnown); i++) {
    LearnSpell(HashStr(seedKnown[i]));
  }
  for (u32 i = 0; i < ArrayCount(seedPrepared); i++) {
    PrepareSpell(HashStr(seedPrepared[i]));
  }
}

// known spells -----------------------------------------------------------

/*
The spellbook's contents: the database carries every wizard spell, and the
known list tracks which are in the character's book. Scanning a spell card
learns it — LearnSpell has no other caller by design; the list is seeded
above until it persists in the save.
*/
static u32 *known = 0;  // vec of spell ids
static u32 knownVersion = 0;

u32 KnownVersion(void)
{
  return knownVersion;
}

bool SpellKnown(u32 id)
{
  for (u32 i = 0; i < VecCount(known); i++) {
    if (known[i] == id) return true;
  }
  return false;
}

// concentration on the spell ended (any path — the effect-removal
// chokepoint calls this); the spell removes whatever its cast added
void SpellUnconcentrated(u32 spellId)
{
  Spell *spell = FindSpell(spellId);
  if (spell) RunSpellCode(spell, SpellCode(spell->onUnconcentrate));
}

// scoped hooks: register/unregister a spell's declared hooks for one scope,
// owned by the spell record. The runtime opens the `prepared` window at
// prepare and the `assigned` window at learn (design.md "Hooks"). Almost
// all spell hooks are prepared-scope (a listattacks offer live while
// prepared); assigned-scope would fire while merely learned.
static void RegisterSpellHooks(Spell *spell, u32 scope)
{
  SpellHook *hooks = (SpellHook*)(spellsBase + spell->hooksOff);
  for (u32 i = 0; i < spell->numHooks; i++) {
    if (hooks[i].scope == scope) {
      RegisterOwnedHookId(hooks[i].name, (u8*)SpellCode(hooks[i].code), spell);
    }
  }
}

static void UnregisterSpellHooks(Spell *spell, u32 scope)
{
  SpellHook *hooks = (SpellHook*)(spellsBase + spell->hooksOff);
  for (u32 i = 0; i < spell->numHooks; i++) {
    if (hooks[i].scope == scope) {
      UnregisterOwnedHookId(hooks[i].name, (u8*)SpellCode(hooks[i].code), spell);
    }
  }
}

// learning is the spell's assignment: assigned-scope hooks register, onAdd fires
void LearnSpell(u32 id)
{
  if (SpellKnown(id)) return;
  VecPush(known, id);
  knownVersion++;
  Spell *spell = FindSpell(id);
  if (spell) {
    RegisterSpellHooks(spell, SCOPE_ASSIGNED);
    RunSpellCode(spell, SpellCode(spell->onAdd));
  }
}

u32 NumSpells(void)
{
  return numSpells;
}

// the known list, for the save to iterate
u32 NumKnown(void) { return VecCount(known); }
u32 KnownSpellAt(u32 n) { Assert(n < VecCount(known)); return known[n]; }

Spell *GetSpellAt(u32 n)
{
  Assert(n < numSpells);
  return &spellList[n];
}

Spell *GetSpell(u32 id)
{
  for (u32 i = 0; i < numSpells; i++) {
    if (spellList[i].id == id) return &spellList[i];
  }
  Assert(false);
  return 0;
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
    Spell *spell = FindSpell(oldUnion[i]);  // empty claims put 0 in the union
    if (spell) {
      RunSpellCode(spell, SpellCode(spell->onUnprepare));
      UnregisterSpellHooks(spell, SCOPE_PREPARED);
    }
  }
  for (u32 i = 0; i < VecCount(unionIds); i++) {
    if (InList(oldUnion, unionIds[i])) continue;
    Spell *spell = FindSpell(unionIds[i]);
    if (spell) {
      RegisterSpellHooks(spell, SCOPE_PREPARED);
      RunSpellCode(spell, SpellCode(spell->onPrepare));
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

// restore a known spell from a save (see save.c): register its assigned-scope
// hooks (no onAdd), and add it to the user prepared list if it was prepared.
// The prepared union recomputes lazily, registering its prepared-scope hooks.
void RestoreSpell(u32 id, bool isPrepared)
{
  if (SpellKnown(id)) return;
  VecPush(known, id);
  knownVersion++;
  Spell *spell = FindSpell(id);
  if (spell) RegisterSpellHooks(spell, SCOPE_ASSIGNED);
  if (isPrepared) {
    VecPush(prepared, id);
    InvalidatePrepared();
  }
}

u32 NumPreparedOfKind(bool cantrips)
{
  u32 count = 0;
  for (u32 i = 0; i < VecCount(prepared); i++) {
    Spell *spell = GetSpell(prepared[i]);
    if (cantrips == (spell->level == 0)) count++;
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

i16 MaxSlotLevel(void)
{
  i16 level = 0;
  while (level < 9 && StatExists(SlotStatName(level + 1, false))) level++;
  return level;
}

bool SpellCastable(Spell *spell)
{
  if (spell->level == 0) return true;
  for (i16 n = spell->level; n <= MaxSlotLevel(); n++) {
    if (SlotsAvailable(n) > 0) return true;
  }
  return false;
}

static i16 lastCastLevel = 0;

// the slot the most recent cast expended — how ^Cast reports the level
// after the offer's action has run
i16 LastCastLevel(void)
{
  return lastCastLevel;
}

void CastSpell(Spell *spell, i16 slotLevel)
{
  // slotLevel 0 for a leveled spell is a free cast: nothing expended
  if (spell->level > 0 && slotLevel > 0) {
    Assert(slotLevel >= (i16)spell->level && SlotsAvailable(slotLevel) > 0);
    Stat *usedStat = GetStat(SlotStatName(slotLevel, true));
    UpdateStat(usedStat, usedStat->value + usedStat->adj + 1);
  }
  lastCastLevel = slotLevel;
  FireHook2("spellcast", spell->id, slotLevel);

  // the spell's own behavior: onUse runs on every cast, from any entry
  // point, with the effective level (a free cast is cast at spell level)
  if (spell->onUse) {
    RunSpellCode1(spell, SpellCode(spell->onUse),
        Max((i32)slotLevel, (i32)spell->level));
  }
}

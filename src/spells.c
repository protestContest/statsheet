#include "spells.h"
#include "feature.h"
#include "instance.h"
#include "context.h"
#include "calc.h"
#include "effect.h"
#include "hooks.h"
#include "kit.h"
#include "stats.h"
#include "ui.h"
#include "save.h"
#include "views.h"

// spell records are 'S' cards in the resident card layer (card.c); the
// attribute-name hashes below are what the accessors read by
static u32 hLevel, hFlags, hSchool, hTime, hRange, hDuration;
static u32 hOnAdd, hOnRemove, hOnUse;

Card *FindSpell(u32 id)  // as GetSpell, nil for ids not in the DB
{
  return FindCard('S', id);
}

// the entity's spell: a learned spell's instance, or the spell card itself
// (a cast's code runs as the card)
Card *SpellForEntity(void *entity)
{
  Instance *inst = InstanceForEntity(entity);
  if (inst) return inst->def->type == 'S' ? inst->def : nil;
  for (u32 i = 0; i < NumCardsOfType('S'); i++) {
    Card *c = CardOfTypeAt('S', i);
    if (c == (Card*)entity) return c;
  }
  return nil;
}

// 0-9 whatever a (scanned) card claims: the slot tables index by it
i32 SpellLevel(Card *spell)
{
  i32 level = CardInt(spell, hLevel, 0);
  return level < 0 ? 0 : level > 9 ? 9 : level;
}
u32 SpellAttrs(Card *spell)    { return (u32)CardInt(spell, hFlags, 0); }
u32 SpellSchool(Card *spell)   { return CardStringHash(spell, hSchool); }
u32 SpellTime(Card *spell)     { return CardStringHash(spell, hTime); }
u32 SpellRange(Card *spell)    { return CardStringHash(spell, hRange); }
u32 SpellDuration(Card *spell) { return CardStringHash(spell, hDuration); }

void InitSpells(void)
{
  hLevel = HashStr("level");
  hFlags = HashStr("flags");
  hSchool = HashStr("school");
  hTime = HashStr("time");
  hRange = HashStr("range");
  hDuration = HashStr("duration");
  hOnAdd = HashStr("onadd");
  hOnRemove = HashStr("onremove");
  hOnUse = HashStr("onuse");

}

// known spells -----------------------------------------------------------

/*
The spellbook's contents: the database carries every wizard spell, and the
store's 'S' instances are the character's book. Scanning a spell card
learns it (LearnSpell), and the save restores it per character. A learned
spell's Source is its learner (0 for the player), so revoking the learner
forgets it.
*/
static u32 knownVersion = 0;

u32 KnownVersion(void)
{
  return knownVersion;
}

// the live learned instance of the spell, or nil
static Instance *KnownInstance(u32 id)
{
  u32 n = NumOfKind('S');
  for (u32 i = 0; i < n; i++) {
    Instance *inst = NthOfKind('S', i);
    if (inst->def->id == id && !inst->removing) return inst;
  }
  return nil;
}

bool SpellKnown(u32 id)
{
  return KnownInstance(id) != nil;
}

// the spell's learner (a source id, 0 = the player); 0 when unknown
u32 SpellLearnedBy(u32 id)
{
  Instance *inst = KnownInstance(id);
  return inst ? inst->source : 0;
}

// Learning is the spell's assignment: assigned-scope hooks register,
// onAdd fires. The entry records the learner (the current entity's
// source id — a savant's free spell, Spellcasting's picks — or 0 for
// the player's own scans), so revoking the learner forgets it. A spell an
// item learns belongs to nobody, so it outlasts the item (a scroll copied
// into a spellbook).
void LearnSpell(u32 id, u32 ability)
{
  Card *spell = FindSpell(id);
  if (!spell || SpellKnown(id)) return;  // an unknown id has nothing to learn
  Instance *learner = InstanceById(CurrentSourceId());
  u32 source = learner && learner->def->type == 'I' ? 0 : CurrentSourceId();
  Instance *inst = NewInstance(spell, ability, source);
  knownVersion++;
  RegisterCardHooks(spell, SCOPE_ASSIGNED, inst);
  RunInstanceCode(inst, CardCode(spell, hOnAdd));
  FillPools(inst);
  InvalidatePrepared();  // a learned cantrip joins the ready set
}


u32 NumSpells(void)
{
  return NumCardsOfType('S');
}

// the known list, in learn order
u32 NumKnown(void) { return NumOfKind('S'); }
u32 KnownSpellAt(u32 n) { return NthOfKind('S', n)->def->id; }

// the learned spell's instance id, or 0 when it isn't known
u32 SpellInstance(u32 spellId)
{
  Instance *inst = KnownInstance(spellId);
  return inst ? inst->id : 0;
}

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
The prepared set is your own prepared list, the cantrips you know, and every
answer to the "spells.prepared" hook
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

// a collection in progress isn't restarted from inside itself; an
// invalidation during it (a lifecycle edge changing a claim) asks for
// another pass once it finishes
static bool collecting = false;
static bool invalidatedWhileCollecting = false;

void InvalidatePrepared(void)
{
  unionValid = false;
  preparedVersion++;
  if (collecting) invalidatedWhileCollecting = true;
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

static void CollectOnce(void);

static void CollectPrepared(void)
{
  if (collecting) return;  // readers see the union so far
  collecting = true;
  for (u32 pass = 0; pass < 4; pass++) {
    invalidatedWhileCollecting = false;
    CollectOnce();
    if (!invalidatedWhileCollecting) break;
  }
  collecting = false;
}

static void CollectOnce(void)
{
  u32 *oldUnion = unionIds;  // kept for the lifecycle diff below
  unionIds = 0;

  // re-derive the observed set; the callback set may have changed
  for (u32 i = 0; i < VecCount(unionDeps); i++) {
    UnobserveStat(unionDeps[i], &unionValid);
  }
  FreeVec(unionDeps);
  unionDeps = 0;

  // your own prepared list and the cantrips you know (known, not prepared),
  // then the features' always-prepared spells
  for (u32 i = 0; i < VecCount(prepared); i++) {
    if (!InUnion(prepared[i])) VecPush(unionIds, prepared[i]);
  }
  for (u32 i = 0; i < NumKnown(); i++) {
    u32 id = KnownSpellAt(i);
    if (SpellLevel(GetSpell(id)) == 0 && !InUnion(id)) VecPush(unionIds, id);
  }
  // snapshot, like every firing: a callback may register or unregister
  u32 hookId = HashStr("spells.prepared");
  HookSnap *snap = SnapshotHookVec(hookId);
  for (u32 n = 0; n < VecCount(snap); n++) {
    if (!HookStillLive(hookId, snap[n].code, snap[n].owner)) continue;
    ScanSymbols(snap[n].code, ObserveUnionDep, nil);
    void *prev = SetCurrentEntity(snap[n].owner);  // claims are state
    CalcState st;
    InitCalcState(&st);
    st.pc = snap[n].code;
    Eval(&st);
    Assert(st.top == 1);
    Assert(st.auxTop == 0);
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
    if (spell) UnregisterCardHooks(spell, SCOPE_PREPARED, spell);
  }
  for (u32 i = 0; i < VecCount(unionIds); i++) {
    if (InList(oldUnion, unionIds[i])) continue;
    Card *spell = FindSpell(unionIds[i]);
    if (spell) RegisterCardHooks(spell, SCOPE_PREPARED, spell);
  }
  FreeVec(oldUnion);
}

/*
The spells a hook's cards list, together (vec; the caller frees): spells.show
(listed with the prepared ones) and spells.hide (left out of them).
*/
u32 *HookSpells(char *hook)
{
  u32 *found = 0;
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
    i32 *ids = ClaimList(&st, st.stack[--st.top]);
    for (u32 i = 0; i < VecCount(ids); i++) {
      if (!InList(found, (u32)ids[i])) VecPush(found, (u32)ids[i]);
    }
    FreeVec(ids);
    FreeContext(&st);
    SetCurrentEntity(prev);
  }
  FreeVec(snap);
  return found;
}

bool SpellPrepared(u32 id)
{
  if (!unionValid) CollectPrepared();
  return InUnion(id);
}

// the prepared union itself (vec of ids), for a reader that checks many
u32 *PreparedUnion(void)
{
  if (!unionValid) CollectPrepared();
  return unionIds;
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

static void Unprepare(u32 id)
{
  for (u32 n = 0; n < VecCount(prepared); n++) {
    if (prepared[n] == id) { VecDelete(prepared, n); return; }
  }
}

// two-phase (model.md "Execution rules"): its onremove, then it leaves the
// user prepared list and the store
void RemoveSpellInstance(Instance *inst)
{
  if (inst->removing) return;
  inst->removing = true;
  u32 id = inst->def->id;
  RunInstanceCode(inst, CardCode(inst->def, hOnRemove));
  FinishRemove(inst);
  Unprepare(id);
  knownVersion++;
  InvalidatePrepared();
}

// Forget one spell — a remembered learn pick changed (a setup item's
// re-edit swapping a cantrip out)
void ForgetSpell(u32 id)
{
  Instance *inst = KnownInstance(id);
  if (inst) RemoveSpellInstance(inst);
}

/*
Forget the whole book — character creation's level-walk undo
(create_character.c). The prepared union recomputes, so the prepare
lifecycle unwinds cleanly; features contributing claims should be revoked
before the call.
*/
void ResetSpellbook(void)
{
  for (bool more = true; more; ) {
    more = false;
    for (u32 i = 0; i < NumInstances(); i++) {
      if (InstanceAt(i)->def->type == 'S' && !InstanceAt(i)->removing) {
        RemoveSpellInstance(InstanceAt(i));
        more = true;
        break;
      }
    }
  }
  FreeVec(prepared);
  prepared = 0;
  InvalidatePrepared();
  EnsurePrepared();
}

// a restored spell (save.c): its assigned-scope hooks (no onadd), and the
// user prepared list when it was prepared. The prepared union recomputes
// lazily, registering its prepared-scope hooks.
void RestoreSpell(Instance *inst)
{
  knownVersion++;
  RegisterCardHooks(inst->def, SCOPE_ASSIGNED, inst);
  if (inst->flags & INST_PREPARED) {
    VecPush(prepared, inst->def->id);
    inst->flags &= ~INST_PREPARED;  // the list holds it from here
  }
  InvalidatePrepared();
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
  if (level == 0) return SpellPrepared(spell->id);  // known, or always prepared
  if (!SpellPrepared(spell->id)) return false;
  for (i16 n = (i16)level; n <= MaxSlotLevel(); n++) {
    if (SlotsAvailable(n) > 0) return true;
  }
  return false;
}

bool ExpendSlot(i16 level)
{
  if (level < 1 || level > 9 || SlotsAvailable(level) <= 0) {
    Alert("No spell slot of that level left");
    return false;
  }
  Stat *used = GetStat(SlotStatName(level, true));
  UpdateStat(used, StatEffective(used) + 1);
  return true;
}

// materials -----------------------------------------------------------------

static char *SkipBlank(char *p) { while (*p == ' ') p++; return p; }

static bool StrStartsWith(char *s, char *prefix)
{
  while (*prefix) if (*s++ != *prefix++) return false;
  return true;
}

// `name price [consumed]`, up to the end of the option
static char *ParseOption(char *p, MaterialOption *o)
{
  p = SkipBlank(p);
  u32 n = 0;
  while (*p && !(*p >= '0' && *p <= '9') && *p != ',' && n < sizeof o->name - 1) o->name[n++] = *p++;
  while (n && o->name[n - 1] == ' ') n--;
  o->name[n] = 0;
  while (*p && !(*p >= '0' && *p <= '9') && *p != ',') p++;  // a long name's rest
  while (*p >= '0' && *p <= '9') o->price = o->price*10 + (*p++ - '0');
  p = SkipBlank(p);
  if (StrStartsWith(p, "consumed")) { o->consumed = true; p += 8; }
  return SkipBlank(p);
}

bool MaterialOf(Card *spell, Material *m)
{
  *m = (Material){0};
  char *p = CardCode(spell, HashStr("material"));
  if (!p) return false;
  while (*(p = SkipBlank(p)) && m->numParts < ArrayCount(m->parts)) {
    MaterialPart *part = &m->parts[m->numParts++];
    for (;;) {
      MaterialOption o = {0};
      p = ParseOption(p, &o);
      if (part->numOptions < ArrayCount(part->options)) part->options[part->numOptions++] = o;
      if (StrStartsWith(p, "or ")) { p += 3; continue; }
      break;
    }
    while (*p && *p != ',') p++;
    if (*p == ',') p++;
  }
  return m->numParts > 0;
}

void DescribePart(MaterialPart *part, char *out, u32 size)
{
  char *end = out + size - 1;
  char *c = out;
  *c = 0;
  for (u32 k = 0; k < part->numOptions; k++) {
    MaterialOption *o = &part->options[k];
    bool samePrice = k + 1 < part->numOptions && part->options[k + 1].price == o->price
                     && part->options[k + 1].consumed == o->consumed;
    c = StrAppend(c, end, o->name);
    if (samePrice) { c = StrAppend(c, end, " or "); continue; }  // "Jewel or Pearl worth 1000+ GP"
    if (o->price) {
      c = StrAppend(c, end, " worth ");
      c = NumToString(o->price, c);
      c = StrAppend(c, end, "+ GP");
    }
    if (o->consumed) c = StrAppend(c, end, " (consumed)");
    if (k + 1 < part->numOptions) c = StrAppend(c, end, " or ");
  }
  *c = 0;
}

void DescribeMaterial(Material *m, char *out, u32 size)
{
  char *end = out + size - 1;
  char *c = out;
  *c = 0;
  for (u32 i = 0; i < m->numParts; i++) {
    if (i) c = StrAppend(c, end, ", ");
    DescribePart(&m->parts[i], c, (u32)(end - c) + 1);
    while (*c) c++;
  }
}

// spellbook traps (guide §H.7) --------------------------------------------

#define Pop(state) ((state)->stack[--(state)->top])
#define Push(state, v) do { Assert((state)->top < ArrayCount((state)->stack)); \
  (state)->stack[(state)->top++] = (v); } while (0)

// ^Spells -- list: every spell, by level then name
void TrapSpells(CalcState *state)
{
  i32 *ids = 0;
  VecMakeRoom(ids, NumSpells());
  for (u32 i = 0; i < NumSpells(); i++) VecPush(ids, (i32)GetSpellAt(i)->id);
  u32 list = AddList(state, ids);
  Push(state, (i32)list);
}

// the spell's class lists: its `classes`, else the built-in table
static i32 *SpellClasses(Card *spell)
{
  i32 *list = 0;
  u32 n = 0;
  i32 *keyed = CardList(spell, HashStr("classes"), &n);
  for (u32 i = 0; i < n; i++) VecPush(list, keyed[i]);
  if (!keyed) {
    static const char *classes[] = {"Cleric", "Druid", "Wizard"};
    for (u32 i = 0; i < ArrayCount(classes); i++) {
      u32 hash = HashStr((char*)classes[i]);
      if (SpellInClass(hash, spell->id)) VecPush(list, (i32)hash);
    }
  }
  VecMakeRoom(list, 1);
  return list;
}

// spell field ^SpellInfo -- value
void TrapSpellInfo(CalcState *state)
{
  Assert(state->top >= 2);
  u32 field = (u32)Pop(state);
  u32 id = (u32)Pop(state);
  Card *spell = FindSpell(id);
  i32 v = 0;
  if (!spell) {
    v = 0;
  } else if (field == HashStr("level")) {
    v = SpellLevel(spell);
  } else if (field == HashStr("school")) {
    v = (i32)SpellSchool(spell);
  } else if (field == HashStr("time")) {
    v = (i32)SpellTime(spell);
  } else if (field == HashStr("duration")) {
    v = (i32)SpellDuration(spell);
  } else if (field == HashStr("flags")) {
    v = (i32)SpellAttrs(spell);
  } else if (field == HashStr("classes")) {
    v = (i32)AddList(state, SpellClasses(spell));
  } else if (field == HashStr("known")) {
    v = SpellKnown(id);
  } else if (field == HashStr("prepared")) {
    v = SpellPrepared(id);  // your list or always prepared
  } else if (field == HashStr("castable")) {
    v = SpellCastable(spell);
  } else {
    AssertMsg(false, "unknown spell field");
  }
  Push(state, v);
}

/*
text ^Rounds -- n: a time's length in rounds (guide §C.3: an integer and a
unit, sec, min, hr, day or rnd; a round is 6 seconds), 0 for a keyword
("Inst", "Action") or nothing
*/
i32 TimeRounds(u32 text)
{
  char *s = text ? LookupString(text) : nil;
  if (!s || *s < '0' || *s > '9') return 0;
  i32 n = 0;
  while (*s >= '0' && *s <= '9') n = n*10 + (*s++ - '0');
  if (*s++ != ' ') return 0;
  if (StrEq(s, "rnd")) return n;
  if (StrEq(s, "sec")) return (n + 5) / 6;
  if (StrEq(s, "min")) return n * 10;
  if (StrEq(s, "hr")) return n * 600;
  if (StrEq(s, "day")) return n * 14400;
  return 0;
}

void TrapRounds(CalcState *state)
{
  Assert(state->top >= 1);
  u32 text = (u32)Pop(state);
  Push(state, TimeRounds(text));
}

/*
{key value …} ^SpellQuery -- list: the spells matching every key, in
database order (level, then name), checked here without building a list
per spell (card authoring.md §H.7). Keys: level, minlevel, maxlevel, class,
school, time, known, prepared, castable, ritual. A key given more than once
matches any of its values ("school" "Illusion" "school" "Necromancy");
different keys must all match. `also` takes a list of spells included
whatever the rest says (a picker's current picks).
*/
typedef struct { u32 key; i32 value; } Condition;

static bool OnClassList(Card *spell, u32 cls)
{
  u32 n = 0;
  i32 *classes = CardList(spell, HashStr("classes"), &n);
  if (!classes) return SpellInClass(cls, spell->id);
  for (u32 i = 0; i < n; i++) if ((u32)classes[i] == cls) return true;
  return false;
}

static bool Meets(Card *spell, u32 key, i32 v)
{
  if (key == HashStr("level")) return SpellLevel(spell) == v;
  if (key == HashStr("minlevel")) return SpellLevel(spell) >= v;
  if (key == HashStr("maxlevel")) return SpellLevel(spell) <= v;
  if (key == HashStr("class")) return OnClassList(spell, (u32)v);
  if (key == HashStr("school")) return SpellSchool(spell) == (u32)v;
  if (key == HashStr("time")) return SpellTime(spell) == (u32)v;
  if (key == HashStr("known")) return SpellKnown(spell->id) == (v != 0);
  if (key == HashStr("prepared")) return SpellPrepared(spell->id) == (v != 0);
  if (key == HashStr("castable")) return SpellCastable(spell) == (v != 0);
  if (key == HashStr("ritual")) return ((SpellAttrs(spell) & SPELL_RITUAL) != 0) == (v != 0);
  return true;
}

static bool KnownQueryKey(u32 key)
{
  static const char *keys[] = {"level", "minlevel", "maxlevel", "class", "school", "time",
                               "known", "prepared", "castable", "ritual"};
  for (u32 i = 0; i < ArrayCount(keys); i++) if (HashStr((char*)keys[i]) == key) return true;
  return false;
}

void TrapSpellQuery(CalcState *state)
{
  Assert(state->top >= 1);
  i32 *query = GetList(state, Pop(state));
  Condition conds[16];
  u32 numConds = 0;
  i32 *also = nil;
  for (u32 i = 0; i + 1 < VecCount(query); i += 2) {
    u32 key = (u32)query[i];
    if (key == HashStr("also")) { also = GetList(state, query[i + 1]); continue; }
    if (!KnownQueryKey(key)) { Alert("^SpellQuery: unknown key"); continue; }
    if (numConds < ArrayCount(conds)) conds[numConds++] = (Condition){key, query[i + 1]};
  }
  i32 *found = 0;
  VecMakeRoom(found, 1);
  for (u32 s = 0; s < NumSpells(); s++) {
    Card *spell = GetSpellAt(s);
    bool ok = true;
    // each key: any of its values; every key must hold
    for (u32 c = 0; c < numConds && ok; c++) {
      bool seen = false, any = false;
      for (u32 k = 0; k < c; k++) seen = seen || conds[k].key == conds[c].key;
      if (seen) continue;  // checked with the key's first value
      for (u32 k = c; k < numConds && !any; k++) {
        if (conds[k].key == conds[c].key) any = Meets(spell, conds[k].key, conds[k].value);
      }
      ok = any;
    }
    for (u32 a = 0; !ok && a < VecCount(also); a++) ok = (u32)also[a] == spell->id;
    if (ok) VecPush(found, (i32)spell->id);
  }
  Push(state, (i32)AddList(state, found));
}

// level ^SlotsLeft -- n: unspent slots of that level
void TrapSlotsLeft(CalcState *state)
{
  Assert(state->top >= 1);
  i16 level = (i16)Pop(state);
  Push(state, level >= 1 && level <= 9 ? SlotsAvailable(level) : 0);
}

// n level ^RestoreSlots: regain n slots of that level, capped at its total
void TrapRestoreSlots(CalcState *state)
{
  Assert(state->top >= 2);
  i16 level = (i16)Pop(state);
  i32 n = Pop(state);
  if (level < 1 || level > 9 || n <= 0 || !StatExists(SlotStatName(level, true))) return;
  Stat *used = GetStat(SlotStatName(level, true));
  UpdateStat(used, Max(0, StatEffective(used) - n));
}

// ability list ^LearnSpells: learn each, owned by Self, with the ability
// (0 = the class's) as its variant; known spells are no-ops
void TrapLearnSpells(CalcState *state)
{
  Assert(state->top >= 2);
  i32 *ids = GetList(state, (u32)Pop(state));
  u32 ability = (u32)Pop(state);
  for (u32 i = 0; i < VecCount(ids); i++) LearnSpell((u32)ids[i], ability);
}

// list ^ForgetSpells: forget the ones Self learned; another source's copy
// (the class's own) stays
void TrapForgetSpells(CalcState *state)
{
  Assert(state->top >= 1);
  i32 *ids = GetList(state, (u32)Pop(state));
  u32 self = CurrentSourceId();
  for (u32 i = 0; i < VecCount(ids); i++) {
    Instance *inst = KnownInstance((u32)ids[i]);
    if (inst && inst->source == self) RemoveSpellInstance(inst);
  }
}

void TrapPrepareSpells(CalcState *state)
{
  Assert(state->top >= 1);
  i32 *ids = GetList(state, (u32)Pop(state));
  for (u32 i = 0; i < VecCount(ids); i++) PrepareSpell((u32)ids[i]);
}

void TrapUnprepareSpells(CalcState *state)
{
  Assert(state->top >= 1);
  i32 *ids = GetList(state, (u32)Pop(state));
  for (u32 i = 0; i < VecCount(ids); i++) UnprepareSpell((u32)ids[i]);
}

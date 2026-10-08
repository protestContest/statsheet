#include "stats.h"
#include "context.h"
#include "calc.h"
#include "kit.h"

static HashMap statMap = EmptyHashMap;
static Stat *statList = 0;

typedef struct {
  u32 id;
  StatObserver fn;
  void *ctx;
} StatWatch;

static StatWatch *watches = 0;

static void StatUpdated(Stat *stat);

void ObserveStat(u32 id, StatObserver fn, void *ctx)
{
  StatWatch watch;
  watch.id = id;
  watch.fn = fn;
  watch.ctx = ctx;
  VecPush(watches, watch);
}

void UnobserveStat(u32 id, void *ctx)
{
  for (u32 i = 0; i < VecCount(watches); i++) {
    if (watches[i].id == id && watches[i].ctx == ctx) {
      VecDelete(watches, i);
      return;
    }
  }
}

static void NotifyStat(Stat *stat)
{
  for (u32 i = 0; i < VecCount(watches); i++) {
    if (watches[i].id == stat->id) watches[i].fn(watches[i].ctx);
  }
}

void AddStat(Stat *stat)
{
  VecPush(statList, *stat);
  HashMapSet(&statMap, stat->id, VecCount(statList)-1);
}

void DefineStat(char *name, i32 value)
{
  u32 id = HashStr(name);
  AssertMsg(!HashMapContains(&statMap, id), name);

  Stat stat;
  stat.id = id;
  stat.value = value;
  stat.adj = 0;
  stat.calc = nil;
  stat.numDeps = 0;
  stat.deps = nil;
  AddStat(&stat);
}

void RemoveStat(char *name)
{
  u32 index;
  if (!HashMapFetch(&statMap, HashStr(name), &index)) return;
  VecDelete(statList, index);

  // the vec indices shifted; rebuild the map
  DestroyHashMap(&statMap);
  for (u32 i = 0; i < VecCount(statList); i++) {
    HashMapSet(&statMap, statList[i].id, i);
  }
}

/*
Inside a cast of a spell with its own spellcasting ability (Magic Initiate's,
a species spell's), SpellMod, SpellAttackMod and SpellSaveDC use that ability
(model.md "Spellcasting ability"). All three are linear in the ability
modifier, so the shift is that ability's modifier minus the class's
(SpellMod's own value).
*/
static i32 SpellAbilityShift(u32 id)
{
  static u32 hMod, hAttack, hDC;
  if (!hMod) {
    hMod = HashStr("SpellMod");
    hAttack = HashStr("SpellAttackMod");
    hDC = HashStr("SpellSaveDC");
  }
  if (id != hMod && id != hAttack && id != hDC) return 0;
  u32 ability = (u32)CastField(HashStr("Ability"));
  if (!ability) return 0;
  char name[16] = "Mod";
  StrAppend(name + 3, name + sizeof name - 1, GetString(ability));
  Stat *mod = GetStat(name);
  if (!mod) return 0;
  return StatEffective(mod) - StatEffective(GetStatByID(hMod));
}

/*
An item's own numbers (a Spell Scroll's DC 13 and +5): a cast inside a context
holding SpellSaveDC or SpellAttackMod reads that value.
*/
static bool ItemNumber(u32 id, i32 *value)
{
  static u32 hAttack, hDC;
  if (!hAttack) {
    hAttack = HashStr("SpellAttackMod");
    hDC = HashStr("SpellSaveDC");
  }
  return (id == hAttack || id == hDC) && CastField(HashStr("Spell")) && ChainField(id, value);
}

i32 CalcFetch(u32 id)
{
  i32 given;
  if (ItemNumber(id, &given)) return given;
  Stat *stat = GetStatByID(id);
  return stat->value + stat->adj + SpellAbilityShift(id);
}

void CalcStat(Stat *stat)
{
  CalcState state;
  if (!stat->calc) return;

  // always a bare private context: formulas are pure functions of stats,
  // and a recalc mid-flow must never see the flow's variables
  InitPrivateCalcState(&state);
  state.pc = stat->calc;
  Eval(&state);

  Assert(state.top == 1);
  Assert(state.auxTop == 0);
  stat->value = state.stack[0];
  FreeContext(&state);
}

// restore a saved stat adjustment (see save.c): set the delta and let it
// propagate to dependents. Tolerant of a stale id (a stat that no longer
// exists) — it's simply skipped.
void RestoreStatAdj(u32 id, i32 adj)
{
  u32 index;
  if (!HashMapFetch(&statMap, id, &index)) return;
  Stat *stat = &statList[index];
  UpdateStat(stat, stat->value + adj);
}

// every adjustment back to zero (a character load starts clean)
void ResetStatAdjustments(void)
{
  for (u32 i = 0; i < VecCount(statList); i++) {
    UpdateStat(&statList[i], statList[i].value);
  }
}

void InitStats(void)
{
  u8 *statData = GetResource("Stats.txt");
  u32 numStats = *((u32*)statData);
  statData += sizeof(u32);

  // set vec size to hold all stats, so it won't resize later
  VecMakeRoom(statList, numStats);

  for (u32 i = 0; i < numStats; i++) {
    u32 calcLen;
    Stat stat;
    Copy(statData, &stat.id, sizeof(u32));
    statData += sizeof(u32);
    Copy(statData, &calcLen, sizeof(u32));
    statData += sizeof(u32);
    stat.calc = statData;
    statData += calcLen;
    Copy(statData, &stat.numDeps, sizeof(u32));
    statData += sizeof(u32);
    stat.deps = (u32*)statData;
    statData += sizeof(u32)*stat.numDeps;
    stat.value = 0;
    stat.adj = 0;

    AddStat(&stat);
  }

  // compute every stat fresh; saved adjustments are applied afterward by
  // LoadGame (see save.c), which propagates each delta through the DAG
  for (u32 i = 0; i < numStats; i++) {
    CalcStat(&statList[i]);
  }
}

Stat *AllStats(void)
{
  return statList;
}

bool StatExists(char *name)
{
  u32 index;
  return HashMapFetch(&statMap, HashStr(name), &index);
}

Stat *GetStat(char *name)
{
  return GetStatByID(Hash(name, StrLen(name)));
}

i32 StatValue(char *name)
{
  Stat *stat = GetStat(name);
  Assert(stat);
  return stat->value + stat->adj;
}

i32 StatEffective(Stat *stat)
{
  return stat->value + stat->adj;
}

Stat *GetStatByID(u32 id)
{
  u32 index;
  if (HashMapFetch(&statMap, id, &index)) {
    return statList + index;
  }

  char msg[40] = {0};
  char hex[16] = {0};
  HexToString(id, hex);
  CopyStr("Stat not found: ^", msg);
  FormatStr(msg, hex, sizeof(msg));
  Log(msg);
  Error(msg);
  return 0;
}

/*
Propagation: every stat downstream of the changed one is recalculated once,
after all of its affected parents (Kahn's order over the affected part of
the DAG), and observers hear about the ones whose value changed. Iterative,
so a long chain doesn't grow the (small) IWRAM stack.
*/
static void StatUpdated(Stat *stat)
{
  if (stat->numDeps == 0) return;

  // the affected stats: everything reachable from the changed one
  HashMap inDegree = EmptyHashMap;  // affected id -> unprocessed affected parents
  u32 *affected = 0, *stack = 0;
  for (u32 i = 0; i < stat->numDeps; i++) VecPush(stack, stat->deps[i]);
  while (VecCount(stack) > 0) {
    u32 id = VecPop(stack);
    if (HashMapContains(&inDegree, id)) continue;
    HashMapSet(&inDegree, id, 0);
    VecPush(affected, id);
    Stat *s = GetStatByID(id);
    for (u32 i = 0; i < s->numDeps; i++) VecPush(stack, s->deps[i]);
  }
  for (u32 n = 0; n < VecCount(affected); n++) {
    Stat *s = GetStatByID(affected[n]);
    for (u32 i = 0; i < s->numDeps; i++) {
      u32 d = s->deps[i];
      HashMapSet(&inDegree, d, HashMapGet(&inDegree, d) + 1);
    }
  }

  // recalculate in order: a stat is ready once its affected parents are
  for (u32 n = 0; n < VecCount(affected); n++) {
    if (HashMapGet(&inDegree, affected[n]) == 0) VecPush(stack, affected[n]);
  }
  while (VecCount(stack) > 0) {
    Stat *s = GetStatByID(VecPop(stack));
    i32 oldValue = s->value;
    CalcStat(s);
    if (s->value != oldValue) NotifyStat(s);
    for (u32 i = 0; i < s->numDeps; i++) {
      u32 d = s->deps[i];
      u32 left = HashMapGet(&inDegree, d) - 1;
      HashMapSet(&inDegree, d, left);
      if (left == 0) VecPush(stack, d);
    }
  }

  FreeVec(stack);
  FreeVec(affected);
  DestroyHashMap(&inDegree);
}

// what depends on a stat recalculates though it didn't change: the
// Proficiencies hub, whose dependents read the proficiency set
void RecalcDependents(Stat *stat)
{
  StatUpdated(stat);
}

void UpdateStat(Stat *stat, i32 value)
{
  i32 adj = value - stat->value;
  if (stat->adj == adj) return;
  stat->adj = adj;
  NotifyStat(stat);
  StatUpdated(stat);
}


// The skill table (design.md "Roll context"): label is the display name and
// the ^CurSkill hash; stat is the check-modifier stat. Shared by the action
// menu's skill picker and ^SkillRoll.
const SkillDef Skills[NUM_SKILLS] = {
  {"Acrobatics", "Acrobatics"},   {"Animal Handling", "AnimalHandling"},
  {"Arcana", "Arcana"},           {"Athletics", "Athletics"},
  {"Deception", "Deception"},     {"History", "History"},
  {"Insight", "Insight"},         {"Intimidation", "Intimidation"},
  {"Investigation", "Investigation"}, {"Medicine", "Medicine"},
  {"Nature", "Nature"},           {"Perception", "Perception"},
  {"Performance", "Performance"}, {"Persuasion", "Persuasion"},
  {"Religion", "Religion"},       {"Sleight of Hand", "SleightOfHand"},
  {"Stealth", "Stealth"},         {"Survival", "Survival"},
};

const SkillDef *FindSkill(u32 labelHash)
{
  for (u32 i = 0; i < NUM_SKILLS; i++) {
    if (HashStr(Skills[i].label) == labelHash) return &Skills[i];
  }
  return nil;
}

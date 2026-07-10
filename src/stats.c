#include "stats.h"
#include "calc.h"
#include "kit.h"

typedef struct {
  u32 id;
  i32 value;
  i32 adj;
} SavedStat;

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

i32 CalcFetch(u32 id)
{
  Stat *stat = GetStatByID(id);
  return stat->value + stat->adj;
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
  stat->value = state.stack[0];
  FreeContext(&state);
}

static SavedStat *GetSavedStat(u32 id, u32 numStats)
{
  SavedStat *saved = (SavedStat*)SAVE_DATA;
  for (u32 i = 0; i < numStats; i++) {
    if (saved[i].id == id) {
      return &saved[i];
    }
  }
  return 0;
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

  for (u32 i = 0; i < numStats; i++) {
    Stat *stat = &statList[i];
    SavedStat *saved = GetSavedStat(stat->id, numStats);
    if (saved) {
      stat->value = saved->value;
      stat->adj = saved->adj;
    } else {
      CalcStat(stat);
    }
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

typedef struct StatList {
  Stat *stat;
  struct StatList *next;
} StatList;

static void UpdateStatRec(StatList *queue, StatList *end)
{
  Stat *stat = queue->stat;

  for (u32 i = 0; i < stat->numDeps; i++) {
    u32 depID = stat->deps[i];
    Stat *child = GetStatByID(depID);
    i32 oldValue = child->value;
    CalcStat(child);

    if (child->value != oldValue) {
      NotifyStat(child);
      StatList *childNode = Alloc(sizeof(StatList));
      childNode->stat = child;
      childNode->next = 0;
      end->next = childNode;
      end = childNode;
    }
  }

  StatList *oldQueue = queue;
  queue = queue->next;
  Free(oldQueue);

  if (queue) {
    UpdateStatRec(queue, end);
  }
}

static void StatUpdated(Stat *stat)
{
  if (stat->numDeps > 0) {
    StatList *queue = Alloc(sizeof(StatList));
    queue->stat = stat;
    queue->next = 0;
    UpdateStatRec(queue, queue);
  }
}

void UpdateStat(Stat *stat, i32 value)
{
  i32 adj = value - stat->value;
  if (stat->adj == adj) return;
  stat->adj = adj;
  NotifyStat(stat);
  StatUpdated(stat);
}

void SaveStats(void)
{
  SavedStat *cur = (SavedStat*)SAVE_DATA;
  for (u32 i = 0; i < VecCount(statList); i++) {
    cur->id = statList[i].id;
    cur->value = statList[i].value;
    cur->adj = statList[i].adj;
    cur++;
  }
}

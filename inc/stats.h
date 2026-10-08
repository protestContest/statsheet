#pragma once

typedef struct {
  u32 id;
  i32 value;
  i32 adj;
  u8 *calc;
  u32 numDeps;
  u32 *deps;
} Stat;

void InitStats(void);

/*
Dynamic stats: runtime-defined constants — state holders with no calc
expression (derived dynamic stats would need runtime extension of the
ROM-packed dependency lists). Currently unused: card state lives in
per-kind private slots (see design.md "Cards"), which retired the old
feature-owned stats.
*/
void DefineStat(char *name, i32 value);
void RemoveStat(char *name);
bool StatExists(char *name);

Stat *AllStats(void);
Stat *GetStat(char *name);
Stat *GetStatByID(u32 id);
i32 StatValue(char *name);

// UpdateStat sets the stat's EFFECTIVE value: the difference lands in
// the adjustment (stat->value stays the packed base). Read effective
// values through StatValue/StatEffective, never stat->value alone.
void UpdateStat(Stat *stat, i32 value);
i32 StatEffective(Stat *stat);  // value + adj
void RecalcDependents(Stat *stat);  // recalculate what depends on it, unchanged

/*
Observers are notified when a stat's effective value changes, from any path:
a direct update, a dependent recalculation, or a hook's ^SetStat. Callbacks run
at mutation time, so they should only mark work (e.g. InvalRect), not draw.
*/
typedef void (*StatObserver)(void *ctx);
void ObserveStat(u32 id, StatObserver fn, void *ctx);
void UnobserveStat(u32 id, void *ctx);

// restore a saved stat adjustment (save.c): set the delta, propagate it
void RestoreStatAdj(u32 id, i32 adj);
void ResetStatAdjustments(void);  // every adjustment back to zero

// The skill label -> check-stat table, shared by the action menu's skill
// picker and ^SkillRoll (which maps "Stealth" to the check stat). label is
// the display name and the ^CurSkill hash; stat is the modifier stat.
#define NUM_SKILLS 18
typedef struct { char *label; char *stat; } SkillDef;
extern const SkillDef Skills[NUM_SKILLS];
const SkillDef *FindSkill(u32 labelHash);  // by label hash; nil if unknown

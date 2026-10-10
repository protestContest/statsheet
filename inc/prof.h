#pragma once
#include "kit.h"
#include "calc.h"

/*
Proficiencies (prof.c; model.md "Proficiencies"): the character's set of rows,
each a kind, a name and its grants. A row's tier is 2 with any expertise grant,
else 1 with any proficiency grant, else 0, plus a hand edit's offset, clamped
to 0-2. Kinds are fixed; names are any names, so a homebrew tool works by name.
*/
enum { PROF_SKILL, PROF_SAVE, PROF_WEAPON, PROF_ARMOR, PROF_TOOL, PROF_LANGUAGE,
       PROF_MASTERY, PROF_CHECK, NUM_PROF_KINDS };

typedef struct {
  u8 kind;    // PROF_*
  u32 name;   // the name's string hash
  u8 prof;    // proficiency grants
  u8 exp;     // expertise grants
  i8 adj;     // a hand edit's tier offset
} ProfRow;

extern char *profKinds[NUM_PROF_KINDS];  // "Skill", "Save", …
#define NUM_STD_LANGUAGES 10
extern char *stdLanguages[NUM_STD_LANGUAGES];  // Common, then creation's Choose-2
i32 ProfKindOf(u32 hash);                // a kind string's PROF_*, -1 if none

i32 RowTier(ProfRow *row);
i32 ProfRowTier(u32 kind, u32 name);   // that row's tier alone
i32 ProfTier(u32 kind, u32 name);      // the row's, or its parent's when higher
u32 ProfParent(u32 kind, u32 name);    // the parent row's name, or 0
void GainProf(u32 kind, u32 name, i32 tier, i32 sign);  // one grant (+1) or its revert (-1)
void SetProfTier(u32 kind, u32 name, i32 tier);         // a hand edit
u32 NumProfRows(void);
ProfRow *ProfRowAt(u32 i);
void ClearProfs(void);
u32 ProfsVersion(void);              // bumped by every change
void RestoreProfRow(ProfRow row);      // a saved row, as it was

void TrapProf(CalcState *state);       // kind name ^Prof -- tier
void TrapGainProf(CalcState *state);   // kind name tier ^GainProf
void TrapLoseProf(CalcState *state);   // kind name tier ^LoseProf
void TrapItemQuery(CalcState *state);  // {key value …} ^ItemQuery -- list

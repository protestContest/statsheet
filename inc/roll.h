#pragma once
#include "calc.h"
#include "context.h"

/*
The roll (model.md "The roll flow"). A roll is a record the caller builds
and the roll flow owns while it's open: a kind, dice groups, flags, a DC and
how it's judged. Its dice derive from the groups and flags; each die has a
size, a value (0 = unrolled) and a fresh bit. The roll opens a context frame
holding its fields (Kind, Ability, Skill, DC, …, Source), a child of whatever
is running.

Phases: open → roll.before (once: automatic modifiers, reminders, shared
questions) → the dialog (edit, then Roll or an offer) → roll every unrolled
die → roll.after (fix-ups on fresh dice, after every roll step) → a verdict or
an offer (an offer that rolls dice goes back a step) → close.

Rolls nest: an offer's action may open a separate roll, which stacks on top
and returns to this one; the verbs and readers act on the innermost.
*/

enum { ROLL_ADV = 1, ROLL_DISADV = 2, ROLL_CRIT = 4 };
enum { JUDGE_NONE, JUDGE_DC, JUDGE_HIT };  // OK / Pass-Fail / Hit-Miss

typedef struct {
  i16 num;          // dice; negative subtracts; 0 is a flat modifier
  i16 die;          // the die size
  i16 mod;
  u16 uid;          // the group's identity across edits (its dice keep it)
  u32 type;         // damage type hash, or 0
  u32 source;       // the instance that added it, 0 for the roll's own
  u32 sourceCard;   // that instance's card (or the casting spell), for [Select]
} RollGroup;

typedef struct {
  i32 value;     // 0 = unrolled
  i16 size;
  u16 group;     // its group's uid
  u8 ordinal;    // which of the group's dice
  bool fresh;    // rolled by the latest roll step
  bool test;     // a test d20
} RollDie;

typedef struct {
  u32 label;
  u8 *action;
  u32 detail;    // a string hash, or 0
  bool enabled;
  void *owner;   // the card whose roll.actions answered
  u32 hookId;
  u8 *code;
} RollOffer;

typedef struct Roll {
  struct Roll *below;
  Frame *frame;
  u32 kind;          // "Check", "Save", "Attack", "Damage", "Heal", "Generic"
  char *title;
  char *info;        // a line under the title, or nil
  RollGroup *groups; // vec
  RollDie *dice;     // vec, derived (ReconcileDice)
  u16 nextUid;
  u32 flags;         // ROLL_*
  i32 dc;
  u8 judge;          // JUDGE_*
  bool test;         // a d20 test: group 0 holds the test die
  bool ended;        // closed: by ^EndRoll or a verdict
  bool targetSave;   // ^SaveNote's: save.actions' offers join it
  bool dismissed;    // closed without a verdict ([B])
  i32 verdict;       // 1 pass/hit, 0 fail/miss, 2 a hit with a natural 20; -1 none
  bool inAfter;      // roll.after is running
  bool closing;      // roll.verdict is running: the roll verbs don't apply
  RollOffer *offers; // vec: the last collected roll.actions
  u32 *flagBits;     // vec, parallel to flagCards: who set each flag
  u32 *flagCards;    // (^SetFlag's card, an engine flag's item), for "Set by"
} Roll;

// open a roll (its frame holds Kind and Source = Self); nil past the depth cap
Roll *OpenRoll(u32 kind, char *title);
void AddRollGroup(Roll *roll, i16 num, i16 die, i16 mod, u32 type);
void SetRollField(Roll *roll, char *key, i32 value);
// set a flag (ROLL_*), recording the card that set it ("Set by"); 0 for none
void SetRollFlag(Roll *roll, u32 bit, u32 card);
// roll.before, then the dialog; returns the value, or -1 when dismissed
// (roll->verdict holds the verdict). The caller closes it.
i32 RunRoll(Roll *roll);
void CloseRoll(Roll *roll);

// the dialog's operations
void ReconcileDice(Roll *roll);    // derive the dice, keeping what still exists
void RollDiceNow(Roll *roll);      // roll every unrolled die, then roll.after
void CollectRollOffers(Roll *roll);
void RunRollOffer(Roll *roll, RollOffer *offer);
bool AllRolled(Roll *roll);
i32 RollTotal(Roll *roll, i32 *suggest);  // the value, and the suggested verdict
i32 KeptTestDie(Roll *roll);       // the kept test die's index, -1 for none
RollGroup *GroupByUid(Roll *roll, u16 uid);

// the standard rolls, for C callers; each returns as its trap does
i32 DamageRoll(char *title, i16 num, i16 die, i16 mod, u32 type, bool crit);
// an attack roll (Hit/Miss), then on a hit the damage (num 0 and mod 0: none);
// -> 2 crit, 1 hit, 0 miss, -1 dismissed
// an attack's description: the to-hit, the damage groups, the context fields
typedef struct { i16 num, die, mod; u32 type; } DamageGroup;
typedef struct {
  char *name;
  i16 toHit;
  u32 attackType, attackKind;  // "weapon"/"spell"/…, "melee"/"ranged"
  u32 weapon;                  // the item's instance id, or 0
  u32 ability;                 // "STR"…, or 0
  bool disadvantage;           // the weapon's Heavy property under 13
  u32 from;                    // AttackFrom ("Attack", "Opportunity"), or 0
  DamageGroup groups[6];
  u32 numGroups;
} AttackSpec;
i32 RunAttackSpec(AttackSpec *a);
i32 RunAttack(char *name, i16 toHit, i16 num, i16 die, i16 mod, u32 type,
    u32 attackType, u32 attackKind);
i32 SaveRoll(u32 ability, i32 dc, u32 info);
// another creature's save, which the player reports: 1 passed, 0 failed, -1 [B]
i32 TargetSave(u32 ability, i32 dc);
i32 DeathSaveRoll(i32 *nat);  // the verdict; *nat the kept d20 (0 if dismissed)
i32 CheckRoll(u32 skill, i32 dc, u32 info);
i32 HealRoll(i16 num, i16 die, i16 mod, u32 target, u32 source);
i32 SpendHitDie(void);
i32 ToolRoll(char *title, u32 tool, u32 ability, i16 mod, i32 dc, char *info);  // spend and roll a Hit Die: -- healed, -1 none or dismissed
void RunGenericRoll(void);  // the action menu's Roll Dice

// traps
void TrapAddDice(CalcState *state);
void TrapSetDie(CalcState *state);
void TrapUnrollDie(CalcState *state);
void TrapSetFlag(CalcState *state);
void TrapRollDice(CalcState *state);
void TrapEndRoll(CalcState *state);
void TrapRollNote(CalcState *state);
void TrapSaveNote(CalcState *state);
void DropSaveNote(Frame *frame);  // it lapses with the frame it was made in
void TrapTargetSave(CalcState *state);
void TrapPickDie(CalcState *state);
void TrapDice(CalcState *state);
void TrapDieInfo(CalcState *state);
void TrapTestDice(CalcState *state);
void TrapHasFlag(CalcState *state);
void TrapRollValue(CalcState *state);
void TrapSaveRoll(CalcState *state);
// the damage types, None (untyped) first
#define NUM_DAMAGE_TYPES 14
extern char *const damageTypes[NUM_DAMAGE_TYPES];

void TrapCheckRoll(CalcState *state);
void TrapDamageRoll(CalcState *state);
void TrapDamageRolls(CalcState *state);
void TrapHealRoll(CalcState *state);
void TrapSpendHitDie(CalcState *state);
void TrapRollPool(CalcState *state);
void TrapRollValues(CalcState *state);
void TrapSpellAttack(CalcState *state);

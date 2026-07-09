#pragma once

#define SPELL_V       1
#define SPELL_S       2
#define SPELL_CONC    4
#define SPELL_RITUAL  8

/*
A spell record holds what code dispatches on; everything else is prose in its
description. Records live in the packed Spells resource, sorted by level then
name; display strings are interned (GetString), and the description is its
own compressed resource (GetDescription).
*/
typedef struct Spell {
  u32 id;        // hash of the name; GetString(id) is the display name
  u32 school;    // string hashes
  u32 time;
  u32 range;
  u32 duration;
  u32 descId;    // description resource id
  u16 level;     // 0 for cantrips
  u16 attrs;
} Spell;

void InitSpells(void);
u32 NumSpells(void);
Spell *GetSpellAt(u32 n);
Spell *GetSpell(u32 id);

/*
Prepared spells are to defined spells as granted features are to defined
features: a set of ids, managed from the spellbook. Cantrips and leveled
spells count against separate maximums (the PreparedCantrips and
PreparedSpells stats); the swap flow in the spellbook handles hitting them.
*/
bool SpellPrepared(u32 id);
void PrepareSpell(u32 id);
void UnprepareSpell(u32 id);
u32 NumPreparedOfKind(bool cantrips);
u32 PreparedVersion(void);  // bumps on any prepare/unprepare

// slots: how many level-n slots remain, and the highest slot level that exists
i32 SlotsAvailable(i16 level);
i16 MaxSlotLevel(void);

// whether any slot can cast it (cantrips always can, if prepared)
bool SpellCastable(Spell *spell);

// expends a slot of slotLevel (0 for a cantrip) and fires "spellcast"
void CastSpell(Spell *spell, i16 slotLevel);

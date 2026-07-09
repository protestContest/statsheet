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
typedef struct {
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

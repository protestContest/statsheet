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
The database carries every wizard spell; the known list is the character's
spellbook, tracked separately and saved. Scanning a spell card learns it.
The spellbook page, the prepare flows, and Ritual Adept are known-scoped;
feature claims (Magic Initiate) may reference unknown spells — feat spells
come from a class list, not the book.
*/
bool SpellKnown(u32 id);
void LearnSpell(u32 id);
u32 KnownVersion(void);  // bumps on learn

/*
The prepared set is the union of every answer to the "preparedspells" hook:
Spellcasting answers with the user-edited list, and features with always-
prepared spells answer with lists built from their claim stats. A spell in
the union but not the user list is locked — it can't be unprepared (it was
never in the editable list) and doesn't count against the maximums (the
PreparedCantrips and PreparedSpells stats — cantrips count separately),
which measure the user list alone. The swap flow handles hitting them.
*/
bool SpellPrepared(u32 id);   // in the union
bool SpellLocked(u32 id);     // prepared by a feature, not the user list
void PrepareSpell(u32 id);
void UnprepareSpell(u32 id);
u32 *UserPrepared(void);      // the user-edited list (vec of ids)
u32 NumPreparedOfKind(bool cantrips);
u32 PreparedVersion(void);       // bumps on any change to the prepared set
void InvalidatePrepared(void);   // a hook contributor changed; recollect

// slots: how many level-n slots remain, and the highest slot level that exists
i32 SlotsAvailable(i16 level);
i16 MaxSlotLevel(void);

// whether any slot can cast it (cantrips always can, if prepared)
bool SpellCastable(Spell *spell);

// expends a slot of slotLevel and fires "spellcast". slotLevel 0 expends
// nothing: a cantrip, or a free cast of a leveled spell (a ritual, a
// feature's own slot).
void CastSpell(Spell *spell, i16 slotLevel);

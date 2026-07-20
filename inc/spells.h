#pragma once
#include "card.h"

#define SPELL_V       1
#define SPELL_S       2
#define SPELL_CONC    4
#define SPELL_RITUAL  8
#define SPELL_EFFECT  16  // leaves an ongoing effect row on cast; UI-invisible

/*
A spell is a card record — type 'S' in the ROM card database (or scanned
in), loaded by the card layer (see inc/card.h). What code dispatches on is
in its attributes, read through the accessors below; everything else is
prose in its description (CardDescription). The database lists in (level,
name) order; lifecycle expressions and scoped hooks are the card's own,
run in place.
*/
void InitSpells(void);
u32 NumSpells(void);
Card *GetSpellAt(u32 n);           // database order
Card *GetSpell(u32 id);            // asserts on unknown ids
Card *FindSpell(u32 id);           // as GetSpell, nil for unknown ids
Card *SpellForEntity(void *entity);  // the entity as a spell card, or nil

i32 SpellLevel(Card *spell);       // 0 for cantrips
u32 SpellAttrs(Card *spell);       // the SPELL_* bitmask
u32 SpellSchool(Card *spell);      // interned string hashes
u32 SpellTime(Card *spell);
u32 SpellRange(Card *spell);
u32 SpellDuration(Card *spell);

u32 NumKnown(void);            // the known list, for the save to iterate
u32 KnownSpellAt(u32 n);
// restore a known spell from a save (save.c): assigned hooks, no onAdd
void RestoreSpell(u32 id, bool isPrepared, u32 source);
void ForgetSpell(u32 id);   // unlearn one (a setup re-edit swapped it out)
void ForgetSpellsBySource(u32 source);  // a learner's revoke cascade
u32 SpellLearnedBy(u32 id);  // the learner's source id (0 = the player)
bool SpellInClass(u32 classHash, u32 spellId);  // the class lists (spell_lists.c)
u32 KnownSourceAt(u32 n);
void ResetSpellbook(void);  // creation's class-step undo (create_character.c)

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
void EnsurePrepared(void);    // force the union to recompute (register prepared hooks)
bool SpellLocked(u32 id);     // prepared by a feature, not the user list
void PrepareSpell(u32 id);
void UnprepareSpell(u32 id);
u32 *UserPrepared(void);      // the user-edited list (vec of ids)
u32 NumPreparedOfKind(bool cantrips);
u32 PreparedVersion(void);       // bumps on any change to the prepared set
void InvalidatePrepared(void);   // a hook contributor changed; recollect

// slots: how many level-n slots remain, the level's total and spent counts
// (0 when the level has no slots), and the highest slot level that exists
i32 SlotsAvailable(i16 level);
i32 SlotsTotal(i16 level);
i32 SlotsUsed(i16 level);
i16 MaxSlotLevel(void);

// whether any slot can cast it (cantrips always can, if prepared)
bool SpellCastable(Card *spell);

// expends a slot of slotLevel and fires "spellcast". slotLevel 0 expends
// nothing: a cantrip, or a free cast of a leveled spell (a ritual, a
// feature's own slot). A cast may be declined at its confirm gate (a
// Verbal spell while CantSpeak is up) before anything expends — the cast
// flow clears the flag before an offer's action runs and reads it after.
void CastSpell(Card *spell, i16 slotLevel);
i16 LastCastLevel(void);        // the most recent cast's expended slot
bool LastCastCancelled(void);   // declined at the confirm gate?
void ClearCastCancelled(void);

// concentration on the spell ended: runs its onunconcentrate cleanup,
// called from the Concentration effect's removal (any path)
void SpellUnconcentrated(u32 spellId);

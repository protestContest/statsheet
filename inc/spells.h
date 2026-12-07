#pragma once
#include "calc.h"
#include "card.h"

struct Instance;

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

u32 NumKnown(void);            // the learned spells, in learn order
u32 KnownSpellAt(u32 n);
u32 SpellInstance(u32 spellId);  // the learned instance's id, 0 if unknown
// a restored spell (save.c): assigned hooks, no onadd; INST_PREPARED puts
// it in the user prepared list
void RestoreSpell(struct Instance *inst);
void RemoveSpellInstance(struct Instance *inst);  // the kind's remover (instance.h)
void ForgetSpell(u32 id);   // unlearn one (a setup re-edit swapped it out)
u32 SpellLearnedBy(u32 id);  // the learner's source id (0 = the player)
bool SpellInClass(u32 classHash, u32 spellId);  // the class lists (spell_lists.c)
void ResetSpellbook(void);  // creation's class-step undo (create_character.c)

/*
The database carries every wizard spell; the known list is the character's
spellbook, tracked separately and saved. Scanning a spell card learns it.
The spellbook page, the prepare flows, and Ritual Adept are known-scoped;
feature claims (Magic Initiate) may reference unknown spells — feat spells
come from a class list, not the book.
*/
bool SpellKnown(u32 id);
void LearnSpell(u32 id, u32 ability);  // ability: the variant, 0 = the class's
u32 KnownVersion(void);  // bumps on learn

/*
The prepared set is the union of the user-edited list, the cantrips you know,
and every answer to the "spells.prepared" hook (features' always-prepared
spells). A spell in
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
u32 *PreparedUnion(void);     // every prepared spell (vec of ids)
u32 *HookSpells(char *hook);  // spells.show or spells.hide, every card's (vec; the caller frees)
u32 NumPreparedOfKind(bool cantrips);
u32 PreparedVersion(void);       // bumps on any change to the prepared set
void InvalidatePrepared(void);   // a hook contributor changed; recollect

// slots: how many level-n slots remain, the level's total and spent counts
// (0 when the level has no slots), and the highest slot level that exists
i32 SlotsAvailable(i16 level);
i32 SlotsTotal(i16 level);
i32 SlotsUsed(i16 level);
i16 MaxSlotLevel(void);
bool ExpendSlot(i16 level);  // spend one (alerts and returns false when none is left)

// prepared (or always prepared) with an unspent slot of its level or
// higher; cantrips always
bool SpellCastable(Card *spell);



/*
A spell's priced material components (card authoring.md §C.3): parts
separated by commas, all needed; a part's alternatives separated by "or",
each `name price [consumed]` (the name runs up to the first number):
`Diamond 300 consumed, Ruby Dust 100`, `Jewel 1000 or Pearl 1000`.
*/
typedef struct {
  char name[32];
  i32 price;      // the least GP it must be worth
  bool consumed;
} MaterialOption;
typedef struct {
  MaterialOption options[3];  // any one of them
  u32 numOptions;
} MaterialPart;
typedef struct {
  MaterialPart parts[6];  // all of them
  u32 numParts;
} Material;
bool MaterialOf(Card *spell, Material *m);  // false when the spell has none
// "Diamond worth 300+ GP (consumed), Jewel or Pearl worth 1000+ GP"
void DescribeMaterial(Material *m, char *out, u32 size);
void DescribePart(MaterialPart *p, char *out, u32 size);  // one part

// spellbook traps (guide §H.7)
void TrapSpells(CalcState *state);           // ^Spells -- list
void TrapSpellInfo(CalcState *state);        // spell field ^SpellInfo -- value
void TrapLearnSpells(CalcState *state);      // ability list ^LearnSpells
void TrapForgetSpells(CalcState *state);     // list ^ForgetSpells
void TrapPrepareSpells(CalcState *state);    // list ^PrepareSpells
void TrapUnprepareSpells(CalcState *state);  // list ^UnprepareSpells
void TrapSlotsLeft(CalcState *state);        // level ^SlotsLeft -- n
void TrapSpellQuery(CalcState *state);       // {key value …} ^SpellQuery -- list
i32 TimeRounds(u32 text);                    // "7 min" -> 70; 0 for a keyword
void TrapRounds(CalcState *state);           // text ^Rounds -- n
void TrapRestoreSlots(CalcState *state);     // n level ^RestoreSlots

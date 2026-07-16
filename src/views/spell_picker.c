#include "kit.h"
#include "effect.h"
#include "hooks.h"
#include "spells.h"
#include "views.h"

/*
The spell picker and the cast-offer flow.

Casting is offer-driven: every entry point (the picker, a pinned level
feature, the spell detail) fires the "castoffers" hook with the spell's id,
and each feature answers with a list of (action, label, data) triples — its
ways of casting this spell. Spellcasting offers the castable slot levels,
Ritual Adept offers "Ritual" for book spells with the Ritual attribute, and
free-cast features offer their gated casts. One offer in total runs
directly; several show a menu; none means the spell can't currently be
cast. A chosen action runs with (spellId, data) and performs its own
expenditure and the cast — consumption stays with the feature that offered.

The picker lists the prepared spells with their levels, dimming any with no
offers. A level feature runs it pinned to its slot level ("cast with an L2
slot"): only leveled spells of that level or lower show, and the slot is
implied, bypassing the offers.
*/

typedef struct {
  u8 *action;   // a quote in the callback's code
  u32 label;    // string hash for the menu
  i32 data;     // the action's second argument (e.g. the slot level)
  void *owner;  // the offering card: current entity when the action runs
} CastOffer;

static CastOffer *CollectCastOffers(Card *spell)  // vec; caller frees
{
  CastOffer *offers = 0;
  // snapshot, like every firing: a callback may register or unregister
  HookSnap *snap = SnapshotHookVec(HashStr("castoffers"));
  for (u32 n = 0; n < VecCount(snap); n++) {
    void *owner = snap[n].owner;
    void *prev = SetCurrentEntity(owner);  // the callback may read state
    CalcState st;
    InitCalcState(&st);
    st.stack[st.top++] = (i32)spell->id;
    st.pc = snap[n].code;
    Eval(&st);
    Assert(st.top == 1);
    i32 *list = ClaimList(&st, st.stack[--st.top]);
    Assert(VecCount(list) % 3 == 0);
    for (u32 i = 0; i < VecCount(list); i += 3) {
      CastOffer offer = {(u8*)list[i], (u32)list[i+1], list[i+2], owner};
      // same-label offers collapse to one (first wins), as everywhere
      bool dup = false;
      for (u32 k = 0; k < VecCount(offers); k++) {
        if (offers[k].label == offer.label) dup = true;
      }
      if (!dup) VecPush(offers, offer);
    }
    FreeVec(list);
    FreeContext(&st);
    SetCurrentEntity(prev);
  }
  FreeVec(snap);
  return offers;
}

static void RunOffer(Card *spell, CastOffer *offer)
{
  void *prev = SetCurrentEntity(offer->owner);
  CalcState st;
  InitCalcState(&st);
  st.stack[st.top++] = (i32)spell->id;
  st.stack[st.top++] = offer->data;
  st.pc = offer->action;
  Eval(&st);
  Assert(st.top == 0);
  FreeContext(&st);
  SetCurrentEntity(prev);
}

#define maxCastOffers 16

static CastOffer *castMenuOffers = 0;  // the open menu's offers, for [Select]

// [Select] on a cast offer: the card offering this way of casting
static void CastOfferSelect(Menu *menu, i32 index)
{
  ShowCardDetail(castMenuOffers[index].owner);
}

// Runs the cast flow for a spell: 1 = cast, 0 = cancelled, -1 = no offers.
// A cast declined at CastSpell's confirm gate (a Verbal spell while mute)
// reports as cancelled, so entry points return the player where they were.
i32 RunCastOffers(Card *spell)
{
  CastOffer *offers = CollectCastOffers(spell);
  u32 count = Min(VecCount(offers), maxCastOffers);
  i32 result;

  if (count == 0) {
    result = -1;
  } else if (count == 1) {
    ClearCastCancelled();
    RunOffer(spell, &offers[0]);
    result = LastCastCancelled() ? 0 : 1;
  } else {
    MenuItem items[maxCastOffers];
    for (u32 i = 0; i < count; i++) {
      items[i].label = GetString(offers[i].label);
      items[i].handler = nil;
      items[i].detail = nil;
      items[i].disabled = false;
    }
    castMenuOffers = offers;
    Menu menu;
    InitMenu(&menu, items, count);
    menu.onSelect = CastOfferSelect;
    i32 choice = RunMenu(&menu);
    castMenuOffers = 0;
    if (choice >= 0) {
      ClearCastCancelled();
      RunOffer(spell, &offers[choice]);
      result = LastCastCancelled() ? 0 : 1;
    } else {
      result = 0;
    }
  }

  FreeVec(offers);
  return result;
}

// the picker --------------------------------------------------------------

static Card **pickerSpells = 0;  // vec, parallel to the menu items
static MenuItem *pickerItems = 0; // vec
static i16 pickerPinned = 0;

static char *levelStrs[] = {"-", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
static char *prepStrs[] = {"*-", "*1", "*2", "*3", "*4", "*5", "*6", "*7", "*8", "*9"};

static bool PickerCastable(Card *spell)
{
  if (pickerPinned > 0) return SlotsAvailable(pickerPinned) > 0;
  CastOffer *offers = CollectCastOffers(spell);
  bool any = VecCount(offers) > 0;
  FreeVec(offers);
  return any;
}

static int CompareSpellPtrs(Card *a, Card *b)
{
  if (SpellLevel(a) != SpellLevel(b)) return SpellLevel(a) - SpellLevel(b);
  return CompareStr(GetString(a->id), GetString(b->id));
}

// insertion sort; the prepared list is small
static void SortPickerSpells(void)
{
  for (u32 i = 1; i < VecCount(pickerSpells); i++) {
    Card *key = pickerSpells[i];
    u32 j = i;
    while (j > 0 && CompareSpellPtrs(pickerSpells[j-1], key) > 0) {
      pickerSpells[j] = pickerSpells[j-1];
      j--;
    }
    pickerSpells[j] = key;
  }
}

// [Select]: browse the spell's detail; slots may change (casting from the
// detail is legal), so the dim states refresh afterward
static void PickerSelect(Menu *menu, i32 index)
{
  RunSpellDetail(pickerSpells[index]);
  for (u32 i = 0; i < VecCount(pickerSpells); i++) {
    menu->items[i].disabled = !PickerCastable(pickerSpells[i]);
  }
}

/*
Runs the picker over the prepared spells. pinnedLevel 0 is the main flow:
every prepared spell listed, the cast offers collected after the spell. A
positive pinnedLevel is a level feature's flow: leveled spells of that level
or lower, cast with that slot.
*/
void RunSpellPicker(i16 pinnedLevel)
{
  pickerPinned = pinnedLevel;
  pickerSpells = 0;
  pickerItems = 0;

  for (u32 i = 0; i < NumSpells(); i++) {
    Card *spell = GetSpellAt(i);
    if (!SpellPrepared(spell->id)) continue;
    if (pinnedLevel > 0 && (SpellLevel(spell) == 0 || (i16)SpellLevel(spell) > pinnedLevel)) continue;
    VecPush(pickerSpells, spell);
  }
  SortPickerSpells();

  for (u32 i = 0; i < VecCount(pickerSpells); i++) {
    Card *spell = pickerSpells[i];
    MenuItem item;
    item.label = GetString(spell->id);
    item.handler = nil;
    item.detail = levelStrs[SpellLevel(spell)];
    item.disabled = !PickerCastable(spell);
    VecPush(pickerItems, item);
  }

  if (VecCount(pickerItems) > 0) {
    Menu menu;
    InitMenu(&menu, pickerItems, VecCount(pickerItems));
    menu.onSelect = PickerSelect;

    // a cancelled offer menu returns to the picker, selection intact
    while (true) {
      i32 choice = RunMenu(&menu);
      if (choice < 0) break;
      Card *spell = pickerSpells[choice];
      bool cast;
      if (pinnedLevel > 0) {
        CastSpell(spell, pinnedLevel);
        cast = !LastCastCancelled();
      } else {
        cast = RunCastOffers(spell) == 1;
      }
      if (cast) break;
    }
  }

  FreeVec(pickerSpells);
  FreeVec(pickerItems);
  pickerSpells = 0;
  pickerItems = 0;
}

// the prepare picker --------------------------------------------------------

/*
Spellcasting's Prepare Spell flow: every spell in the book, prepared ones
starred in the detail column, feature-claimed (locked) ones dimmed.
Selecting a spell toggles it, with the swap flow past the maximum; [Select]
browses the detail.

Single-swap mode is Memorize Spell's flow: leveled spells only, already-
prepared ones dimmed (the swap flow chooses what they replace), and the
picker closes after one successful prepare.
*/

static Card **prepSpells = 0;   // vec, parallel to the menu items
static MenuItem *prepItems = 0;  // vec
static bool prepSingle = false;

static void PrepRefresh(void)
{
  for (u32 i = 0; i < VecCount(prepSpells); i++) {
    Card *spell = prepSpells[i];
    bool prep = SpellPrepared(spell->id);
    prepItems[i].detail = prep ? prepStrs[SpellLevel(spell)] : levelStrs[SpellLevel(spell)];
    prepItems[i].disabled = prepSingle ? prep : SpellLocked(spell->id);
  }
}

static void PrepSelect(Menu *menu, i32 index)
{
  RunSpellDetail(prepSpells[index]);
  PrepRefresh();
}

static void RunPrepare(bool single)
{
  prepSpells = 0;
  prepItems = 0;
  prepSingle = single;

  for (u32 i = 0; i < NumSpells(); i++) {
    Card *spell = GetSpellAt(i);
    if (!SpellKnown(spell->id)) continue;  // preparing draws from the book
    if (single && SpellLevel(spell) == 0) continue;
    VecPush(prepSpells, spell);
    MenuItem item;
    item.label = GetString(spell->id);
    item.handler = nil;
    item.detail = nil;
    item.disabled = false;
    VecPush(prepItems, item);
  }
  PrepRefresh();

  Menu menu;
  InitMenu(&menu, prepItems, VecCount(prepItems));
  menu.onSelect = PrepSelect;

  i32 choice;
  while ((choice = RunMenu(&menu)) >= 0) {
    Card *spell = prepSpells[choice];
    u32 version = PreparedVersion();
    if (SpellPrepared(spell->id)) UnprepareSpell(spell->id);
    else PrepareWithSwap(spell);
    PrepRefresh();
    if (single && PreparedVersion() != version) break;
  }

  FreeVec(prepSpells);
  FreeVec(prepItems);
  prepSpells = 0;
  prepItems = 0;
}

void RunPreparePicker(void)
{
  RunPrepare(false);
}

// traps -------------------------------------------------------------------

// ^CastSpell: the main casting flow (Spellcasting's Cast Spell)
void TrapCastSpell(CalcState *state)
{
  RunSpellPicker(0);
}

// <level> ^CastLevel: a level feature's pinned flow
void TrapCastLevel(CalcState *state)
{
  Assert(state->top >= 1);
  i16 level = state->stack[--state->top];
  RunSpellPicker(level);
}

// ^PrepareSpell: Spellcasting's Prepare Spell flow
void TrapPrepareSpell(CalcState *state)
{
  RunPreparePicker();
}

// ^SwapSpell: Memorize Spell's single-swap prepare flow
void TrapSwapSpell(CalcState *state)
{
  RunPrepare(true);
}

// ^PreparedList: pushes the user-edited prepared list — Spellcasting's
// answer to "preparedspells"
void TrapPreparedList(CalcState *state)
{
  u32 *user = UserPrepared();
  i32 *copy = 0;
  VecMakeRoom(copy, 1);  // allocate even when empty; nil table entries mean claimed
  for (u32 i = 0; i < VecCount(user); i++) {
    VecPush(copy, (i32)user[i]);
  }
  state->stack[state->top++] = AddList(state, copy);
}

static char *slotLabels[] = {
  "Cast", "Level 1", "Level 2", "Level 3", "Level 4",
  "Level 5", "Level 6", "Level 7", "Level 8", "Level 9",
};

// <spellId> <action> ^SlotOffers: Spellcasting's "castoffers" answer — an
// offer per castable slot level, when the spell is prepared. The one action
// quote serves every offer; the offer's data is the slot level.
void TrapSlotOffers(CalcState *state)
{
  static bool registered = false;
  if (!registered) {
    for (u32 i = 0; i < ArrayCount(slotLabels); i++) {
      RegisterString(slotLabels[i]);
    }
    registered = true;
  }

  Assert(state->top >= 2);
  u8 *action = (u8*)state->stack[--state->top];
  u32 spellId = (u32)state->stack[--state->top];
  Card *spell = GetSpell(spellId);

  i32 *offers = 0;
  VecMakeRoom(offers, 1);  // allocate even when empty; nil table entries mean claimed
  if (SpellPrepared(spellId)) {
    if (SpellLevel(spell) == 0) {
      VecPush(offers, (i32)action);
      VecPush(offers, (i32)HashStr(slotLabels[0]));
      VecPush(offers, 0);
    } else {
      for (i16 n = SpellLevel(spell); n <= MaxSlotLevel(); n++) {
        if (SlotsAvailable(n) == 0) continue;
        VecPush(offers, (i32)action);
        VecPush(offers, (i32)HashStr(slotLabels[n]));
        VecPush(offers, n);
      }
    }
  }
  state->stack[state->top++] = AddList(state, offers);
}

/*
<spellId> ^Cast: the cast-offers flow as a helper for expressions that need
a cast mid-flow (an attack spell's listattacks action). Runs the offers —
slot menu, expenditure, "spellcast" — and pushes the effective level cast:
the slot expended, or the spell's level for a free cast (0 for a cantrip);
-1 when cancelled or no offer could cast it.
*/
void TrapCast(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[--state->top];
  Card *spell = GetSpell(spellId);
  i32 level = -1;
  if (RunCastOffers(spell) == 1) {
    level = Max((i32)LastCastLevel(), (i32)SpellLevel(spell));
  }
  state->stack[state->top++] = level;
}

// <spellId> ^Castable: whether any offer can cast it right now
void TrapCastable(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[state->top - 1];
  CastOffer *offers = CollectCastOffers(GetSpell(spellId));
  state->stack[state->top - 1] = VecCount(offers) > 0 ? 1 : 0;
  FreeVec(offers);
}

// <spellId> <level> ^ExpendCast: expends the slot (0 expends nothing) and
// casts, firing "spellcast"
void TrapExpendCast(CalcState *state)
{
  Assert(state->top >= 2);
  i16 level = (i16)state->stack[--state->top];
  u32 spellId = (u32)state->stack[--state->top];
  CastSpell(GetSpell(spellId), level);
}

// <spellId> ^SpellAttrs: the spell's attribute bits
void TrapSpellAttrs(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[state->top - 1];
  state->stack[state->top - 1] = SpellAttrs(GetSpell(spellId));
}

// <spellId> ^SpellSchool: the spell's school as a string hash
void TrapSpellSchool(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[state->top - 1];
  state->stack[state->top - 1] = SpellSchool(GetSpell(spellId));
}

// <spellId> ^SpellKnown: whether the spell is in the character's book
void TrapSpellKnown(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[state->top - 1];
  state->stack[state->top - 1] = SpellKnown(spellId);
}

// ^SpellDuration: a label of the building effect instance's spell duration
// — the generic spell effect's widget (see effect.c)
void TrapSpellDuration(CalcState *state)
{
  Effect *effect = BuildingEffect();
  Assert(effect && effect->version);
  Card *spell = GetSpell(effect->version);
  state->stack[state->top++] = (i32)NewLabelView(GetString(SpellDuration(spell)));
}

/*
<minLevel> <maxLevel> <school> <attrs> <known> ^PickSpell: choose a spell;
pushes its id, or 0 on cancel. The filter is five plain values: the level
range, a school hash (0 = any), an attribute mask all of which must be set
(8 = Ritual), and known 1 to restrict to the character's book — `0 9 0 0 0`
is the whole database. One dialog serves the claim editors (Magic
Initiate), the savant picks, and every other choose-a-spell feature.
*/
void TrapPickSpell(CalcState *state)
{
  Assert(state->top >= 5);
  bool knownOnly = state->stack[--state->top] != 0;
  u32 attrs = (u32)state->stack[--state->top];
  u32 school = (u32)state->stack[--state->top];
  i32 maxLevel = state->stack[--state->top];
  i32 minLevel = state->stack[--state->top];

  Card **spells = 0;   // vec, parallel to the items
  MenuItem *items = 0;
  for (u32 i = 0; i < NumSpells(); i++) {
    Card *spell = GetSpellAt(i);
    i32 level = SpellLevel(spell);
    if (level < minLevel || level > maxLevel) continue;
    if (school && SpellSchool(spell) != school) continue;
    if ((SpellAttrs(spell) & attrs) != attrs) continue;
    if (knownOnly && !SpellKnown(spell->id)) continue;
    VecPush(spells, spell);
    MenuItem item;
    item.label = GetString(spell->id);
    item.handler = nil;
    item.detail = levelStrs[level];
    item.disabled = false;
    VecPush(items, item);
  }

  i32 choice = -1;
  if (VecCount(items) > 0) {  // an over-narrow filter picks nothing
    Menu menu;
    InitMenu(&menu, items, VecCount(items));
    choice = RunMenu(&menu);
  }
  state->stack[state->top++] = choice >= 0 ? (i32)spells[choice]->id : 0;
  FreeVec(items);
  FreeVec(spells);
}

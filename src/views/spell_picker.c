#include "kit.h"
#include "effect.h"
#include "ui.h"
#include "hooks.h"
#include "spells.h"
#include "stats.h"
#include "feature.h"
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

static char *levelStrs[] = {"-", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
static char *prepStrs[] = {"*-", "*1", "*2", "*3", "*4", "*5", "*6", "*7", "*8", "*9"};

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
  u32 count = VecCount(offers);
  i32 result;

  if (count == 0) {
    result = -1;
  } else if (count == 1) {
    ClearCastCancelled();
    RunOffer(spell, &offers[0]);
    result = LastCastCancelled() ? 0 : 1;
  } else {
    MenuItem *items = Alloc(count * sizeof(MenuItem));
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
    Free(items);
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


/*
The Choose-N dialog (design.md "Character Creation"): a toggle checklist
over a spell list with a live "Choose N" line — N counts down as picks are
checked, a check past the cap is vetoed, and reaching 0 jumps the cursor to
Done. [Select] browses the spell. The caller seeds checked[] (pre-checked
rows survive — the prepare flow starts from the current set) and reads the
result back out of it; [B] commits like Done.
*/
static Card **chooseCands = 0;   // vec, parallel to the checklist rows
static bool *chooseChecked = 0;  // the checklist's done[] (caller's)
static u32 chooseCap = 0;
static u32 chooseNum = 0;        // candidate count (Done sits at index num)
static char chooseInfo[16];      // the live "Choose N" line

static u32 NumChosen(void)
{
  u32 picked = 0;
  for (u32 n = 0; n < chooseNum; n++) {
    if (chooseChecked[n]) picked++;
  }
  return picked;
}

static void UpdateChooseInfo(void)
{
  u32 picked = NumChosen();
  u32 left = chooseCap > picked ? chooseCap - picked : 0;
  chooseInfo[0] = 0;
  char *cur = StrCat(chooseInfo, "Choose ");
  cur = NumToString((i32)left, cur);
  *cur = 0;
}

static void ChooseToggled(u32 i)
{
  if (i == chooseNum) {  // the Done row
    CloseRunningChecklist();
    return;
  }
  if (chooseChecked[i] && NumChosen() > chooseCap) {
    chooseChecked[i] = false;  // full: veto the check
    return;
  }
  UpdateChooseInfo();
  if (NumChosen() >= chooseCap) RunningChecklist()->selected = chooseNum;
}

static void ChooseSelect(u32 i)
{
  if (i < chooseNum) RunSpellDetail(chooseCands[i]);
}

// checked[] has num+1 entries (the Done row's is last); on return it holds
// the player's picks. disabled[] (nil = none) dims rows that can't be
// picked — a spell some other feature already learned or claimed.
static void RunChooseN(char *title, Card **cands, bool *checked,
    bool *disabled, u32 cap)
{
  u32 num = VecCount(cands);
  MenuItem *items = Alloc((num + 1) * sizeof(MenuItem));
  for (u32 i = 0; i < num; i++) {
    items[i].label = GetString(cands[i]->id);
    items[i].handler = nil;
    items[i].detail = levelStrs[SpellLevel(cands[i])];
    items[i].disabled = disabled && disabled[i];
  }
  items[num].label = "Done";
  items[num].handler = nil;
  items[num].detail = nil;
  items[num].disabled = false;
  checked[num] = false;

  chooseCands = cands;
  chooseChecked = checked;
  chooseCap = cap;
  chooseNum = num;
  UpdateChooseInfo();

  Checklist cl;
  InitChecklistToggle(&cl, title, chooseInfo, items, checked, num + 1,
      ChooseToggled);
  cl.onSelect = ChooseSelect;
  RunChecklist(&cl);

  Free(items);
  chooseCands = 0;
  chooseChecked = 0;
}

/*
<title> <minLevel> <maxLevel> <school> <attrs> <count> ^LearnSpells: the
Choose-N learn dialog. Lists every matching spell not already known;
committing learns each checked spell. The filter is the standard one:
school 0 = any, attrs a mask all of which must be set.
*/
void TrapLearnSpells(CalcState *state)
{
  Assert(state->top >= 7);
  u32 count = (u32)state->stack[--state->top];
  u32 classList = (u32)state->stack[--state->top];
  u32 attrs = (u32)state->stack[--state->top];
  u32 school = (u32)state->stack[--state->top];
  i32 maxLevel = state->stack[--state->top];
  i32 minLevel = state->stack[--state->top];
  u32 title = (u32)state->stack[--state->top];

  Card **cands = 0;
  for (u32 i = 0; i < NumSpells(); i++) {
    Card *spell = GetSpellAt(i);
    i32 level = SpellLevel(spell);
    if (level < minLevel || level > maxLevel) continue;
    if (school && SpellSchool(spell) != school) continue;
    if ((SpellAttrs(spell) & attrs) != attrs) continue;
    if (!SpellInClass(classList, spell->id)) continue;
    if (SpellKnown(spell->id)) continue;
    VecPush(cands, spell);
  }
  u32 num = VecCount(cands);
  if (num == 0) { FreeVec(cands); return; }

  bool *checked = Alloc((num + 1) * sizeof(bool));
  for (u32 i = 0; i <= num; i++) checked[i] = false;
  RunChooseN(GetString(title), cands, checked, nil, count);

  for (u32 i = 0; i < num; i++) {
    if (checked[i]) LearnSpell(cands[i]->id);
  }
  Free(checked);
  FreeVec(cands);
}

/*
The remembered spell picks — the setup-item contract (design.md
"Leveling Up"): a Choose-N pre-checked with the item's earlier picks,
re-running EDITS the set, and spells some other source already owns
(learned into the book, claimed by another feature) list DISABLED.
Both traps push the row value: the chosen spell for a single pick, a
bare checked flag (1) for several, 0 when none are picked.

<title> <minLevel> <maxLevel> <school> <attrs> <known> <slots>
^ChooseSpells — CLAIMS: the current entity's named state slots hold the
chosen ids (Magic Initiate, Fey Touched); nothing is learned. known 1
restricts to the book (Spell Mastery choosing FROM known spells) and
drops the foreign-spell disabling — claiming a known spell is the
point there; other features' claims stay disabled either way.

<title> <minLevel> <maxLevel> <school> <attrs> <count> ^LearnPicks —
LEARNS: the picks go into the book tagged with the current entity as
their SOURCE (Spellcasting's Cantrips and Spellbook, a savant's free
spells); the memory IS the source tag — no slots — and removed picks
are forgotten.
*/
static bool InIdVec(u32 *ids, u32 id)
{
  for (u32 i = 0; i < VecCount(ids); i++) {
    if (ids[i] == id) return true;
  }
  return false;
}

// the shared dialog half: candidates by filter, own picks pre-checked,
// foreign spells disabled; returns the checked ids (vec, caller frees)
// and reports the row value through *value
static u32 *PickSession(u32 title, i32 minLevel, i32 maxLevel, u32 school,
    u32 attrs, u32 classList, bool knownOnly, u32 count, u32 *own, i32 *value)
{
  Card **cands = 0;
  for (u32 i = 0; i < NumSpells(); i++) {
    Card *spell = GetSpellAt(i);
    i32 level = SpellLevel(spell);
    if (level < minLevel || level > maxLevel) continue;
    if (school && SpellSchool(spell) != school) continue;
    if ((SpellAttrs(spell) & attrs) != attrs) continue;
    if (!SpellInClass(classList, spell->id)) continue;
    if (knownOnly && !SpellKnown(spell->id)) continue;
    VecPush(cands, spell);
  }
  u32 num = VecCount(cands);
  u32 *picks = 0;
  *value = 0;

  if (num > 0) {
    bool *checked = Alloc((num + 1) * sizeof(bool));
    bool *disabled = Alloc(num * sizeof(bool));
    for (u32 i = 0; i < num; i++) {
      u32 id = cands[i]->id;
      checked[i] = InIdVec(own, id);
      disabled[i] = !checked[i] &&
          (knownOnly ? SpellLocked(id) : SpellKnown(id) || SpellLocked(id));
    }
    RunChooseN(GetString(title), cands, checked, disabled, count);
    for (u32 i = 0; i < num; i++) {
      if (checked[i]) VecPush(picks, cands[i]->id);
    }
    if (count == 1) *value = VecCount(picks) ? (i32)picks[0] : 0;
    else *value = VecCount(picks) ? 1 : 0;
    Free(checked);
    Free(disabled);
  }
  FreeVec(cands);
  return picks;
}

void TrapChooseSpells(CalcState *state)
{
  Assert(state->top >= 8);
  i32 *slots = ClaimList(state, (u32)state->stack[--state->top]);
  bool knownOnly = state->stack[--state->top] != 0;
  u32 classList = (u32)state->stack[--state->top];
  u32 attrs = (u32)state->stack[--state->top];
  u32 school = (u32)state->stack[--state->top];
  i32 maxLevel = state->stack[--state->top];
  i32 minLevel = state->stack[--state->top];
  u32 title = (u32)state->stack[--state->top];
  u32 count = VecCount(slots);
  void *entity = CurrentEntity();

  u32 *own = 0;
  for (u32 i = 0; i < count; i++) {
    i32 *slot = FeatureStateSlot(entity, (u32)slots[i]);
    Assert(slot);
    if (*slot) VecPush(own, (u32)*slot);
  }

  i32 value;
  u32 *picks = PickSession(title, minLevel, maxLevel, school, attrs,
      classList, knownOnly, count, own, &value);
  for (u32 i = 0; i < count; i++) {
    i32 *slot = FeatureStateSlot(entity, (u32)slots[i]);
    *slot = i < VecCount(picks) ? (i32)picks[i] : 0;
  }
  InvalidatePrepared();  // claims read these slots

  FreeVec(picks);
  FreeVec(own);
  FreeVec(slots);
  state->stack[state->top++] = value;
}

void TrapLearnPicks(CalcState *state)
{
  Assert(state->top >= 7);
  u32 count = (u32)state->stack[--state->top];
  u32 classList = (u32)state->stack[--state->top];
  u32 attrs = (u32)state->stack[--state->top];
  u32 school = (u32)state->stack[--state->top];
  i32 maxLevel = state->stack[--state->top];
  i32 minLevel = state->stack[--state->top];
  u32 title = (u32)state->stack[--state->top];
  u32 source = CurrentSourceId();

  u32 *own = 0;  // my earlier learns in this filter
  for (u32 i = 0; i < NumKnown(); i++) {
    if (KnownSourceAt(i) != source) continue;
    Card *spell = FindSpell(KnownSpellAt(i));
    if (!spell) continue;
    i32 level = SpellLevel(spell);
    if (level < minLevel || level > maxLevel) continue;
    if (school && SpellSchool(spell) != school) continue;
    if ((SpellAttrs(spell) & attrs) != attrs) continue;
    VecPush(own, KnownSpellAt(i));
  }

  i32 value;
  u32 *picks = PickSession(title, minLevel, maxLevel, school, attrs,
      classList, false, count, own, &value);
  for (u32 i = 0; i < VecCount(own); i++) {
    if (!InIdVec(picks, own[i])) ForgetSpell(own[i]);
  }
  for (u32 i = 0; i < VecCount(picks); i++) {
    if (!InIdVec(own, picks[i])) LearnSpell(picks[i]);
  }

  FreeVec(picks);
  FreeVec(own);
  state->stack[state->top++] = value;
}

// the picker --------------------------------------------------------------


static Card **pickerSpells = 0;  // vec, parallel to the menu items
static MenuItem *pickerItems = 0; // vec
static i16 pickerPinned = 0;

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
Spellcasting's Prepare Spell flow: one Choose-N dialog over the book's
LEVELED spells against PreparedSpells, pre-checked with the current
prepared set; committing syncs the user list to the checks. Cantrips
never appear — 2024 cantrips are known, not prepared ("You know three
Wizard cantrips of your choice"): a known cantrip is always ready, via
the claim in ^PreparedList. Feature-claimed (locked) spells stay out too;
they're prepared regardless and don't count against the maximum
(design.md "Magic Initiate").

Single-swap mode below is Memorize Spell's flow: leveled spells only,
already-prepared ones dimmed (the swap flow chooses what they replace),
and the picker closes after one successful prepare.
*/
static void PrepareLeveled(void)
{
  u32 max = StatValue("PreparedSpells");
  Card **cands = 0;
  for (u32 i = 0; i < NumSpells(); i++) {
    Card *spell = GetSpellAt(i);
    if (!SpellKnown(spell->id)) continue;  // preparing draws from the book
    if (SpellLevel(spell) == 0) continue;
    if (SpellLocked(spell->id)) continue;
    VecPush(cands, spell);
  }
  u32 num = VecCount(cands);
  if (num == 0) { FreeVec(cands); return; }

  bool *checked = Alloc((num + 1) * sizeof(bool));
  for (u32 i = 0; i < num; i++) checked[i] = SpellPrepared(cands[i]->id);
  RunChooseN("Prepare Spells", cands, checked, nil, max);

  for (u32 i = 0; i < num; i++) {
    bool has = SpellPrepared(cands[i]->id);
    if (checked[i] && !has) PrepareSpell(cands[i]->id);
    if (!checked[i] && has) UnprepareSpell(cands[i]->id);
  }
  Free(checked);
  FreeVec(cands);
}

static Card **prepSpells = 0;   // vec, parallel to the menu items
static MenuItem *prepItems = 0;  // vec

static void PrepRefresh(void)
{
  for (u32 i = 0; i < VecCount(prepSpells); i++) {
    Card *spell = prepSpells[i];
    bool prep = SpellPrepared(spell->id);
    prepItems[i].detail = prep ? prepStrs[SpellLevel(spell)] : levelStrs[SpellLevel(spell)];
    prepItems[i].disabled = prep;
  }
}

static void PrepSelect(Menu *menu, i32 index)
{
  RunSpellDetail(prepSpells[index]);
  PrepRefresh();
}

static void RunMemorizeSwap(void)
{
  prepSpells = 0;
  prepItems = 0;

  for (u32 i = 0; i < NumSpells(); i++) {
    Card *spell = GetSpellAt(i);
    if (!SpellKnown(spell->id)) continue;  // preparing draws from the book
    if (SpellLevel(spell) == 0) continue;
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
    PrepareWithSwap(spell);
    PrepRefresh();
    if (PreparedVersion() != version) break;
  }

  FreeVec(prepSpells);
  FreeVec(prepItems);
  prepSpells = 0;
  prepItems = 0;
}

void RunPreparePicker(void)
{
  PrepareLeveled();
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
  RunMemorizeSwap();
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
  // cantrips are known, not prepared (2024: "You know three Wizard
  // cantrips of your choice") — every known cantrip is claimed ready
  for (u32 i = 0; i < NumKnown(); i++) {
    u32 id = KnownSpellAt(i);
    if (SpellLevel(GetSpell(id)) == 0) VecPush(copy, (i32)id);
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
  // the whole book gets slot offers, not just the prepared list: casting
  // an UNPREPARED book spell is allowed behind CastSpell's confirm gate
  // (claims are prepared without being known, hence the pair)
  if (SpellPrepared(spellId) || SpellKnown(spellId)) {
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


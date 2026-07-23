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
free-cast features offer their gated casts. A single ENABLED offer with
no other rows runs directly; any other non-empty collection shows the
menu; none at all means the spell can't currently be cast. A chosen
action runs with spellId and performs its own expenditure and the cast —
consumption stays with the feature that offered. An offer with action 0
is a DISABLED row (a spent slot level); used/total declare its pool for
the row's charges strip (0 total: none).

*/

typedef struct {
  u8 *action;   // a quote in the callback's code; nil = a DISABLED row
  u32 label;    // string hash for the menu
  i32 used;     // the offer's expendable pool, for the row's charges
  i32 total;    // strip; total 0 draws none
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
    Assert(VecCount(list) % 4 == 0);
    for (u32 i = 0; i < VecCount(list); i += 4) {
      CastOffer offer = {(u8*)list[i], (u32)list[i+1], list[i+2], list[i+3],
                         owner};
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
  Assert(offer->action);  // a disabled row is unchoosable
  void *prev = SetCurrentEntity(offer->owner);
  CalcState st;
  InitCalcState(&st);
  st.stack[st.top++] = (i32)spell->id;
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

// the row's charges strip is the offer's own declared pool
static bool CastOfferCharges(Menu *menu, u32 index, i32 *total, i32 *used)
{
  CastOffer *offer = &castMenuOffers[index];
  if (offer->total <= 0) return false;
  *total = offer->total;
  *used = offer->used;
  return true;
}

// Runs the cast flow for a spell: 1 = cast, 0 = cancelled, -1 = no offers.
// A cast declined at CastSpell's confirm gate (a Verbal spell while mute)
// reports as cancelled, so entry points return the player where they were.
i32 RunCastOffers(Card *spell)
{
  CastOffer *offers = CollectCastOffers(spell);
  u32 count = VecCount(offers);
  u32 enabled = 0;
  for (u32 i = 0; i < count; i++) {
    if (offers[i].action) enabled++;
  }
  i32 result;

  if (count == 0) {
    result = -1;
  } else if (count == 1 && enabled == 1) {
    ClearCastCancelled();
    RunOffer(spell, &offers[0]);
    result = LastCastCancelled() ? 0 : 1;
  } else {
    // the menu shows every row — disabled ones dim with their filled
    // strips, so a spent lower level makes the upcast visible (and an
    // all-disabled menu explains "why can't I": [B] backs out)
    MenuItem *items = Alloc(count * sizeof(MenuItem));
    for (u32 i = 0; i < count; i++) {
      items[i].label = GetString(offers[i].label);
      items[i].handler = nil;
      items[i].detail = nil;
      items[i].disabled = offers[i].action == nil;
      items[i].leaf = false;
    }
    castMenuOffers = offers;
    Menu menu;
    InitMenu(&menu, items, count);
    menu.onSelect = CastOfferSelect;
    menu.rowCharges = CastOfferCharges;
    for (u32 i = 0; i < count; i++) {
      if (offers[i].action) { menu.selected = i; break; }
    }
    i16 chargesW = 0;
    for (u32 i = 0; i < count; i++) {
      if (offers[i].total > 0) {
        chargesW = Max(chargesW, ChargesWidth(offers[i].total));
      }
    }
    if (chargesW) WidenMenu(&menu, (i16)(chargesW + 10));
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
<title> <minLevel> <maxLevel> <school> <attrs> <classList> <count>
^LearnSpells: the Choose-N learn dialog. Lists every matching spell not
already known; committing learns each checked spell. The filter is the
standard one: school 0 = any, attrs a mask all of which must be set,
classList the class spell list the candidates must belong to.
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

// <spellId> ^Castable: whether any ENABLED offer can cast it right now
// (disabled rows are information, not castability)
void TrapCastable(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[state->top - 1];
  CastOffer *offers = CollectCastOffers(GetSpell(spellId));
  i32 castable = 0;
  for (u32 i = 0; i < VecCount(offers); i++) {
    if (offers[i].action) castable = 1;
  }
  state->stack[state->top - 1] = castable;
  FreeVec(offers);
}

// <spellId> <level> ^ExpendCast: expends the slot (0 expends nothing, a
// negative level free-casts at that level — a Spell Scroll) and casts,
// firing "spellcast"
void TrapExpendCast(CalcState *state)
{
  Assert(state->top >= 2);
  i16 level = (i16)state->stack[--state->top];
  u32 spellId = (u32)state->stack[--state->top];
  CastSpell(GetSpell(spellId), level);
}

// ^CastCancelled -- 0|1: whether the most recent cast was declined at its
// confirm gate (a Verbal spell while mute, a concentration break). A Spell
// Scroll reads it after ^ExpendCast so an interrupted cast doesn't burn the
// scroll ("If the casting is interrupted, the scroll isn't lost").
void TrapCastCancelled(CalcState *state)
{
  state->stack[state->top++] = LastCastCancelled() ? 1 : 0;
}

// the level-group picker rows, shared by ^PickSpell's inner menu detail
static Card **pickCands;
static char *pickLevelLabels[] = {
  "Cantrips", "Level 1", "Level 2", "Level 3", "Level 4",
  "Level 5", "Level 6", "Level 7", "Level 8", "Level 9",
};

static void PickSpellSelect(Menu *menu, i32 index)
{
  RunSpellDetail(pickCands[index]);
}

// one level's spells as a single-select menu; on a pick, stores the chosen
// id in *out and returns true
static bool PickSpellFromLevel(char *title, i32 level, u32 current, u32 *out)
{
  Card **cands = 0;   // vec
  MenuItem *items = 0;  // vec
  u32 sel = 0;
  for (u32 i = 0; i < NumSpells(); i++) {
    Card *spell = GetSpellAt(i);
    if (SpellLevel(spell) != level) continue;
    if (spell->id == current) sel = VecCount(items);
    VecPush(cands, spell);
    MenuItem item = {0};
    item.label = GetString(spell->id);
    VecPush(items, item);
  }
  pickCands = cands;
  Menu menu;
  InitMenuTitled(&menu, title, items, VecCount(items));
  menu.selected = sel;
  menu.onSelect = PickSpellSelect;
  i32 choice = RunMenu(&menu);
  bool picked = choice >= 0;
  if (picked) *out = cands[choice]->id;
  pickCands = 0;
  FreeVec(cands);
  FreeVec(items);
  return picked;
}

// <title> <current> ^PickSpell -- spellId: a single spell chosen from the
// whole database, browsed by level; current (0 = none) preselects its
// level. Pushes the chosen id, or 0 when dismissed (leaving current as-is
// is the caller's job — 0 means "no change").
void TrapPickSpell(CalcState *state)
{
  Assert(state->top >= 2);
  u32 current = (u32)state->stack[--state->top];
  u32 title = (u32)state->stack[--state->top];

  u32 avail[ArrayCount(pickLevelLabels)] = {0};
  for (u32 i = 0; i < NumSpells(); i++) avail[SpellLevel(GetSpellAt(i))]++;

  MenuItem items[ArrayCount(pickLevelLabels)] = {0};
  for (u32 i = 0; i < ArrayCount(pickLevelLabels); i++) {
    items[i].label = pickLevelLabels[i];
    items[i].disabled = avail[i] == 0;
  }
  Menu menu;
  InitMenuTitled(&menu, GetString(title), items, ArrayCount(pickLevelLabels));
  if (current) menu.selected = (u32)SpellLevel(GetSpell(current));

  // [B] in a level's list returns here; picking a spell closes both
  for (;;) {
    i32 level = RunMenu(&menu);
    if (level < 0) { state->stack[state->top++] = 0; return; }
    u32 chosen = 0;
    if (PickSpellFromLevel(pickLevelLabels[level], level, current, &chosen)) {
      state->stack[state->top++] = chosen;
      return;
    }
  }
}

// <spellId> <current> ^PickLevel -- level: the cast level for a Spell
// Scroll of this spell — a menu from the spell's own level up to 9,
// preselected at current. A cantrip has only one level, returned without a
// menu. On dismiss, keeps current (floored at the spell's base level).
void TrapPickLevel(CalcState *state)
{
  Assert(state->top >= 2);
  i32 current = state->stack[--state->top];
  u32 spellId = (u32)state->stack[--state->top];
  i32 base = SpellLevel(GetSpell(spellId));
  if (base <= 0) { state->stack[state->top++] = 0; return; }

  MenuItem items[ArrayCount(pickLevelLabels)] = {0};
  i32 rowLevel[ArrayCount(pickLevelLabels)];
  u32 n = 0, sel = 0;
  for (i32 lv = base; lv < (i32)ArrayCount(pickLevelLabels); lv++) {
    if (lv == current) sel = n;
    items[n].label = pickLevelLabels[lv];
    rowLevel[n] = lv;
    n++;
  }
  Menu menu;
  InitMenuTitled(&menu, "Scroll Level", items, n);
  menu.selected = sel;
  i32 choice = RunMenu(&menu);
  i32 result = choice >= 0 ? rowLevel[choice] : Max(current, base);
  state->stack[state->top++] = result;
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

// <spellId> ^SpellLevel: the record's spell level (0 = cantrip)
void TrapSpellLevel(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[state->top - 1];
  state->stack[state->top - 1] = SpellLevel(GetSpell(spellId));
}

// <spellId> ^SpellPrepared: in the prepared union? (the user list, the
// claims, known cantrips) — castoffers' ready gate, with ^SpellKnown
void TrapSpellPrepared(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[state->top - 1];
  state->stack[state->top - 1] = SpellPrepared(spellId);
}

// ^SpellDuration: a label of the building effect instance's spell duration
// — the generic spell effect's widget (see effect.c), and any authored
// companion's. The generic instance carries the spell in its version; an
// authored companion is version 0 but shares the spell's name, so its own
// def id resolves the spell.
void TrapSpellDuration(CalcState *state)
{
  Effect *effect = BuildingEffect();
  Assert(effect);
  Card *spell = GetSpell(effect->version ? effect->version : effect->def->id);
  state->stack[state->top++] = (i32)NewLabelView(GetString(SpellDuration(spell)));
}


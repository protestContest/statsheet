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
action runs with spellId (contract spellId -- level) and performs its own
expenditure and the cast, ending in ^ExpendCast (a slot) or ^FreeCast
(none); it leaves the effective level cast, or -1 when a confirm gate
declined — consumption stays with the feature that offered. An offer with
action 0 is a DISABLED row (a spent slot level); used/total declare its
pool for the row's charges strip (0 total: none).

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
  u32 hookId = HashStr("castoffers");
  HookSnap *snap = SnapshotHookVec(hookId);
  for (u32 n = 0; n < VecCount(snap); n++) {
    void *owner = snap[n].owner;
    if (!HookStillLive(hookId, snap[n].code, owner)) continue;
    void *prev = SetCurrentEntity(owner);  // the callback may read state
    CalcState st;
    InitCalcState(&st);
    st.stack[st.top++] = (i32)spell->id;
    st.pc = snap[n].code;
    Eval(&st);
    Assert(st.top == 1);
    Assert(st.auxTop == 0);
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

// runs a chosen offer's action (contract spellId -- level) and returns the
// effective level cast, or -1 when a confirm gate declined
static i32 RunOffer(Card *spell, CastOffer *offer)
{
  Assert(offer->action);  // a disabled row is unchoosable
  void *prev = SetCurrentEntity(offer->owner);
  CalcState st;
  InitCalcState(&st);
  st.stack[st.top++] = (i32)spell->id;
  st.pc = offer->action;
  Eval(&st);
  Assert(st.top == 1);
  Assert(st.auxTop == 0);
  i32 level = st.stack[--st.top];
  FreeContext(&st);
  SetCurrentEntity(prev);
  return level;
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

// Runs the cast flow for a spell and returns the offer action's own result:
// the effective level cast (>= 0), -1 when the player backed out (a menu
// dismissal, or a confirm gate declined), or -2 when the spell has no offer
// at all. ^Cast forwards this; an entry point that alerts "nothing to cast"
// tests for -2 (a backed-out cast leaves the player where they were).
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
    result = -2;
  } else if (count == 1 && enabled == 1) {
    result = RunOffer(spell, &offers[0]);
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
    result = choice >= 0 ? RunOffer(spell, &offers[choice]) : -1;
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
result back out of it; [B] CANCELS — only Done commits, and the caller
discards checked[] on a false return.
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
static bool RunChooseN(char *title, Card **cands, bool *checked,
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
  return cl.close;  // Done committed; [B] cancelled — discard checked[]
}

// <spellIds> ^LearnSpells: learn each id in the list, source-tagged to the
// CURRENT entity (LearnSpell records the learner — revoking it forgets
// them); already-known ids no-op. A learn row is ^ChooseSpells followed by
// ^ForgetSpells (the prior picks) then this.
void TrapLearnSpells(CalcState *state)
{
  Assert(state->top >= 1);
  // borrowed, not claimed: card code holds the id across the call (the
  // learn-row diff reads its prev list twice); the context frees it
  i32 *ids = GetList(state, (u32)state->stack[--state->top]);
  for (u32 i = 0; i < VecCount(ids); i++) LearnSpell((u32)ids[i]);
}

// <spellIds> ^ForgetSpells: forget each id in the list; unknown ids no-op.
// The diff idiom for a learn row: prev ^ForgetSpells picks ^LearnSpells.
void TrapForgetSpells(CalcState *state)
{
  Assert(state->top >= 1);
  i32 *ids = GetList(state, (u32)state->stack[--state->top]);
  for (u32 i = 0; i < VecCount(ids); i++) ForgetSpell((u32)ids[i]);
}

static bool InIdList(i32 *ids, u32 id)
{
  for (u32 i = 0; i < VecCount(ids); i++) {
    if ((u32)ids[i] == id) return true;
  }
  return false;
}

/*
title minLevel maxLevel school flags class known prechecked count -- picks/0
^ChooseSpells — the PURE Choose-N spell dialog (design.md "Leveling Up").
Filters: school 0 = any, flags a mask all of which must be set, class a
class-list hash (0 = any); known 1 restricts to the book (Spell Mastery
choosing FROM known spells) and drops the foreign-spell disabling.
prechecked (a list id, 0 = none) seeds the checks; count caps them.
Returns the picked ids as a list, or 0 when no candidate matched. NO
memory, NO side effects — the choice-sheet slots remember, the action
applies (a learn row follows with ^ForgetSpells/^LearnSpells; Magic
Initiate, Spell Mastery store into their slots). Spells another source
already learned or claimed list DISABLED unless they are prechecked.
*/
void TrapChooseSpells(CalcState *state)
{
  Assert(state->top >= 9);
  u32 count = (u32)state->stack[--state->top];
  u32 preId = (u32)state->stack[--state->top];
  bool knownOnly = state->stack[--state->top] != 0;
  u32 classList = (u32)state->stack[--state->top];
  u32 flags = (u32)state->stack[--state->top];
  u32 school = (u32)state->stack[--state->top];
  i32 maxLevel = state->stack[--state->top];
  i32 minLevel = state->stack[--state->top];
  u32 title = (u32)state->stack[--state->top];
  // borrowed: the caller's choices list often doubles as prechecked and
  // is read again after the dialog (the learn rows' forget-old pass)
  i32 *prechecked = preId ? GetList(state, preId) : 0;  // 0 = none

  Card **cands = 0;
  for (u32 i = 0; i < NumSpells(); i++) {
    Card *spell = GetSpellAt(i);
    i32 level = SpellLevel(spell);
    if (level < minLevel || level > maxLevel) continue;
    if (school && SpellSchool(spell) != school) continue;
    if ((SpellAttrs(spell) & flags) != flags) continue;
    if (!SpellInClass(classList, spell->id)) continue;
    if (knownOnly && !SpellKnown(spell->id)) continue;
    VecPush(cands, spell);
  }
  u32 num = VecCount(cands);
  if (num == 0) {
    FreeVec(cands);
    state->stack[state->top++] = 0;
    return;
  }

  bool *checked = Alloc((num + 1) * sizeof(bool));
  bool *disabled = Alloc(num * sizeof(bool));
  for (u32 i = 0; i < num; i++) {
    u32 id = cands[i]->id;
    checked[i] = InIdList(prechecked, id);
    disabled[i] = !checked[i] &&
        (knownOnly ? SpellLocked(id) : SpellKnown(id) || SpellLocked(id));
  }
  bool committed = RunChooseN(GetString(title), cands, checked, disabled,
      count);

  i32 result = 0;  // [B] cancels: no picks, the action's lone-0 path
  if (committed) {
    i32 *picks = 0;
    VecMakeRoom(picks, 1);  // a committed empty selection is still a list
    for (u32 i = 0; i < num; i++) {
      if (checked[i]) VecPush(picks, (i32)cands[i]->id);
    }
    result = (i32)AddList(state, picks);
  }
  Free(checked);
  Free(disabled);
  FreeVec(cands);
  state->stack[state->top++] = result;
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
  if (RunChooseN("Prepare Spells", cands, checked, nil, max)) {
    for (u32 i = 0; i < num; i++) {
      bool has = SpellPrepared(cands[i]->id);
      if (checked[i] && !has) PrepareSpell(cands[i]->id);
      if (!checked[i] && has) UnprepareSpell(cands[i]->id);
    }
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
slot menu, expenditure, "spellcast" — and pushes the effective level cast
that the offer action returned: the slot expended, or a free cast's level
(0 for a cantrip); -1 when the player backed out or no offer could cast it.
*/
void TrapCast(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[--state->top];
  i32 level = RunCastOffers(GetSpell(spellId));
  state->stack[state->top++] = level < 0 ? -1 : level;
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

// <spellId> <slotLevel> ^ExpendCast -- level: expends that slot (>= 1, >=
// the spell's own level) and casts, firing "spellcast"; pushes the effective
// level cast, or -1 when a confirm gate declined. A slotless cast is
// ^FreeCast.
void TrapExpendCast(CalcState *state)
{
  Assert(state->top >= 2);
  i16 slotLevel = (i16)state->stack[--state->top];
  u32 spellId = (u32)state->stack[--state->top];
  state->stack[state->top++] = CastSpell(GetSpell(spellId), slotLevel);
}

// <spellId> <level> ^FreeCast -- level': casts without a slot, at the greater
// of level and the spell's own (0 = the spell's own: a cantrip's 0, a
// free-cast offer, a Spell Scroll's written level). Fires "spellcast" with
// slot 0; pushes the effective level cast, or -1 when a confirm gate
// declined — the −1 an offer action refunds a pre-spent toggle on, and a
// Spell Scroll reads so an interrupted cast doesn't burn the scroll.
void TrapFreeCast(CalcState *state)
{
  Assert(state->top >= 2);
  i16 level = (i16)state->stack[--state->top];
  u32 spellId = (u32)state->stack[--state->top];
  state->stack[state->top++] = FreeCast(GetSpell(spellId), level);
}

// ^SlotOffers' C-owned action quotes: statlang run with spellId on the stack
// (the offer-action contract spellId -- level), indexed by slot level. Index
// 0 is the cantrip "Cast" row (a free cast at the spell's own level); index
// L expends slot L. Bytecode is source text, so these run directly.
static char *slotActions[] = {
  "0 ^FreeCast", "1 ^ExpendCast", "2 ^ExpendCast", "3 ^ExpendCast",
  "4 ^ExpendCast", "5 ^ExpendCast", "6 ^ExpendCast", "7 ^ExpendCast",
  "8 ^ExpendCast", "9 ^ExpendCast",
};
static char *slotLabels[] = {
  "Cast", "Level 1", "Level 2", "Level 3", "Level 4",
  "Level 5", "Level 6", "Level 7", "Level 8", "Level 9",
};

// <spellId> ^SlotOffers -- offers: the standard Spellcasting slot economy as
// a list of (action, label, used, total) quads — Spellcasting's whole
// "castoffers" answer. The ready gate (prepared or in the book — an
// unprepared book spell casts behind the cast path's confirm gate) yields
// no offers when unmet. A cantrip offers the bare "Cast" row; a leveled
// spell offers one row per unlocked slot level from its own level up, each
// enabled (expending that slot) while a slot remains, disabled (action 0)
// with its strip filled when spent. The row actions are C-owned constants,
// so the quad protocol stays uniform with authored castoffers.
void TrapSlotOffers(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[--state->top];
  Card *spell = GetSpell(spellId);

  i32 *list = 0;
  VecMakeRoom(list, 1);  // a no-offer answer is still a list ({}), never 0

  if (SpellPrepared(spellId) || SpellKnown(spellId)) {  // the ready gate
    i32 level = SpellLevel(spell);
    if (level == 0) {
      VecPush(list, (i32)(u8*)slotActions[0]);
      VecPush(list, (i32)InternString(slotLabels[0], StrLen(slotLabels[0])));
      VecPush(list, 0);
      VecPush(list, 0);
    } else {
      for (i16 lv = (i16)level; lv <= MaxSlotLevel(); lv++) {
        if (SlotsTotal(lv) <= 0) continue;  // level not unlocked
        i32 used = SlotsUsed(lv), total = SlotsTotal(lv);
        VecPush(list, used < total ? (i32)(u8*)slotActions[lv] : 0);
        VecPush(list, (i32)InternString(slotLabels[lv], StrLen(slotLabels[lv])));
        VecPush(list, used);
        VecPush(list, total);
      }
    }
  }
  state->stack[state->top++] = (i32)AddList(state, list);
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

// <spellId> ^SpellFlags: the spell's flag bits
void TrapSpellFlags(CalcState *state)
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

// <spellId> ^SpellDuration -- hash: the record's duration hash (an interned
// display string), a plain record read like ^SpellSchool. An authored
// companion's duration row is "<Name>" ^SpellDuration ^Label; the generic
// "Spell (Name)" row builds the same display in C (effect.c).
void TrapSpellDuration(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[state->top - 1];
  state->stack[state->top - 1] = (i32)SpellDuration(GetSpell(spellId));
}


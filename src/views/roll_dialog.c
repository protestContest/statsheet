#include "kit.h"
#include "feature.h"
#include "effect.h"
#include "item.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"
#include "hooks.h"
#include "traps.h"
#include "stats.h"

#define maxDice     40
#define maxResults  (2*MAX_DICE_GROUPS*maxDice + 1)
#define maxOffers   10

#define cursorTile  512
#define dieBaseTile 576  // first OBJ tile past the resident static sheet
#define dieFrames   4
#define dieTiles    64   // 64x64 object = 8x8 tiles per frame
#define animTicks   60   // roll animation duration in ticks

#define dieSize     48   // die art is 48x48 within the 64x64 object
#define winWidth    (SCREEN_W - 2)  // 1px margin each side

#define colCount    0
#define colDie      1
#define colMod      2

// rows are one line height: field controls use horizontal arrows
#define fieldPitch  (LineHeight() + 2)
#define maxVisibleGroups 3
#define checkPitch  (LineHeight() + 2)
#define labelGap    5   // between a checkbox and its label

static const i16 dieTypes[] = {4, 6, 8, 10, 12, 20, 100};
static const char *dieRes[] = {
  "d4.gif", "d6.gif", "d8.gif", "d10.gif", "d12.gif", "d20.gif", "d10.gif",
};

/*
One dialog serves every roll; the type bits select its options. Selection
moves through the group fields, the option checkboxes, the results row (once
rolled), and the buttons. The results are a snapshot of the spec as rolled;
editing the spec afterward doesn't disturb them until the next roll.

The dialog is also the roll flow from design.md: the preroll hook fires
before it opens and the postroll hook when the dice land; offered actions
appear as buttons beside the default one. Choosing an offer runs the action
over the open dialog, so dialogs the action shows (a die picker) stack above
it. An action that cancels just returns, leaving the dialog intact; one that
proceeds calls ^DismissModal and starts the next flow with ^Reroll.
*/

typedef struct {
  u8 *action;   // a quote in the callback's code
  u32 label;    // string hash for the button
  void *owner;  // the offering card: current entity when the action runs
  u32 hookId;   // with code: the registration, to check the owner's still
  u8 *code;     // there before using it (OfferOwner)
} HookOffer;

// the offer's owner, or nil when it was removed since the offer was made
static void *OfferOwner(HookOffer *o)
{
  return HookStillLive(o->hookId, o->code, o->owner) ? o->owner : nil;
}

typedef struct {
  View asView;
  char *title;
  char *info;  // provenance line under the title; see "Dialog info text"
  u32 type;
  DiceGroup groups[MAX_DICE_GROUPS];
  i16 numGroups;
  i16 sel;
  bool pressed;    // a button is held down
  bool inlineEdit; // a field control is running: not a covering modal
  bool animating;
  u32 animEnd;
  // the roll, snapshotted when the dice land
  bool rolled;
  i32 results[maxResults];
  i16 numResults;
  i16 keptSlot;    // boxed result slot for a two-die test, -1 otherwise
  i32 total;
  i16 nat;
  // the flow
  HookOffer preOffers[maxOffers];
  HookOffer postOffers[maxOffers];
  i16 numPreOffers, numPostOffers;
  i32 dc;           // nonzero: the roll is judged (see HasVerdict)
  bool hitMiss;     // an attack flow's attack roll: Hit/Miss, no DC
  i16 outcome;      // 1 pass/hit, 0 fail/miss, -1 undecided/dismissed
  bool autoRoll;    // a ^Reroll entry: roll immediately on activation
  // layout, computed per visit
  i16 rowsTop, checksTop, dieY, natTop, resultsTop, buttonTop, colCenter;
  i16 infoTop, infoLines;
  i16 dieLoaded;   // die index currently in the sprite, -1 if none
  // the group fields, as standard controls run modally on [A]
  EditNumView counts[MAX_DICE_GROUPS];
  SelectView dies[MAX_DICE_GROUPS];
  EditNumView mods[MAX_DICE_GROUPS];
  // the groups grid lives in a bordered scroll view: selecting the box and
  // pressing [A] moves focus inside, where Up/Down pick the group row and
  // Left/Right the field; [B] returns to the dialog's row selection
  View groupsList;         // scroll child; field bounds are content coords
  ScrollView groupsScroll;
  Rect groupsBox;          // the always-visible border
  bool inGroups;
  i16 gRow, gCol;
} RollDialog;

static RollDialog dialog;
static bool inited = false;
static bool seeded = false;

static SpriteDef cursorDef = { SpriteSize8x8, 0, 0, 1, {cursorTile} };
static SpriteDef dieDef = {
  SpriteSize64x64, 1, 5, dieFrames,
  {dieBaseTile, dieBaseTile + dieTiles, dieBaseTile + 2*dieTiles, dieBaseTile + 3*dieTiles},
};

static u32 cursor;
static u32 dieSprite;
static bool spritesMade = false;

/*
The ambient roll: the open dialog's spec and results, published as lists in
the flow context so the roll traps reach them with no stack threading — the
roll is "owned by the dialog" (design.md "Rolling Dice"). Callbacks receive
only the type word; ^AddGroup/^SetAdv/^RollTotal/^PickDie and the raw-slot
hatches ^RollSpec/^RollResults operate on this. Nested rolls save and
restore the pair, exactly as the current entity does (hooks.c).
*/
typedef struct { u32 spec, results; bool live; } AmbientRoll;
static AmbientRoll ambient;

static AmbientRoll SetAmbientRoll(u32 spec, u32 results)
{
  AmbientRoll prev = ambient;
  ambient.spec = spec;
  ambient.results = results;
  ambient.live = true;
  return prev;
}

static void RestoreAmbientRoll(AmbientRoll prev) { ambient = prev; }

static bool IsTest(RollDialog *d) { return (d->type & ROLL_D20TEST) != 0; }
static i16 NumChecks(RollDialog *d) { return IsTest(d) ? 2 : 1; }

// the grid's last row is "Add Dice", present while another group fits
static bool HasAddRow(RollDialog *d) { return d->numGroups < MAX_DICE_GROUPS; }
static i16 GridRows(RollDialog *d) { return d->numGroups + (HasAddRow(d) ? 1 : 0); }

/*
Buttons: hook offers, then the default button. The default is "Roll" before
rolling; after, "OK" (dismiss) for typed rolls, or "Reroll" for a generic
roll, which can be rolled again freely.
*/
static HookOffer *CurOffers(RollDialog *d)
{
  return d->rolled ? d->postOffers : d->preOffers;
}

static i16 CurNumOffers(RollDialog *d)
{
  return d->rolled ? d->numPostOffers : d->numPreOffers;
}

/*
A DC'd roll ends in a judged outcome: Fail and Pass replace OK, with the
total-vs-DC suggestion pre-selected. The player examines the roll (NAT
badge included) and decides — the app suggests, the human judges, and
house rules stay with the human. An attack flow's attack roll is the same
machinery with Hit and Miss and no DC: the AC is the DM's, so the nat
drives the suggestion (nat 1 suggests Miss; anything else, Hit).
*/
static bool HasVerdict(RollDialog *d) { return d->rolled && (d->dc != 0 || d->hitMiss); }

static char *VerdictLabel(RollDialog *d, bool pass)
{
  if (d->hitMiss) return pass ? "Hit" : "Miss";
  return pass ? "Pass" : "Fail";
}

static char *DefaultLabel(RollDialog *d);

static i16 ButtonFit(char *label)
{
  return Max(44, (i16)TextWidth(label) + 14);
}

/*
When the offers don't fit beside the primary buttons (Roll/OK, or
Fail/Pass), they collapse into one "Use Feature" button that opens them as
a menu — the primaries always stay direct.
*/
static bool OffersCollapsed(RollDialog *d)
{
  i16 n = CurNumOffers(d);
  if (n == 0) return false;

  i16 avail = (d->asView.bounds.right - 10) - (d->asView.bounds.left + 8);
  i16 total = 0;
  for (i16 i = 0; i < n; i++) {
    total += ButtonFit(GetString(CurOffers(d)[i].label)) + 8;
  }
  if (HasVerdict(d)) {
    total += ButtonFit(VerdictLabel(d, false)) + 8 + ButtonFit(VerdictLabel(d, true));
  } else {
    total += ButtonFit(DefaultLabel(d));
  }
  return total > avail;
}

static i16 OfferButtons(RollDialog *d)
{
  return OffersCollapsed(d) ? 1 : CurNumOffers(d);
}

static i16 NumButtons(RollDialog *d) { return OfferButtons(d) + (HasVerdict(d) ? 2 : 1); }

// a generic roll (no category bits; mode bits like Crit don't count) keeps
// its dialog open for free rerolling
static bool IsGeneric(RollDialog *d) { return (d->type & ROLL_CATEGORY) == 0; }

static char *DefaultLabel(RollDialog *d)
{
  if (!d->rolled) return "Roll";
  return IsGeneric(d) ? "Reroll" : "OK";
}

static char *ButtonLabel(RollDialog *d, i16 button)
{
  if (button < OfferButtons(d)) {
    if (OffersCollapsed(d)) return "Use Feature";
    return GetString(CurOffers(d)[button].label);
  }
  if (HasVerdict(d)) return VerdictLabel(d, button != OfferButtons(d));
  return DefaultLabel(d);
}

static bool ButtonRolls(RollDialog *d)
{
  return !d->rolled || (IsGeneric(d) && d->dc == 0);
}

// selection indices, in navigation order; index 0 is the groups box
#define selGroups 0
static i16 SelChecks(RollDialog *d) { return 1; }
static i16 SelResults(RollDialog *d) { return 1 + NumChecks(d); }
static i16 SelButtons(RollDialog *d) { return SelResults(d) + (d->rolled ? 1 : 0); }
static bool OnChecks(RollDialog *d) { return d->sel >= SelChecks(d) && d->sel < SelResults(d); }
static bool OnResults(RollDialog *d) { return d->rolled && d->sel == SelResults(d); }
static bool OnButtons(RollDialog *d) { return d->sel >= SelButtons(d); }

static void PlaceCursor(RollDialog *d);
static void PrepareDialog(RollDialog *d);
static i16 SlotSign(RollDialog *d, i16 slot);
static bool SpecTwoTest(CalcState *state, i32 *spec);

// a group's source id resolved to its card, any kind; nil when it
// doesn't resolve (0, or a versioned instance's xor'd id)
static Card *SourceCard(u32 id)
{
  if (!id) return nil;
  Card *def;
  if ((def = FindCard('S', id))) return def;
  if ((def = FindCard('F', id))) return def;
  if ((def = FindCard('E', id))) return def;
  if ((def = FindCard('I', id))) return def;
  return nil;
}

// At a roll's ENTRY, the primary group takes the initiating card as its
// source — so [Select] can open the spell/feature behind the roll. Only
// entries stamp: rider continuations (^Reopen/^Reroll re-claims) run in
// the rider's context and must not claim the primary group.
static void StampPrimarySource(RollDialog *d)
{
  if (d->numGroups && !d->groups[0].source) {
    d->groups[0].source = EntityCardId(CurrentEntity());
  }
}

static void ShowSourceCard(Card *def)
{
  switch (def->type) {
  case 'S': RunSpellDetail(def); break;
  case 'F': RunFeatureDefDetail(def); break;
  case 'E': RunEffectDefDetail(def); break;
  case 'I': RunItemDefDetail(def); break;
  }
}

// [Select] in the collapsed offers menu: the offering card's detail
static void OfferMenuSelect(Menu *menu, i32 index)
{
  RollDialog *d = &dialog;
  void *owner = OfferOwner(&CurOffers(d)[index]);
  if (owner) ShowCardDetail(owner);
}

/* Roll shape: a test with exactly one advantage bit set rolls two test dice
(when the first group is still 1d20); crit doubles every pool group's dice. */

static u32 CheckBit(RollDialog *d, i16 check)
{
  if (!IsTest(d)) return ROLL_CRIT;
  return check == 0 ? ROLL_ADV : ROLL_DISADV;
}

static bool TwoTestDice(RollDialog *d)
{
  u32 mode = d->type & (ROLL_ADV | ROLL_DISADV);
  return IsTest(d) && (mode == ROLL_ADV || mode == ROLL_DISADV)
      && d->groups[0].count == 1 && dieTypes[d->groups[0].dieIndex] == 20;
}

static i16 CritMul(RollDialog *d)
{
  return (!IsTest(d) && (d->type & ROLL_CRIT)) ? 2 : 1;
}

// layout ----------------------------------------------------------------

static i16 RowWidth(void)
{
  return (i16)TextWidth("00") + 6 + 12 + (i16)TextWidth("d100") + 6 + 12
       + (i16)TextWidth("+00") + 6;
}

static i16 CheckSize(void) { return LineHeight() - 2; }

static i16 RowsLeft(RollDialog *d)
{
  return d->asView.bounds.right - 12 - RowWidth();
}

static void AddRowRect(RollDialog *d, Rect *out)
{
  i16 w = (i16)TextWidth("Add Dice");
  i16 x = (d->groupsList.bounds.right - w)/2;
  i16 top = d->numGroups*fieldPitch + 1;
  SetRect(out, x, top, x + w, top + LineHeight());
}

// content coordinates within the groups scroll child
static void FieldRect(RollDialog *d, i16 field, Rect *out)
{
  i16 group = field / 3;
  i16 col = field % 3;
  i16 top = group*fieldPitch + 1;
  i16 h = LineHeight();

  i16 countW = (i16)TextWidth("00") + 6;
  i16 dieW = (i16)TextWidth("d100") + 6;
  i16 modW = (i16)TextWidth("+00") + 6;

  i16 x = d->groupsList.bounds.right - 4 - RowWidth();
  if (col >= colDie) x += countW + 12;
  if (col >= colMod) x += dieW + 12;

  i16 w = col == colCount ? countW : col == colDie ? dieW : modW;
  SetRect(out, x, top, x + w, top + h);
}

// a test's Adv and Disadv sit side by side on one row; Crit gets the row
static void CheckRect(RollDialog *d, i16 check, Rect *out)
{
  i16 top = d->checksTop;
  i16 left = RowsLeft(d) - 3;
  if (IsTest(d)) {
    i16 pairW = CheckSize() + labelGap + (i16)TextWidth("Adv") + 14;
    left += check*pairW;
    SetRect(out, left, top, left + pairW - 6, top + LineHeight());
  } else {
    SetRect(out, left, top, d->asView.bounds.right - 9, top + LineHeight());
  }
}

static void ResultsRect(RollDialog *d, Rect *out)
{
  Rect *b = &d->asView.bounds;
  SetRect(out, b->left + 8, d->resultsTop, b->right - 8, d->resultsTop + LineHeight() + 4);
}

static i16 ButtonWidth(RollDialog *d, i16 button)
{
  return Max(44, (i16)TextWidth(ButtonLabel(d, button)) + 14);
}

static void ButtonRect(RollDialog *d, i16 button, Rect *out)
{
  // right-aligned; the default button is rightmost
  i16 right = d->asView.bounds.right - 10;
  for (i16 i = NumButtons(d) - 1; i > button; i--) {
    right -= ButtonWidth(d, i) + 8;
  }
  SetRect(out, right - ButtonWidth(d, button), d->buttonTop, right, d->buttonTop + 18);
}

// drawing ---------------------------------------------------------------

// loads the die art for the top group's die type if it isn't already loaded
static void LoadDie(RollDialog *d)
{
  i16 idx = d->groups[0].dieIndex;
  if (idx == d->dieLoaded) return;
  SetSpriteTiles(dieSprite, (char*)dieRes[idx]);
  d->dieLoaded = idx;
}

static void GroupsListDraw(View *view)
{
  RollDialog *d = &dialog;
  FontInfo info;
  GetFontInfo(&info);
  SetBackground(WIN_BG);

  for (i16 i = 0; i < d->numGroups; i++) {
    if (!RectVisible(&d->counts[i].asView.bounds)) continue;
    // a flat group is just its value — no dice to count or size
    if (!d->groups[i].flat) {
      DrawView((View*)&d->counts[i]);
      DrawView((View*)&d->dies[i]);
    }
    DrawView((View*)&d->mods[i]);
    if (d->groups[i].label) {
      SetColor(BLACK);
      MoveTo(2, d->counts[i].asView.bounds.top + info.ascent);
      Print(d->groups[i].label);
    }
  }

  if (HasAddRow(d)) {
    Rect r;
    AddRowRect(d, &r);
    if (RectVisible(&r)) {
      SetColor(BLACK);
      MoveTo(r.left, r.top + info.ascent);
      Print("Add Dice");
    }
  }
}

static void DrawFields(RollDialog *d)
{
  SetColor(BLACK);
  FrameRect(&d->groupsBox);
  DrawView((View*)&d->groupsScroll);
}

static void DrawChecks(RollDialog *d)
{
  FontInfo info;
  GetFontInfo(&info);
  i16 sz = CheckSize();
  SetBackground(WIN_BG);

  for (i16 i = 0; i < NumChecks(d); i++) {
    Rect row;
    CheckRect(d, i, &row);
    EraseRect(&row);

    char *label = IsTest(d) ? (i == 0 ? "Adv" : "Disadv") : "Crit";
    bool on = (d->type & CheckBit(d, i)) != 0;

    i16 boxTop = row.top + 1 + (info.ascent - sz)/2;
    Rect box;
    SetRect(&box, row.left + 3, boxTop, row.left + 3 + sz, boxTop + sz);
    SetColor(BLACK);
    FrameRect(&box);
    if (on) {
      MoveTo(box.left + 1, box.top + 1); LineTo(box.right - 2, box.bottom - 2);
      MoveTo(box.right - 2, box.top + 1); LineTo(box.left + 1, box.bottom - 2);
    }
    MoveTo(box.right + labelGap, row.top + 1 + info.ascent);
    Print(label);
  }
}

/*
The results row: each die result with space between, the kept test die boxed,
"..." when they don't all fit, and the total at the far right. Results are in
spec order, so the test dice lead and are never truncated.
*/
static void DrawResults(RollDialog *d)
{
  FontInfo info;
  GetFontInfo(&info);

  Rect area;
  ResultsRect(d, &area);
  SetBackground(WIN_BG);
  EraseRect(&area);
  SetColor(BLACK);
  if (!d->rolled) return;

  i16 baseline = area.top + 2 + info.ascent;

  char totalBuf[16];
  totalBuf[0] = '='; totalBuf[1] = ' ';
  *NumToString(d->total, totalBuf + 2) = 0;
  i16 totalX = area.right - 4 - (i16)TextWidth(totalBuf);
  MoveTo(totalX, baseline);
  Print(totalBuf);

  i16 x = area.left + 12;  // gutter for the selection cursor
  i16 gap = 8;
  i16 dotsW = (i16)TextWidth("...");

  for (i16 i = 0; i < d->numResults; i++) {
    char buf[12];  // any i32
    *NumToString(SlotSign(d, i)*d->results[i], buf) = 0;
    i16 w = (i16)TextWidth(buf);

    // reserve room for "..." unless this is the last result
    i16 limit = totalX - gap - (i < d->numResults - 1 ? dotsW + gap : 0);
    if (x + w > limit) {
      MoveTo(x, baseline);
      Print("...");
      break;
    }

    MoveTo(x, baseline);
    Print(buf);
    if (i == d->keptSlot) {
      Rect box;
      SetRect(&box, x - 2, area.top + 1, x + w + 2, area.bottom - 1);
      FrameRect(&box);
    } else if (d->keptSlot >= 0 && i == 1 - d->keptSlot) {
      // the discarded test die of an adv/disadv pair, struck through
      i16 strike = area.top + 2 + info.ascent/2 + 1;
      MoveTo(x - 1, strike);
      LineTo(x + w, strike);
    }
    x += w + gap;
  }
}

static void ButtonStrip(RollDialog *d, Rect *out)
{
  SetRect(out, d->asView.bounds.left + 6, d->buttonTop - 4,
      d->asView.bounds.right - 6, d->buttonTop + 18 + 4);
}

static void DrawButtons(RollDialog *d)
{
  FontInfo info;
  GetFontInfo(&info);
  SetBackground(WIN_BG);

  Rect clear;
  ButtonStrip(d, &clear);
  EraseRect(&clear);

  for (i16 i = 0; i < NumButtons(d); i++) {
    char *label = ButtonLabel(d, i);
    bool sel = OnButtons(d) && d->sel - SelButtons(d) == i;
    bool pressed = sel && d->pressed;

    Rect r;
    ButtonRect(d, i, &r);
    DrawButtonFrame(&r, pressed);
    MoveTo((r.left + r.right)/2 - (i16)TextWidth(label)/2,
        (r.top + r.bottom)/2 - LineHeight()/2 + info.ascent);
    if (pressed) Move(0, -1);
    SetColor(WHITE);
    Print(label);

    if (sel) DrawButtonSelect(&r, true, WIN_BG);
  }
}

// A boxed "NAT 20"/"NAT 1" under the die, only for a test whose first group
// is 1d20. The space is always reserved; the box appears when one is rolled.
static void DrawNat(RollDialog *d)
{
  FontInfo info;
  GetFontInfo(&info);
  i16 lh = LineHeight();
  i16 boxW = (i16)TextWidth("NAT 20") + 10;

  Rect area;
  SetRect(&area, d->colCenter - boxW/2, d->natTop, d->colCenter + boxW/2, d->natTop + lh + 4);
  SetBackground(WIN_BG);
  EraseRect(&area);
  if (d->nat == 0) return;

  char *text = d->nat == 20 ? "NAT 20" : "NAT 1";
  SetColor(BLACK);
  FrameRect(&area);
  MoveTo((area.left + area.right)/2 - (i16)TextWidth(text)/2, area.top + 2 + info.ascent);
  Print(text);
}

// the roll flow ----------------------------------------------------------

/*
The results list always matches the spec: one slot per die, 0 = unrolled.
A group's slot count is |count| — a negative count means the group's dice
subtract, but the sign lives in the spec only: slots always hold positive
faces, so the unrolled sentinel and the reroll machinery are unaffected.
The sign applies at totaling and display.
*/
static i16 GroupSlots(RollDialog *d, i16 group)
{
  return Abs(d->groups[group].count)*CritMul(d)
      + (group == 0 && TwoTestDice(d) ? 1 : 0);
}

static void RecomputeShape(RollDialog *d)
{
  d->numResults = 0;
  for (i16 i = 0; i < d->numGroups; i++) {
    i16 slots = GroupSlots(d, i);
    for (i16 n = 0; n < slots; n++) {
      Assert(d->numResults < maxResults);
      d->results[d->numResults++] = 0;
    }
  }
}

// the sign a result slot contributes, from its group
static i16 SlotSign(RollDialog *d, i16 slot)
{
  i16 cur = 0;
  for (i16 i = 0; i < d->numGroups; i++) {
    cur += GroupSlots(d, i);
    if (slot < cur) return d->groups[i].count < 0 ? -1 : 1;
  }
  return 1;
}

static i16 DieIndex(i32 size)
{
  for (u32 i = 0; i < ArrayCount(dieTypes); i++) {
    if (dieTypes[i] == size) return i;
  }
  Assert(false);
  return 5;
}

// die size (6, 8, 20, ...) -> index into the die-type table (for roll groups)
i16 DieIndexForSize(i32 size) { return DieIndex(size); }

/*
Builds the roll's spec and results as lists in the flow context, returning
their ids — the ambient roll the traps reach (design.md "Rolling Dice"). The
spec is {type, {num, die, mod}...} — lists carry die sizes, not die indices —
and a group with a source carries it as a fourth element (readers indexing
0-2 are unaffected). Callbacks receive only the type word; the lists live
here and are claimed back once per firing.
*/
static void BuildRollLists(CalcState *st, RollDialog *d, u32 *specID, u32 *resultsID)
{
  i32 *spec = 0;
  VecPush(spec, d->type);
  for (i16 i = 0; i < d->numGroups; i++) {
    i32 *g = 0;
    VecPush(g, d->groups[i].count);
    VecPush(g, dieTypes[d->groups[i].dieIndex]);
    VecPush(g, d->groups[i].mod);
    if (d->groups[i].source) VecPush(g, (i32)d->groups[i].source);
    VecPush(spec, (i32)AddList(st, g));
  }
  *specID = AddList(st, spec);

  i32 *res = 0;
  VecMakeRoom(res, 1);
  for (i16 i = 0; i < d->numResults; i++) {
    VecPush(res, d->results[i]);
  }
  *resultsID = AddList(st, res);
}

static void ClaimRollArgs(CalcState *st, RollDialog *d, u32 specID, u32 resultsID)
{
  i32 *spec = ClaimList(st, specID);
  Assert(VecCount(spec) >= 2);
  d->type = spec[0];
  d->numGroups = Min((i16)(VecCount(spec) - 1), MAX_DICE_GROUPS);
  for (i16 i = 0; i < d->numGroups; i++) {
    i32 *g = ClaimList(st, spec[i + 1]);
    Assert(VecCount(g) >= 3);
    // The optional fourth element is the group's source card. It draws
    // nothing — the rows have no room for a label — but [Select] on the
    // row answers "where did this d4 come from?" with the card's detail.
    d->groups[i].source = VecCount(g) >= 4 ? (u32)g[3] : 0;
    d->groups[i].label = nil;
    i16 count = (i16)g[0];
    // clamp magnitude, keep sign; zero is legal (a modifier-only group)
    i16 mag = Min(maxDice, Abs(count));
    d->groups[i].count = count < 0 ? -mag : mag;
    d->groups[i].flat = count == 0;  // authored flat: fields stay hidden
    d->groups[i].dieIndex = DieIndex(g[1]);
    d->groups[i].mod = Max(-99, Min(99, g[2]));
    FreeVec(g);
  }
  FreeVec(spec);

  i32 *res = ClaimList(st, resultsID);
  d->numResults = Min((i16)VecCount(res), (i16)maxResults);
  for (i16 i = 0; i < d->numResults; i++) {
    d->results[i] = res[i];
  }
  FreeVec(res);
}

/*
Fires a roll hook: the roll copies into the flow context once, every
callback runs in its own state attached to that context — so each sees its
predecessors' mutations through the shared lists — and the result claims
back into the record once. Each callback's offer is (action, label) or 0,
told apart by stack depth.
*/
static void CollectRollOffers(RollDialog *d, char *hookName, HookOffer *offers, i16 *numOffers)
{
  // snapshot, like every firing: a callback may register or unregister
  u32 hookId = HashStr(hookName);
  HookSnap *snap = SnapshotHookVec(hookId);
  u32 count = VecCount(snap);

  *numOffers = 0;
  if (count == 0) { FreeVec(snap); return; }

  CalcState shared;
  u32 specID, resultsID;
  InitCalcState(&shared);  // the flow context; flows always open one
  Assert(!shared.ownsCtx);
  BuildRollLists(&shared, d, &specID, &resultsID);
  AmbientRoll prevAmbient = SetAmbientRoll(specID, resultsID);

  for (u32 n = 0; n < count; n++) {
    void *owner = snap[n].owner;
    if (!HookStillLive(hookId, snap[n].code, owner)) continue;
    void *prev = SetCurrentEntity(owner);  // the callback may read state
    CalcState st;
    InitCalcState(&st);
    st.stack[st.top++] = (i32)d->type;  // the callback's input is the type word
    st.pc = snap[n].code;
    Eval(&st);
    Assert(st.auxTop == 0);

    if (st.top == 2) {
      u32 label = st.stack[--st.top];
      u8 *action = (u8*)st.stack[--st.top];
      // same-label offers collapse to one (first wins): two Bless instances
      // give "the spell's benefit only once", and identical buttons are
      // never right UI anyway
      bool dup = false;
      for (i16 i = 0; i < *numOffers; i++) {
        if (offers[i].label == label) dup = true;
      }
      if (!dup && *numOffers < maxOffers) {
        offers[*numOffers].action = action;
        offers[*numOffers].label = label;
        offers[*numOffers].owner = owner;
        offers[*numOffers].hookId = hookId;
        offers[*numOffers].code = snap[n].code;
        (*numOffers)++;
      }
    } else {
      Assert(st.top == 1 && st.stack[0] == 0);
      st.top = 0;
    }
    FreeContext(&st);
    SetCurrentEntity(prev);
  }

  shared.top = 0;
  ClaimRollArgs(&shared, d, specID, resultsID);
  RestoreAmbientRoll(prevAmbient);
  FreeContext(&shared);
  FreeVec(snap);
}

// Runs a chosen action after its dialog has closed. The action either ends
// the flow (leaving nothing) or continues it through ^Reroll/^Reopen. The
// offering card is the current entity, so the action reaches its state.
static void RunRollAction(RollDialog *d, u8 *action, void *owner)
{
  void *prev = SetCurrentEntity(owner);
  CalcState st;
  u32 specID, resultsID;
  InitCalcState(&st);
  BuildRollLists(&st, d, &specID, &resultsID);
  AmbientRoll prevAmbient = SetAmbientRoll(specID, resultsID);
  st.pc = action;
  Eval(&st);
  Assert(st.top == 0);
  Assert(st.auxTop == 0);
  // a cancelling action left the published lists in the flow context (freed
  // at flow close); a continuation (^Reroll/^Reopen/^Roll) already claimed
  // them and started its own flow
  RestoreAmbientRoll(prevAmbient);
  FreeContext(&st);
  SetCurrentEntity(prev);
}

static void ComputeRoll(RollDialog *d)
{
  bool twoTest = TwoTestDice(d);

  // roll every unrolled slot; nonzero slots (kept or substituted) stand
  i16 slot = 0;
  for (i16 i = 0; i < d->numGroups; i++) {
    DiceGroup *g = &d->groups[i];
    i16 slots = GroupSlots(d, i);
    for (i16 n = 0; n < slots; n++, slot++) {
      Assert(slot < d->numResults);
      if (d->results[slot] == 0) {
        d->results[slot] = 1 + Random() % dieTypes[g->dieIndex];
      }
    }
  }
  Assert(slot == d->numResults);

  d->rolled = true;
  CollectRollOffers(d, "postroll", d->postOffers, &d->numPostOffers);

  // for a two-die test, keep the higher (advantage) or lower (disadvantage)
  i16 skipSlot = -1;
  d->keptSlot = -1;
  if (twoTest) {
    bool keepA = (d->type & ROLL_ADV) ? d->results[0] >= d->results[1]
                                      : d->results[0] <= d->results[1];
    d->keptSlot = keepA ? 0 : 1;
    skipSlot = keepA ? 1 : 0;
  }

  // negative groups subtract their faces; every group's mod applies as-is
  i32 sum = 0;
  for (i16 i = 0; i < d->numResults; i++) {
    if (i != skipSlot) sum += SlotSign(d, i)*d->results[i];
  }
  for (i16 i = 0; i < d->numGroups; i++) {
    sum += d->groups[i].mod;
  }
  d->total = sum;

  d->nat = 0;
  if (IsTest(d) && d->groups[0].count == 1 && dieTypes[d->groups[0].dieIndex] == 20) {
    i32 die = d->results[d->keptSlot >= 0 ? d->keptSlot : 0];
    if (die == 20) d->nat = 20;
    else if (die == 1) d->nat = 1;
  }

  // land on the default button; a judged roll pre-selects the suggestion —
  // total vs DC, or for hit/miss the nat (a nat 1 suggests Miss, else Hit)
  d->sel = SelButtons(d) + OfferButtons(d);
  if (HasVerdict(d)) {
    bool pass = d->hitMiss ? d->nat != 1 : d->total >= d->dc;
    if (pass) d->sel++;
  }
  PlaceCursor(d);

  DrawNat(d);
  DrawResults(d);
  DrawButtons(d);
}

// the results grid ------------------------------------------------------

/*
A scrollable grid of every result, opened from the results row. (This view
will also serve as the die picker for reroll flows.)
*/

#define gridCols     5
#define gridCellW    28
#define gridMaxRows  5

typedef struct {
  View asView;
  i32 *values;
  i16 count;
  i16 keptSlot;   // boxed in viewer mode, -1 for none
  bool picking;   // picker mode: choose a slot instead of scrolling
  i16 sel;        // picker selection
  i16 choice;     // picked slot, -1 on cancel
  i16 offset;     // first visible row
  i16 rows, visRows;
} ResultsGrid;

static ResultsGrid grid;
static bool gridInited = false;

#define gridPitch (LineHeight() + 6)

static void GridDraw(View *view)
{
  ResultsGrid *g = (ResultsGrid*)view;
  FontInfo info;
  GetFontInfo(&info);

  DrawWindow(&view->bounds);
  DrawDialogTitle(&view->bounds, g->picking ? "Pick a die" : "Results");

  i16 top = view->bounds.top + 3 + DialogTitleHeight() + 6;
  i16 left = view->bounds.left + 10;

  SetColor(BLACK);
  for (i16 row = 0; row < g->visRows; row++) {
    i16 gridRow = g->offset + row;
    for (i16 col = 0; col < gridCols; col++) {
      i16 i = gridRow*gridCols + col;
      if (i >= g->count) break;
      if (g->picking && g->values[i] == 0) continue;  // unavailable: blank

      char buf[12];  // any i32
      *NumToString(g->values[i], buf) = 0;
      i16 w = (i16)TextWidth(buf);
      i16 cx = left + col*gridCellW + gridCellW/2;
      i16 y = top + row*gridPitch;
      MoveTo(cx - w/2, y + info.ascent);
      Print(buf);

      bool boxed = g->picking ? i == g->sel : i == g->keptSlot;
      if (boxed) {
        Rect box;
        SetRect(&box, cx - w/2 - 2, y - 1, cx + w/2 + 2, y + LineHeight() + 1);
        FrameRect(&box);
      }
    }
  }

  // scrollbar, when there are more rows than fit
  if (g->rows > g->visRows) {
    Rect *b = &view->bounds;
    Rect bar;
    SetRect(&bar, b->right - 6 - SCROLL_BAR_WIDTH, top, b->right - 6, b->bottom - 8);
    FillRect(&bar, BLACK);

    Rect track;
    SetRect(&track, bar.left + 1, bar.top + 1, bar.left + 2, bar.bottom - 1);
    i16 trackH = track.bottom - track.top;
    i16 thumbH = Max(1, trackH*g->visRows/g->rows);
    i16 thumbTop = track.top + (trackH - thumbH)*g->offset/(g->rows - g->visRows);

    Rect thumb;
    SetRect(&thumb, track.left, thumbTop, track.right, thumbTop + thumbH);
    FillRect(&thumb, LT_GRAY);
  }
}

// steps the picker selection, skipping unavailable (zero) cells
static i16 GridStep(ResultsGrid *g, i16 from, i16 delta)
{
  i16 sel = from + delta;
  while (sel >= 0 && sel < g->count && g->values[sel] == 0) sel += delta;
  return (sel >= 0 && sel < g->count) ? sel : from;
}

static bool GridInput(View *view, u16 input)
{
  ResultsGrid *g = (ResultsGrid*)view;

  if (g->picking) {
    i16 sel = g->sel;
    if (KeyFired(BTN_LEFT)) sel = GridStep(g, sel, -1);
    if (KeyFired(BTN_RIGHT)) sel = GridStep(g, sel, 1);
    if (KeyFired(BTN_UP)) sel = GridStep(g, sel, -gridCols);
    if (KeyFired(BTN_DOWN)) sel = GridStep(g, sel, gridCols);
    if (sel != g->sel) {
      g->sel = sel;
      i16 row = sel / gridCols;
      if (row < g->offset) g->offset = row;
      if (row >= g->offset + g->visRows) g->offset = row - g->visRows + 1;
      GridDraw(view);
    }
    if (KeyPressed(BTN_A)) { g->choice = g->sel; return true; }
    if (KeyPressed(BTN_B)) { g->choice = -1; return true; }
    return false;
  }

  if (KeyFired(BTN_UP) && g->offset > 0) {
    g->offset--;
    GridDraw(view);
  }
  if (KeyFired(BTN_DOWN) && g->offset < g->rows - g->visRows) {
    g->offset++;
    GridDraw(view);
  }
  if (KeyPressed(BTN_B) || KeyPressed(BTN_A)) return true;
  return false;
}

static void RunGrid(i32 *values, i16 count, i16 keptSlot, bool picking)
{
  if (!gridInited) {
    Rect z = {0, 0, 0, 0};
    InitView((View*)&grid, &z, GridDraw, GridInput, nil, nil);
    gridInited = true;
  }

  grid.values = values;
  grid.count = count;
  grid.keptSlot = keptSlot;
  grid.picking = picking;
  grid.sel = 0;
  while (picking && grid.sel < count - 1 && values[grid.sel] == 0) grid.sel++;
  grid.choice = -1;
  grid.rows = (count + gridCols - 1)/gridCols;
  grid.visRows = Min(grid.rows, gridMaxRows);
  grid.offset = 0;

  i16 w = gridCols*gridCellW + 20 + SCROLL_BAR_WIDTH + 4;
  i16 h = 3 + DialogTitleHeight() + 6 + grid.visRows*gridPitch + 8;
  Rect b;
  b.left = SCREEN_W/2 - w/2;
  b.right = b.left + w;
  b.top = SCREEN_H/2 - h/2;
  b.bottom = b.top + h;
  grid.asView.bounds = b;

  Run((View*)&grid);
}

static void RunResultsGrid(RollDialog *d)
{
  RunGrid(d->results, d->numResults, d->keptSlot, false);
}

// input -----------------------------------------------------------------

static void PlaceCursor(RollDialog *d)  // defined with the input handlers
{
  // no cursor on the buttons (the ring selects)
  if (OnButtons(d)) {
    HideSprite(cursor);
    return;
  }

  i16 x, y;
  if (OnResults(d)) {
    Rect area;
    ResultsRect(d, &area);
    x = area.left + 1;
    y = (area.top + area.bottom)/2 - 4;
  } else if (OnChecks(d)) {
    Rect row;
    CheckRect(d, d->sel - SelChecks(d), &row);
    x = row.left - 11;
    y = row.top + 1 + (LineHeight() - 8)/2;
  } else if (d->inGroups) {
    // beside the focused field, translated out of content space
    Rect r;
    if (d->gRow < d->numGroups) FieldRect(d, d->gRow*3 + d->gCol, &r);
    else AddRowRect(d, &r);
    Rect *sb = &d->groupsScroll.asView.bounds;
    OffsetRect(&r, sb->left, sb->top - d->groupsScroll.offset);
    x = r.left - 11;
    y = (r.top + r.bottom)/2 - 4;
  } else {
    x = d->groupsBox.left - 11;
    y = (d->groupsBox.top + d->groupsBox.bottom)/2 - 4;
  }
  PlaceSprite(cursor, x, y);
  ShowSprite(cursor);
}

// up/down move between rows: field rows, check rows, results, buttons
static void MoveSel(RollDialog *d, i16 dir)
{
  i16 sel = d->sel;

  if (dir < 0) {
    if (OnButtons(d)) sel = d->rolled ? SelResults(d) : SelResults(d) - 1;
    else if (OnResults(d)) sel = SelResults(d) - 1;
    else if (OnChecks(d)) {
      sel = selGroups;
    }
  } else {
    if (sel == selGroups) {
      sel = SelChecks(d);
    } else if (OnChecks(d)) {
      sel = d->rolled ? SelResults(d) : SelButtons(d) + OfferButtons(d);
    } else if (OnResults(d)) {
      sel = SelButtons(d) + OfferButtons(d);  // land on the default button
    }
  }

  if (sel != d->sel) {
    i16 oldBtn = OnButtons(d) ? d->sel - SelButtons(d) : -1;
    d->sel = sel;
    PlaceCursor(d);
    i16 newBtn = OnButtons(d) ? d->sel - SelButtons(d) : -1;
    if (oldBtn >= 0 && oldBtn != newBtn) {
      Rect r;
      ButtonRect(d, oldBtn, &r);
      DrawButtonSelect(&r, false, WIN_BG);
    }
    if (newBtn >= 0 && newBtn != oldBtn) {
      Rect r;
      ButtonRect(d, newBtn, &r);
      DrawButtonSelect(&r, true, WIN_BG);
    }
  }
}

/*
Relays the dialog out after the grid grew or shrank, keeping focus inside
it on the given row. Like a field edit, the results snapshot isn't
disturbed until the next roll.
*/
static void RegridDialog(RollDialog *d, i16 row)
{
  Rect old = d->asView.bounds;
  PrepareDialog(d);
  d->inGroups = true;
  d->gRow = Min(row, (i16)(GridRows(d) - 1));
  d->gCol = d->gRow < d->numGroups && d->groups[d->gRow].flat
      ? colMod : colCount;
  d->sel = selGroups;

  Rect visRow;
  SetRect(&visRow, 0, d->gRow*fieldPitch,
      d->groupsList.bounds.right, (d->gRow + 1)*fieldPitch);
  ScrollToVisible(&d->groupsScroll, &visRow);

  if (spritesMade) {
    LoadDie(d);
    PlaceSprite(dieSprite, d->colCenter - dieSize/2, d->dieY);
  }
  InvalRect(&old);
  InvalRect(&d->asView.bounds);
  PlaceCursor(d);
}

// the Add Dice row: append a default group; focus lands on it (its index
// is exactly the row the Add Dice row occupied)
static void AddDiceGroup(RollDialog *d)
{
  Assert(d->numGroups < MAX_DICE_GROUPS);
  DiceGroup g = {nil, 1, 1, 0, 0, false};  // 1d6 + 0
  d->groups[d->numGroups++] = g;
  RegridDialog(d, d->gRow);
}

// [Select] on a group row offers removal; the last group stays
static void RemoveDiceGroup(RollDialog *d)
{
  for (i16 i = d->gRow; i < d->numGroups - 1; i++) {
    d->groups[i] = d->groups[i + 1];
  }
  d->numGroups--;
  RegridDialog(d, d->gRow);
}

/*
Runs the focused field control modally — framed, horizontal arrows, its set
callback writing back on [A]. Field bounds are scroll-content coordinates,
so they translate to screen space for the run and restore after (the stat
page's pattern); the pop repaint then covers the translated hole.
*/
static void RunFieldControl(RollDialog *d)
{
  View *field = d->gCol == colCount ? (View*)&d->counts[d->gRow]
      : d->gCol == colDie ? (View*)&d->dies[d->gRow]
      : (View*)&d->mods[d->gRow];

  Rect *sb = &d->groupsScroll.asView.bounds;
  Rect saved = field->bounds;
  OffsetRect(&field->bounds, sb->left, sb->top - d->groupsScroll.offset);
  d->inlineEdit = true;
  Run(field);
  d->inlineEdit = false;
  field->bounds = saved;

  // Run's pop repaint ran while the control still had screen bounds, so the
  // grid drew it double-translated (i.e. not at all); repaint the box now
  // that the content bounds are back, before the next frame shows
  InvalRect(&d->groupsBox);
  UpdateScreen();
}

static bool RollDialogInput(View *view, u16 input)
{
  RollDialog *d = (RollDialog*)view;

  if (d->animating) {
    AdvanceSprite(dieSprite);
    if (TickCount() >= d->animEnd) {
      d->animating = false;
      d->pressed = false;
      SetSpriteFrame(dieSprite, 0);  // settle on the resting face
      ComputeRoll(d);
    }
    return false;  // ignore input mid-roll
  }

  // inside the groups grid: Up/Down pick the row, Left/Right the field
  if (d->inGroups) {
    bool moved = false;
    bool onFields = d->gRow < d->numGroups;
    if (KeyFired(BTN_UP) && d->gRow > 0) { d->gRow--; moved = true; }
    if (KeyFired(BTN_DOWN) && d->gRow < GridRows(d) - 1) { d->gRow++; moved = true; }
    if (KeyPressed(BTN_LEFT) && onFields && d->gCol > 0) { d->gCol--; moved = true; }
    if (KeyPressed(BTN_RIGHT) && onFields && d->gCol < colMod) { d->gCol++; moved = true; }
    // a flat row's only field is its value
    if (d->gRow < d->numGroups && d->groups[d->gRow].flat) d->gCol = colMod;
    if (moved) {
      Rect row;
      SetRect(&row, 0, d->gRow*fieldPitch,
          d->groupsList.bounds.right, (d->gRow + 1)*fieldPitch);
      ScrollToVisible(&d->groupsScroll, &row);
      PlaceCursor(d);
    }
    if (KeyPressed(BTN_A)) {
      if (d->gRow < d->numGroups) RunFieldControl(d);
      else AddDiceGroup(d);
    }
    if (KeyPressed(BTN_SELECT) && onFields) {  // in-grid row menu
      // the row's source card ("where did this d4 come from?"), then
      // Remove where the roll keeps at least one group
      Card *src = SourceCard(d->groups[d->gRow].source);
      bool removable = d->numGroups > 1;
      u32 n = 0;
      i32 srcItem = -1, removeItem = -1;
      MenuItem items[2] = {0};
      if (src) {
        srcItem = (i32)n;
        items[n++].label = GetString(src->id);
      }
      if (removable) {
        removeItem = (i32)n;
        items[n++].label = "Remove";
      }
      if (n > 0) {
        Menu menu;
        InitMenu(&menu, items, n);
        i32 pick = RunMenu(&menu);
        if (pick >= 0 && pick == srcItem) ShowSourceCard(src);
        else if (pick >= 0 && pick == removeItem) RemoveDiceGroup(d);
        PlaceCursor(d);
      }
    }
    if (KeyPressed(BTN_B)) {
      d->inGroups = false;
      PlaceCursor(d);
    }
    return false;
  }

  // left/right move within the checks pair or the button row
  if (KeyPressed(BTN_LEFT)) {
    if (OnChecks(d) && d->sel > SelChecks(d)) { d->sel--; PlaceCursor(d); }
    else if (OnButtons(d) && d->sel > SelButtons(d)) {
      d->sel--;
      Rect r;
      ButtonRect(d, d->sel - SelButtons(d) + 1, &r);
      DrawButtonSelect(&r, false, WIN_BG);
      ButtonRect(d, d->sel - SelButtons(d), &r);
      DrawButtonSelect(&r, true, WIN_BG);
    }
  }
  if (KeyPressed(BTN_RIGHT)) {
    if (OnChecks(d) && d->sel < SelResults(d) - 1) { d->sel++; PlaceCursor(d); }
    else if (OnButtons(d) && d->sel < SelButtons(d) + NumButtons(d) - 1) {
      d->sel++;
      Rect r;
      ButtonRect(d, d->sel - SelButtons(d) - 1, &r);
      DrawButtonSelect(&r, false, WIN_BG);
      ButtonRect(d, d->sel - SelButtons(d), &r);
      DrawButtonSelect(&r, true, WIN_BG);
    }
  }
  if (KeyPressed(BTN_UP)) MoveSel(d, -1);
  if (KeyPressed(BTN_DOWN)) MoveSel(d, 1);

  // [Select] on an offer button: whose card is this, and why is it here?
  if (KeyPressed(BTN_SELECT) && OnButtons(d)) {
    i16 btn = d->sel - SelButtons(d);
    if (btn < OfferButtons(d) && !OffersCollapsed(d)) {
      void *owner = OfferOwner(&CurOffers(d)[btn]);
      if (owner) ShowCardDetail(owner);
    }
  }

  if (OnButtons(d)) {
    i16 btn = d->sel - SelButtons(d);
    if (KeyPressed(BTN_A)) { d->pressed = true; DrawButtons(d); }
    if (KeyReleased(BTN_A) && d->pressed) {
      d->pressed = false;
      DrawButtons(d);
      if (btn < OfferButtons(d)) {
        // capture first: a flow the action starts reuses this record
        u8 *action;
        void *owner;
        if (OffersCollapsed(d)) {
          MenuItem items[maxOffers];
          i16 n = CurNumOffers(d);
          for (i16 i = 0; i < n; i++) {
            items[i].label = GetString(CurOffers(d)[i].label);
            items[i].handler = nil;
            items[i].detail = nil;
            items[i].disabled = false;
          }
          Menu menu;
          InitMenu(&menu, items, n);
          menu.onSelect = OfferMenuSelect;
          i32 choice = RunMenu(&menu);
          if (choice < 0) return false;
          action = CurOffers(d)[choice].action;
          owner = OfferOwner(&CurOffers(d)[choice]);
        } else {
          action = CurOffers(d)[btn].action;
          owner = OfferOwner(&CurOffers(d)[btn]);
        }
        if (!owner) return false;  // its card was removed since: stale
        RunRollAction(d, action, owner);
        return false;  // the action decides dismissal via ^DismissModal
      }
      if (ButtonRolls(d)) {
        RecomputeShape(d);  // fresh slots for a fresh roll
        if (!seeded) { SeedRandom(TickCount()); seeded = true; }
        d->animating = true;
        d->animEnd = TickCount() + animTicks;
      } else {
        // dismiss, keeping the roll; a judged roll records the verdict
        if (HasVerdict(d)) d->outcome = btn == OfferButtons(d) ? 0 : 1;
        return true;
      }
    }
  } else if (KeyPressed(BTN_A)) {
    if (OnResults(d)) {
      RunResultsGrid(d);
    } else if (OnChecks(d)) {
      d->type ^= CheckBit(d, d->sel - SelChecks(d));
      DrawChecks(d);
    } else {
      // enter the groups grid
      d->inGroups = true;
      Rect row;
      SetRect(&row, 0, d->gRow*fieldPitch,
          d->groupsList.bounds.right, (d->gRow + 1)*fieldPitch);
      ScrollToVisible(&d->groupsScroll, &row);
      PlaceCursor(d);
    }
  }

  if (KeyPressed(BTN_B)) return true;
  return false;
}

/*
The info line: provenance for dialogs that appear unprompted from a hook —
"who's asking and why", under the title. Wrapped greedily to the dialog
width; the string may live in ROM (an interned literal) or in the calling
evaluation's strings arena (^Format), so it's never mutated, and every use
nests inside the evaluation that built it.
*/
#define infoWidth (winWidth - 20)

// the end of the line starting at `line`: past the last word that fits
static char *InfoLineEnd(char *line, i16 width)
{
  i16 spaceW = (i16)TextWidth(" ");
  i16 x = 0;
  char *cur = line;
  char *lastEnd = line;
  while (*cur) {
    while (*cur == ' ') { x += spaceW; cur++; }
    if (!*cur) break;
    char word[40];
    i16 len = 0;
    while (*cur && *cur != ' ' && len < 39) word[len++] = *cur++;
    word[len] = 0;
    i16 w = (i16)TextWidth(word);
    if (x + w > width && lastEnd != line) return lastEnd;
    x += w;
    lastEnd = cur;
  }
  return cur;
}

static i16 CountInfoLines(char *info)
{
  i16 lines = 0;
  for (char *p = info; *p; ) {
    p = InfoLineEnd(p, infoWidth);
    while (*p == ' ') p++;
    lines++;
  }
  return lines;
}

static void DrawInfo(RollDialog *d)
{
  if (!d->info) return;
  FontInfo fontInfo;
  GetFontInfo(&fontInfo);
  i16 lh = LineHeight();
  i16 left = d->asView.bounds.left + 10;
  i16 y = d->infoTop;

  SetColor(BLACK);
  for (char *p = d->info; *p; y += lh) {
    char *end = InfoLineEnd(p, infoWidth);
    MoveTo(left, y + fontInfo.ascent);
    for (; p < end; p++) DrawChar(*p);
    while (*p == ' ') p++;
  }
}

static void RollDialogDraw(View *view)
{
  RollDialog *d = (RollDialog*)view;
  DrawWindow(&view->bounds);
  DrawDialogTitle(&view->bounds, d->title);
  DrawInfo(d);
  DrawFields(d);
  DrawChecks(d);
  DrawNat(d);
  DrawResults(d);
  DrawButtons(d);
}

static void RollDialogActivate(View *view, bool active)
{
  RollDialog *d = (RollDialog*)view;

  if (!active) {
    if (spritesMade) {
      HideSprite(cursor);
      // a field control runs inside the dialog; nothing covers the die
      if (!d->inlineEdit) HideSprite(dieSprite);
    }
    return;
  }

  if (!spritesMade) {
    cursor = NewSprite(&cursorDef);
    dieSprite = NewSprite(&dieDef);
    spritesMade = true;
  }

  LoadDie(d);
  PlaceSprite(dieSprite, d->colCenter - dieSize/2, d->dieY);
  ShowSprite(dieSprite);
  PlaceCursor(d);

  if (d->autoRoll) {
    d->autoRoll = false;
    if (!seeded) { SeedRandom(TickCount()); seeded = true; }
    bool anyUnrolled = false;
    for (i16 i = 0; i < d->numResults; i++) {
      if (d->results[i] == 0) anyUnrolled = true;
    }
    d->animating = true;
    // skip the tumble when there's nothing to roll
    d->animEnd = TickCount() + (anyUnrolled ? animTicks : 0);
  }
}

static void PrepareDialog(RollDialog *d)
{
  i16 lh = LineHeight();

  // the info line sits between the title and the columns
  i16 oInfoTop = 3 + DialogTitleHeight() + 3;
  d->infoLines = d->info ? CountInfoLines(d->info) : 0;

  // two-column top: die and NAT badge left; group rows and checkboxes right.
  // Verticals run tight so an info line or two still fits on screen.
  i16 oTop = 3 + DialogTitleHeight() + 4 + d->infoLines*lh
      + (d->infoLines ? 2 : 0);
  i16 oDieY = oTop;
  i16 oNatTop = oDieY + dieSize + 3;
  // only a d20 test reserves the NAT badge line under the die
  i16 oLeftBottom = oNatTop + (IsTest(d) ? lh + 3 : 0);

  i16 visible = maxVisibleGroups;  // the box is fixed at three rows
  i16 oRowsTop = oTop + 4;
  i16 oChecksTop = oRowsTop + visible*fieldPitch + 2 + 4;
  i16 oRightBottom = oChecksTop + checkPitch;  // checks share one row

  // full-width results row, then the button row
  i16 oResultsTop = Max(oLeftBottom, oRightBottom) + 3;
  i16 oButtonTop = oResultsTop + lh + 4 + 3;
  i16 h = oButtonTop + 18 + 8;

  Rect b;
  b.left = SCREEN_W/2 - winWidth/2;
  b.right = b.left + winWidth;
  b.top = SCREEN_H/2 - h/2;
  b.bottom = b.top + h;
  d->asView.bounds = b;

  d->infoTop = b.top + oInfoTop;
  d->dieY = b.top + oDieY;
  d->natTop = b.top + oNatTop;
  d->rowsTop = b.top + oRowsTop;
  d->checksTop = b.top + oChecksTop;
  d->resultsTop = b.top + oResultsTop;
  d->buttonTop = b.top + oButtonTop;
  d->colCenter = (b.left + 10 + RowsLeft(d) - 8)/2;

  // the groups box: a bordered scroll view in the right column; rows past
  // maxVisibleGroups scroll
  d->groupsBox.left = RowsLeft(d) - 20;  // gutter holds the in-grid cursor
  d->groupsBox.top = d->rowsTop - 1;
  d->groupsBox.right = b.right - 8;
  d->groupsBox.bottom = d->rowsTop + visible*fieldPitch + 1;

  Rect scrollBounds = d->groupsBox;
  InsetRect(&scrollBounds, 1, 1);
  i16 contentW = scrollBounds.right - scrollBounds.left - SCROLL_BAR_WIDTH;
  Rect listBounds = {0, 0, contentW, (i16)(GridRows(d)*fieldPitch + 2)};
  d->groupsList.bounds = listBounds;
  InitScrollView(&d->groupsScroll, &scrollBounds, &d->groupsList,
      listBounds.bottom);

  for (i16 i = 0; i < d->numGroups; i++) {
    FieldRect(d, i*3 + colCount, &d->counts[i].asView.bounds);
    FieldRect(d, i*3 + colDie, &d->dies[i].asView.bounds);
    FieldRect(d, i*3 + colMod, &d->mods[i].asView.bounds);
    // a flat group's value reads plain ("0"), not as a "+0" rider
    d->mods[i].showSign = !d->groups[i].flat;
    d->mods[i].signedDisplay = !d->groups[i].flat;
  }

  d->sel = SelButtons(d) + OfferButtons(d);  // the default button
  d->pressed = false;
  d->inlineEdit = false;
  d->inGroups = false;
  if (d->gRow >= d->numGroups) d->gRow = 0;
  d->animating = false;
  d->dieLoaded = -1;  // force a reload for this visit's die type
}

// entry points ----------------------------------------------------------

/*
The field controls bind straight to the dialog's groups; the group index
rides in the control's data field. Counts sanitize on accept — magnitude
clamped, sign kept. Zero is legal: a modifier-only group contributes no
result slots (flat damage), and the sign lives in the count, so a zero
group is always positive.
*/
static const SelectOption dieOptions[] = {
  {"d4", 0}, {"d6", 1}, {"d8", 2}, {"d10", 3},
  {"d12", 4}, {"d20", 5}, {"d100", 6},
};

static i32 CountGet(View *v) { return dialog.groups[(i32)((EditNumView*)v)->data].count; }
static i32 ModGet(View *v)   { return dialog.groups[(i32)((EditNumView*)v)->data].mod; }
static i32 DieGet(View *v)   { return dialog.groups[(i32)((SelectView*)v)->data].dieIndex; }

static void CountSet(View *v, i32 val)
{
  DiceGroup *g = &dialog.groups[(i32)((EditNumView*)v)->data];
  i16 mag = Min(maxDice, Abs(val));
  g->count = val < 0 ? -mag : mag;
}

static void ModSet(View *v, i32 val)
{
  dialog.groups[(i32)((EditNumView*)v)->data].mod = Max(-99, Min(99, val));
}

static void DieSet(View *v, i32 val)
{
  dialog.groups[(i32)((SelectView*)v)->data].dieIndex = (i16)val;
}

static void EnsureInited(void)
{
  if (inited) return;
  Rect z = {0, 0, 0, 0};
  InitView((View*)&dialog, &z, RollDialogDraw, RollDialogInput,
      RollDialogActivate, nil);
  InitView(&dialog.groupsList, &z, GroupsListDraw, nil, nil, nil);
  dialog.gRow = 0;
  dialog.gCol = 0;

  for (i16 i = 0; i < MAX_DICE_GROUPS; i++) {
    InitEditNumView(&dialog.counts[i], &z);
    dialog.counts[i].getDisplayValue = CountGet;
    dialog.counts[i].getEditValue = CountGet;
    dialog.counts[i].setValue = CountSet;
    dialog.counts[i].data = (void*)(i32)i;

    InitSelectView(&dialog.dies[i], &z, dieOptions, (i16)ArrayCount(dieOptions));
    dialog.dies[i].getValue = DieGet;
    dialog.dies[i].setValue = DieSet;
    dialog.dies[i].data = (void*)(i32)i;

    InitEditNumView(&dialog.mods[i], &z);
    dialog.mods[i].getDisplayValue = ModGet;
    dialog.mods[i].getEditValue = ModGet;
    dialog.mods[i].setValue = ModSet;
    dialog.mods[i].showSign = true;
    dialog.mods[i].signedDisplay = true;
    dialog.mods[i].data = (void*)(i32)i;
  }
  inited = true;
}

// Runs the dialog. Actions run inline from the input handler, and their
// flows may reuse this record — the returned total is the last flow's.
static i32 RunFlow(RollDialog *d)
{
  PrepareDialog(d);
  Run((View*)d);
  if (spritesMade) { HideSprite(dieSprite); HideSprite(cursor); }
  return d->rolled ? d->total : -1;
}

// Runs the roll dialog. Returns the last-rolled total, or -1 if dismissed
// without rolling — note a negative-modifier pool can return a negative
// total, so flows that allow one should track "rolled" themselves.
i32 RunRoll(char *title, u32 type, DiceGroup *groups, u32 numGroups)
{
  EnsureInited();
  Assert(numGroups > 0 && numGroups <= MAX_DICE_GROUPS);

  dialog.title = title;
  dialog.info = nil;  // fresh entries always set info; only ^Reroll preserves
  dialog.dc = 0;
  dialog.hitMiss = false;
  dialog.outcome = -1;
  dialog.type = type;
  dialog.numGroups = numGroups;
  for (u32 i = 0; i < numGroups; i++) dialog.groups[i] = groups[i];
  StampPrimarySource(&dialog);

  dialog.rolled = false;
  dialog.keptSlot = -1;
  dialog.nat = 0;
  dialog.autoRoll = false;
  dialog.numPreOffers = 0;
  dialog.numPostOffers = 0;

  OpenFlowContext();
  StampRollSource((i32)EntityCardId(CurrentEntity()));

  // preroll sees all-zero results sized by the spec, and may transform it
  RecomputeShape(&dialog);
  CollectRollOffers(&dialog, "preroll", dialog.preOffers, &dialog.numPreOffers);

  i32 total = RunFlow(&dialog);
  CloseFlowContext();
  return total;
}

/*
^Roll: <spec> <results> <dc> <title> <info> ^Roll starts a new flow from
the top — the preroll hook fires and the edit state shows. title is a
string hash naming what's rolled ("CON Save"; 0 for a generic "Roll");
info is a display address from ^Format, or 0 for none — it answers "why
did this appear?" when the roll wasn't player-initiated. The dialog runs
synchronously within the calling evaluation, so the info string's arena
lifetime covers every use.

With dc 0, pushes the flow's total (-1 if dismissed without rolling). With
a nonzero dc the roll is judged: the result state offers Fail and Pass
(the total-vs-DC suggestion pre-selected), and the push is the player's
verdict — 1 pass, 0 fail, -1 walked away.
*/
void TrapRoll(CalcState *state)
{
  RollDialog *d = &dialog;
  EnsureInited();  // this may be the session's first roll
  Assert(state->top >= 5);
  char *infoStr = (char*)state->stack[--state->top];
  u32 titleHash = (u32)state->stack[--state->top];
  i32 dc = state->stack[--state->top];
  u32 resultsID = state->stack[--state->top];
  u32 specID = state->stack[--state->top];

  ClaimRollArgs(state, d, specID, resultsID);
  StampPrimarySource(d);

  d->title = titleHash ? GetString(titleHash) : "Roll";
  d->info = infoStr;
  d->dc = dc;
  d->hitMiss = false;  // continuations (^Reroll/^Reopen) preserve it
  d->outcome = -1;
  d->rolled = false;
  d->keptSlot = -1;
  d->nat = 0;
  d->autoRoll = false;
  d->numPreOffers = 0;
  d->numPostOffers = 0;

  OpenFlowContext();
  StampRollSource((i32)EntityCardId(CurrentEntity()));
  RecomputeShape(d);
  CollectRollOffers(d, "preroll", d->preOffers, &d->numPreOffers);
  i32 total = RunFlow(d);
  CloseFlowContext();
  state->stack[state->top++] = d->dc ? d->outcome : total;
}

/*
The attack flow's attack roll: a ^Roll-shaped entry judged at the table —
Hit and Miss in place of Fail/Pass, no DC. Claims the spec from the given
state, builds its own results, and runs the flow (preroll offers apply as
usual). Returns the verdict (1 hit, 0 miss, -1 walked away); a nat 20 on
the last-run flow reports crit for the damage roll to carry.
*/
i32 RunAttackRoll(CalcState *state, u32 specID, char *title, bool *crit)
{
  RollDialog *d = &dialog;
  EnsureInited();

  i32 *res = 0;
  VecMakeRoom(res, 1);  // allocate even when empty; nil table entries mean claimed
  u32 resultsID = AddList(state, res);
  ClaimRollArgs(state, d, specID, resultsID);
  StampPrimarySource(d);

  d->title = title;
  d->info = nil;
  d->dc = 0;
  d->hitMiss = true;
  d->outcome = -1;
  d->rolled = false;
  d->keptSlot = -1;
  d->nat = 0;
  d->autoRoll = false;
  d->numPreOffers = 0;
  d->numPostOffers = 0;

  OpenFlowContext();  // inherits the attack flow's context
  RecomputeShape(d);
  CollectRollOffers(d, "preroll", d->preOffers, &d->numPreOffers);
  RunFlow(d);
  CloseFlowContext();

  *crit = d->nat == 20;
  return d->outcome;
}

/*
^Reroll starts a new flow at the roll step — no preroll, no edit state —
rolling the 0 slots and keeping the rest. The ambient roll (the mutations an
action made over the open dialog) is claimed into the flow's own storage.
*/
void TrapReroll(CalcState *state)
{
  RollDialog *d = &dialog;
  EnsureInited();
  Assert(ambient.live);
  ClaimRollArgs(state, d, ambient.spec, ambient.results);
  ambient.live = false;  // consumed into the flow's own storage

  d->rolled = false;
  d->keptSlot = -1;
  d->nat = 0;
  d->autoRoll = true;
  d->numPreOffers = 0;
  d->numPostOffers = 0;

  OpenFlowContext();  // inherits: a continuation stays in its flow
  RunFlow(d);
  CloseFlowContext();
}

/*
^RollTotal: sums the current roll the way the dialog does — the kept die of
an adv/disadv pair, group signs, and modifiers — pushing the total. How a
postroll consumer reads "the damage dealt" off the ambient roll.
*/
void TrapRollTotal(CalcState *state)
{
  Assert(ambient.live);
  i32 *res = GetList(state, ambient.results);
  i32 *spec = GetList(state, ambient.spec);
  Assert(VecCount(spec) >= 2);

  u32 type = spec[0];
  bool twoTest = SpecTwoTest(state, spec);
  i16 mul = (!(type & ROLL_D20TEST) && (type & ROLL_CRIT)) ? 2 : 1;

  i32 total = 0;
  i16 slot = 0;
  for (u32 gi = 1; gi < VecCount(spec); gi++) {
    i32 *g = GetList(state, spec[gi]);
    i16 count = (i16)g[0];
    i16 sign = count < 0 ? -1 : 1;
    i16 slots = Abs(count)*mul + (gi == 1 && twoTest ? 1 : 0);
    for (i16 n = 0; n < slots; n++, slot++) {
      Assert(slot < (i16)VecCount(res));
      i32 face = res[slot];
      if (gi == 1 && twoTest && n < 2) {
        if (n > 0) continue;  // the pair contributes once
        face = (type & ROLL_ADV) ? Max(res[0], res[1]) : Min(res[0], res[1]);
      }
      total += sign*face;
    }
    total += g[2];
  }
  Assert(state->top < ArrayCount(state->stack));
  state->stack[state->top++] = total;
}

/*
^Reopen dismisses into a fresh edit state carrying the mutated roll — the
common shape for pre-roll offers that modify the roll (Bless adding its d4):
the action mutates the ambient roll, ^DismissModal, ^Reopen. The flow's
identity (title, info, dc) carries over, and the preroll offers re-collect
against the new spec so other effects can still apply. Offers self-gate with
applied marks (Bless marks "Bless"; the inherited context carries it into
the re-collection).
*/
void TrapReopen(CalcState *state)
{
  RollDialog *d = &dialog;
  EnsureInited();
  Assert(ambient.live);
  ClaimRollArgs(state, d, ambient.spec, ambient.results);
  ambient.live = false;  // consumed into the flow's own storage

  d->rolled = false;
  d->keptSlot = -1;
  d->nat = 0;
  d->outcome = -1;
  d->autoRoll = false;
  d->numPreOffers = 0;
  d->numPostOffers = 0;

  OpenFlowContext();  // inherits: a continuation stays in its flow
  RecomputeShape(d);
  CollectRollOffers(d, "preroll", d->preOffers, &d->numPreOffers);
  RunFlow(d);
  CloseFlowContext();
}

/*
Mode traps: ^SetAdv / ^SetDisadv OR an advantage bit into the ambient roll's
type, keeping the results list consistent — when the effective mode changes
between one and two test dice, a 0 slot is inserted at index 1 or slot 1 is
removed (never slot 0). They take nothing and chain: Portent's "^SetAdv
^SetDisadv" forces an effective-normal roll from any starting mode.
*/

static bool SpecTwoTest(CalcState *state, i32 *spec)
{
  u32 type = spec[0];
  u32 mode = type & (ROLL_ADV | ROLL_DISADV);
  if (!(type & ROLL_D20TEST)) return false;
  if (mode != ROLL_ADV && mode != ROLL_DISADV) return false;
  i32 *g0 = GetList(state, spec[1]);
  return VecCount(g0) >= 3 && g0[0] == 1 && g0[1] == 20;  // >=: a source may ride 4th
}

static void SetModeBit(CalcState *state, u32 bit)
{
  Assert(ambient.live);
  i32 *spec = GetList(state, ambient.spec);
  Assert(VecCount(spec) >= 2);

  bool before = SpecTwoTest(state, spec);
  spec[0] |= bit;
  bool after = SpecTwoTest(state, spec);

  i32 *res = GetList(state, ambient.results);
  if (after && !before) {
    VecPush(res, 0);
    for (u32 i = VecCount(res) - 1; i > 1; i--) res[i] = res[i - 1];
    res[1] = 0;
    SetList(state, ambient.results, res);  // the push may have moved the vec
  } else if (before && !after) {
    Assert(VecCount(res) >= 2);
    VecDelete(res, 1);
  }
}

void TrapSetAdv(CalcState *state) { SetModeBit(state, ROLL_ADV); }
void TrapSetDisadv(CalcState *state) { SetModeBit(state, ROLL_DISADV); }

/*
^SetCrit: ORs the crit bit into the ambient roll; when crit becomes newly
effective (never on a d20 test), each pool group gains its own count of
fresh 0 slots beside its block.
*/
void TrapSetCrit(CalcState *state)
{
  Assert(ambient.live);
  u32 resultsID = ambient.results;
  i32 *spec = GetList(state, ambient.spec);
  Assert(VecCount(spec) >= 2);

  bool before = (spec[0] & ROLL_CRIT) && !(spec[0] & ROLL_D20TEST);
  spec[0] |= ROLL_CRIT;
  bool after = (spec[0] & ROLL_CRIT) && !(spec[0] & ROLL_D20TEST);
  if (after == before) return;

  i32 *res = GetList(state, resultsID);
  i32 *doubled = 0;
  VecMakeRoom(doubled, 1);  // allocate even when empty; nil entries mean claimed
  i16 slot = 0;
  for (u32 gi = 1; gi < VecCount(spec); gi++) {
    i32 *g = GetList(state, spec[gi]);
    i16 count = (i16)Abs(g[0]);
    for (i16 n = 0; n < count; n++, slot++) {
      Assert(slot < (i16)VecCount(res));
      VecPush(doubled, res[slot]);
    }
    for (i16 n = 0; n < count; n++) VecPush(doubled, 0);
  }
  Assert(slot == (i16)VecCount(res));
  FreeVec(res);
  SetList(state, resultsID, doubled);
}

// ^RollSpec / ^RollResults: the current roll's raw spec / results list —
// the escape hatch for the rare card that writes slots directly (Exhaustion
// rewriting a mod, Portent writing the foretold die). Ordinary cards use the
// verbs. `^RollSpec 0 @` reads the type outside a callback; inside one the
// type is the input.
void TrapRollSpec(CalcState *state)
{
  Assert(ambient.live);
  Assert(state->top < ArrayCount(state->stack));
  state->stack[state->top++] = (i32)ambient.spec;
}

void TrapRollResults(CalcState *state)
{
  Assert(ambient.live);
  Assert(state->top < ArrayCount(state->stack));
  state->stack[state->top++] = (i32)ambient.results;
}

/*
<num> <die> <mod> <type> ^DamageRoll: builds and runs a one-group
damage-category roll — the spec-and-zeros bookkeeping done in C, where an
authored zero count can't go wrong. num clamps at 0, so count arithmetic
that folds negative rolls nothing. The title is the current card's name;
the info line is "<Type> damage" (type 0 for none). Pushes the flow's
total. Multi-type damage still specs its groups by hand through ^Roll.
*/
void TrapDamageRoll(CalcState *state)
{
  RollDialog *d = &dialog;
  EnsureInited();
  Assert(state->top >= 4);
  u32 typeHash = (u32)state->stack[--state->top];
  i32 mod = state->stack[--state->top];
  i32 die = state->stack[--state->top];
  i32 num = state->stack[--state->top];
  if (num < 0) num = 0;

  char *info = nil;
  if (typeHash) {
    static bool registered = false;
    if (!registered) { RegisterString("%s damage"); registered = true; }
    state->stack[state->top++] = (i32)typeHash;
    state->stack[state->top++] = (i32)HashStr("%s damage");
    DoTrap(HashStr("Format"), state);
    info = (char*)state->stack[--state->top];
  }

  d->title = EntityCardName(CurrentEntity());
  if (!d->title) d->title = "Damage";
  d->info = info;
  d->dc = 0;
  d->hitMiss = false;
  d->outcome = -1;
  d->type = ROLL_DAMAGE;
  d->numGroups = 1;
  // the primary group's source is the casting card itself: no label
  // (the title names it), but [Select] on the row opens its detail
  d->groups[0].label = nil;
  d->groups[0].count = (i16)Min(maxDice, num);
  d->groups[0].dieIndex = DieIndex(die);
  d->groups[0].mod = (i16)Max(-99, Min(99, mod));
  d->groups[0].source = EntityCardId(CurrentEntity());

  d->rolled = false;
  d->keptSlot = -1;
  d->nat = 0;
  d->autoRoll = false;
  d->numPreOffers = 0;
  d->numPostOffers = 0;

  OpenFlowContext();
  StampRollSource((i32)EntityCardId(CurrentEntity()));
  // the damage type is machine-checkable roll context (design.md "Roll
  // context"): Elemental Adept's rewrite gates on it
  if (typeHash) ParkCurDamageType((i32)typeHash);
  RecomputeShape(d);
  CollectRollOffers(d, "preroll", d->preOffers, &d->numPreOffers);
  i32 total = RunFlow(d);
  CloseFlowContext();
  Assert(state->top < ArrayCount(state->stack));
  state->stack[state->top++] = total;
}

/*
The save/skill constructors (design.md "Roll context"): build a one-group
d20 test, park its typed context, stamp the source, judge against the DC
exactly as ^Roll does (dc 0 = bare total). The title/info strings live in
the caller's frame across this synchronous run. mod is the group's modifier
(the resolved save/skill stat); parkHash is the value the typed context
reads (the ability or skill).
*/
static i32 RunConstructedRoll(u32 type, i32 mod, i32 dc, char *title, char *info,
    void (*park)(i32), i32 parkHash)
{
  RollDialog *d = &dialog;
  EnsureInited();
  d->title = title;
  d->info = info;
  d->dc = dc;
  d->hitMiss = false;
  d->outcome = -1;
  d->type = type;
  d->numGroups = 1;
  d->groups[0].label = nil;
  d->groups[0].count = 1;
  d->groups[0].dieIndex = DieIndex(20);
  d->groups[0].mod = (i16)Max(-99, Min(99, mod));
  d->groups[0].source = EntityCardId(CurrentEntity());

  d->rolled = false;
  d->keptSlot = -1;
  d->nat = 0;
  d->autoRoll = false;
  d->numPreOffers = 0;
  d->numPostOffers = 0;

  OpenFlowContext();
  StampRollSource((i32)EntityCardId(CurrentEntity()));
  park(parkHash);
  RecomputeShape(d);
  CollectRollOffers(d, "preroll", d->preOffers, &d->numPreOffers);
  i32 total = RunFlow(d);
  CloseFlowContext();
  return dc ? d->outcome : total;
}

// builds "<a><b>" into buf and returns it; both interned/literal ASCII
static char *Join2(char *buf, char *a, char *b)
{
  char *e = buf;
  u32 la = StrLen(a); Copy(a, e, la); e += la;
  u32 lb = StrLen(b); Copy(b, e, lb); e += lb;
  *e = 0;
  return buf;
}

/*
<ability> <dc> <info> ^SaveRoll: builds {save {1 20 Save<Ability>}}, parks
^CurSave with the ability, titles "<Ability> Save", and judges like ^Roll.
Concentration's CON save. ability is the bare ability hash ("CON").
*/
void TrapSaveRoll(CalcState *state)
{
  Assert(state->top >= 3);
  char *info = (char*)state->stack[--state->top];
  i32 dc = state->stack[--state->top];
  u32 ability = (u32)state->stack[--state->top];

  char *ab = GetString(ability);       // "CON"
  char statName[24], title[24];
  Join2(statName, "Save", ab);         // "SaveCON"
  Join2(title, ab, " Save");           // "CON Save"
  i32 mod = StatValue(statName);

  i32 verdict = RunConstructedRoll(ROLL_SAVE, mod, dc, title, info,
      ParkCurSave, (i32)ability);
  Assert(state->top < ArrayCount(state->stack));
  state->stack[state->top++] = verdict;
}

/*
<skill> <dc> <info> ^SkillRoll: builds {check {1 20 <skill>}}, parks
^CurSkill with the skill, titles the skill name, and judges like ^Roll. The
skill's check stat comes from the shared skill table (stats.c).
*/
void TrapSkillRoll(CalcState *state)
{
  Assert(state->top >= 3);
  char *info = (char*)state->stack[--state->top];
  i32 dc = state->stack[--state->top];
  u32 skill = (u32)state->stack[--state->top];

  const SkillDef *def = FindSkill(skill);
  Assert(def);
  i32 mod = StatValue(def->stat);

  i32 verdict = RunConstructedRoll(ROLL_CHECK, mod, dc, def->label, info,
      ParkCurSkill, (i32)skill);
  Assert(state->top < ArrayCount(state->stack));
  state->stack[state->top++] = verdict;
}

/*
<num> <die> <mod> ^AddGroup: appends a (num, die, mod) group to the ambient
roll's spec and its zero result slots to the results, together — maintaining
the invariant. A negative num is a subtracting group (Bless adds "1 4 0";
Bane would spec a negative die count elsewhere in the roll). The group's
source is stamped with the current card, so the dialog can answer "where did
this d4 come from?" (design.md "Rolling Dice").
*/
void TrapAddGroup(CalcState *state)
{
  Assert(ambient.live);
  Assert(state->top >= 3);
  i32 mod = state->stack[--state->top];
  i32 die = state->stack[--state->top];
  i32 num = state->stack[--state->top];
  u32 resultsID = ambient.results;
  u32 specID = ambient.spec;

  i32 *group = 0;
  VecPush(group, num);
  VecPush(group, die);
  VecPush(group, mod);
  u32 source = EntityCardId(CurrentEntity());
  if (source) VecPush(group, (i32)source);
  u32 groupID = AddList(state, group);

  i32 *spec = GetList(state, specID);
  VecPush(spec, (i32)groupID);
  SetList(state, specID, spec);  // the push may have moved the vec

  bool crit = (spec[0] & ROLL_CRIT) && !(spec[0] & ROLL_D20TEST);
  i16 slots = (i16)Abs(num)*(crit ? 2 : 1);
  i32 *res = GetList(state, resultsID);
  for (i16 n = 0; n < slots; n++) VecPush(res, 0);
  SetList(state, resultsID, res);
}

// ^PickDie: runs the current roll's results grid as a die picker and pushes
// the chosen slot index, or -1 if dismissed. Zero entries are unrolled and
// skipped; a single available die picks itself.
void TrapPickDie(CalcState *state)
{
  Assert(ambient.live);
  i32 *res = GetList(state, ambient.results);
  i16 count = VecCount(res);

  i16 avail = 0, lastAvail = -1;
  for (i16 i = 0; i < count; i++) {
    if (res[i]) { avail++; lastAvail = i; }
  }

  i32 choice = -1;
  if (avail == 1) {
    choice = lastAvail;
  } else if (avail > 1) {
    RunGrid(res, count, -1, true);
    choice = grid.choice;
  }
  Assert(state->top < ArrayCount(state->stack));
  state->stack[state->top++] = choice;
}

// The generic roller keeps its spec across visits
void RunDiceDialog(void)
{
  static DiceGroup groups[1] = {{nil, 1, 5, 0, 0, false}};  // 1 d20 + 0

  RunRoll("Roll Dice", 0, groups, 1);
  groups[0] = dialog.groups[0];
}

i32 RunPoolDialog(char *title, DiceGroup *groups, u32 numGroups)
{
  return RunRoll(title, 0, groups, numGroups);
}

void RunD20Test(char *title, u32 type, i32 modifier)
{
  DiceGroup group = {nil, 1, 5, (i16)Max(-99, Min(99, modifier)), 0, false};  // 1d20 + mod
  RunRoll(title, type, &group, 1);
}

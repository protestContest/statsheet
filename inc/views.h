#pragma once
#include "view.h"
#include "calc.h"

#define BG      RGB(128,184,128)
#define WIN_BG  RGB(200,200,200)

typedef struct {
  View asView;
  View **pages;
  u32 curPage;
} PageList;

void InitPageList(void);
void AddPage(View *page);
void SelectPage(u32 pageNum);
View *GetPageList(void);
bool PageIsCurrent(View *page);
void RedrawPage(void);
void DrawPageShell(char *title);

/*
A menu is a modal dialog showing a vertical list of options. [Up] and
[Down] move the cursor ([Left]/[Right] by a page when it scrolls), [B]
dismisses. [A] has three modes per item:

- a plain item (no handler) closes the menu with RunMenu returning its
  index (-1 on dismiss) for the caller to dispatch on — the pick menus;
- a HIERARCHICAL handler item runs in place: the menu stays on the run
  stack beneath what the handler opens, so [B] above walks back to it
  level by level — the action menu's groups;
- a LEAF handler item (leaf = true) closes the WHOLE menu chain first;
  the outermost owner collects it (TakePendingMenuLeaf) and runs it over
  the main screen, so finishing (or backing out of) the action lands on
  the page, not in the menus.

The run stack repaints whatever a closing menu covered.
*/

typedef struct {
  char *label;
  void (*handler)(void);
  char *detail;    // optional right-aligned secondary text
  bool disabled;   // drawn dim; [A] won't choose it (still browsable)
  bool leaf;       // handler is a LEAF action: the whole menu chain
                   // closes first, and it runs over the main screen
} MenuItem;

struct Menu;
typedef void (*MenuSelectFn)(struct Menu *menu, i32 index);
// optional per-row charges strip (the cast menu's slot rows): fill
// (total, used) and return true for rows that carry one
typedef bool (*MenuChargesFn)(struct Menu *menu, u32 index,
    i32 *total, i32 *used);

typedef struct Menu {
  View asView;
  MenuItem *items;
  u32 numItems;
  u32 selected;
  u32 offset;      // index of the first visible item
  u32 maxVisible;  // rows that fit; the list scrolls when numItems exceeds it
  bool chosen;
  bool close;             // an onSelect callback may set it to dismiss the
                          // menu as cancelled (the save picker's delete)
  char *title;            // optional title bar (the creation pickers)
  char *info;             // optional short message under the title
  MenuSelectFn onSelect;  // optional [Select] handler; items redraw after
  MenuChargesFn rowCharges;  // optional charges strip, right-aligned in
                             // the row; widen the menu to make room
} Menu;

// widen a laid-out menu (recentered): room for row decorations the item
// labels don't account for (the cast menu's charges strips)
void WidenMenu(Menu *menu, i16 extra);

void InitMenu(Menu *menu, MenuItem *items, u32 numItems);
// the leaf action a closing chain carried, cleared on read (menu.c)
void (*TakePendingMenuLeaf(void))(void);
void InitMenuTitled(Menu *menu, char *title, MenuItem *items, u32 numItems);
void InitMenuMsg(Menu *menu, char *title, char *info, MenuItem *items,
    u32 numItems);
i32 RunMenu(Menu *menu);

// short text entry over a character grid (design.md "UI Architecture");
// fills text (maxLen chars + NUL), false on cancel
bool RunKeyboard(char *title, char *text, u32 maxLen);

// character creation's point-buy; writes the six base scores on confirm
bool RunAbilityPicker(bool resume);

// The Level Up walk (level + 1: the silent auto-grants, then the levelup
// hook's checklist) without the action-menu confirm. True when the
// checklist closed via Done — character creation runs it for the 0 -> 1
// step and reads false ([B]) as a step back (design.md "Character
// Creation").
bool RunLevelUp(void);
// the rests (model.md "Resting"): start hooks, the checklist, then on Done
// the standard effects, pool refills and end hooks (action_menu.c)
void RunShortRest(void);
void RunLongRest(void);

// the create-character container view (create_character.c): drives the
// creation dialog sequence over its own field; true when a character was
// created and saved, false when the player backed out to the splash
bool RunCreateCharacter(void);

/*
A checklist is a menu variant for a set of one-time steps (leveling up,
resting — see design.md "Leveling Up"). [A] runs the selected item's handler
in place, marks it with a check, and advances to the next unrun item; the
list stays open until [B]. A title names the occasion ("Level 8").
*/
typedef struct {
  View asView;
  char *title;
  MenuItem *items;   // labels (the handler field is unused — see run)
  bool *done;        // parallel to items; set when an item has been run
  u32 numItems;
  void (*run)(u32 index);       // [A] runs this with the item's index
  void (*onSelect)(u32 index);  // optional [Select]: open the item's card
  bool close;                   // set via CloseRunningChecklist (Done)
  bool toggle;                  // multi-select mode: [A] flips done[] and
                                // run() is the change notification
  bool manualAdvance;           // the run handler owns the check/advance
                                // decision (offers.c's cancel/advance rules):
                                // it sets done[] and selected, and `advance`
  bool advance;                 // (manualAdvance) advance past the run row
  char *info;                   // optional live line under the title (the
                                // multi-select "Choose N"); redraws with
                                // the items
  u32 selected;
  u32 offset;
  u32 maxVisible;
} Checklist;

void InitChecklist(Checklist *cl, char *title, MenuItem *items, bool *done,
    u32 numItems, void (*run)(u32 index));
void InitChecklistToggle(Checklist *cl, char *title, char *info,
    MenuItem *items, bool *done, u32 numItems, void (*run)(u32 index));
void RunChecklist(Checklist *cl);
// a generic multi-select toggle checklist: `checked` (num+1 entries, the
// last is Done) carries the selection in and out; cap limits the checks
// disabled (nil = none) dims rows that can't be picked — an already-held
// proficiency from another source. Returns true when Done committed;
// false on [B], a CANCEL — the caller discards checked[]
bool RunMultiChoose(char *title, char *noun, char **labels, u32 num,
    u32 cap, bool *checked, bool *disabled);
// the claimed-flag multi-select (a class's skill proficiencies) — chosen
// labels set their flag stats and record claims in the entity's slots
void RunChooseProfs(void *entity, char *title, char *noun, char **labels,
    char **flags, u32 num, char **slots, u32 numSlots);
// swap in a grown item set mid-run (an item's value widened its row)
void ChecklistGrow(Checklist *cl, MenuItem *items, bool *done, u32 numItems);
/*
The offer engine (offers.c): a flow resets the build, pushes its own
steps, collects a hook's option records, and runs the checklist. A
`setup:`/`levelupactions:`/`editactions:`/`shortrestactions:`/
`longrestactions:` callback answers a LIST of records
`{label {slotNames} action [value]}`; the checklist mediates the slots
(read into the action, write the return back, zero-fill) — checked = the
slots hold choices (design.md "Leveling Up"). True results mean
closed-via-Done. RunFeatureSetup runs a card's setup records as its own
checklist (a standalone grant); PushPendingSetup flattens the setup rows
of features granted at-or-after `before` into the build (background →
species → class order).
*/
void OfferReset(void);
void OfferPushStep(char *label, void (*fn)(void));
void CollectOffers(char *hook);
void PushPendingSetup(u32 firstId);  // features with ids from firstId on
bool RunOfferChecklist(char *title);
bool RunFeatureSetup(void *owner, char *title);
// the EDIT presentation: setup rows ∪ "editactions" extras as a plain
// menu — random access, remembered values, no Done row (design.md "Cards")
// the Edit menu of any instance: setup rows, pools, onedit (offers.c)
struct Instance;
struct Card;
void RunInstanceEdit(struct Instance *inst);
bool InstanceHasEdit(struct Card *def);
void CloseRunningChecklist(void);  // finish from an item handler (Done)
Checklist *RunningChecklist(void); // the open checklist, for its handlers

void InitActionMenu(void);
void RunActionMenu(void);

// The action menu's shared entries show everywhere; a page registers its
// own extras here (Add Item on the items page), appended while it's current.
void SetPageAction(View *page, char *label, void (*handler)(void));

/*
The roll dialog: one dialog serves every roll, and the roll type selects its
options. The type is a bitmask of a category plus mode bits: advantage and
disadvantage OR in independently (both set reads as a normal roll), and crit
doubles each pool group's dice. A type with no category is a generic roll.
*/

#define ROLL_CHECK     0x001
#define ROLL_SAVE      0x002
#define ROLL_ATTACK    0x004
#define ROLL_DAMAGE    0x008
#define ROLL_HEALING   0x010
#define ROLL_HITDICE   0x020
#define ROLL_DEATHSAVE 0x040
#define ROLL_D20TEST   (ROLL_CHECK | ROLL_SAVE | ROLL_ATTACK | ROLL_DEATHSAVE)
#define ROLL_CATEGORY  0x0FF  // the category bits; all clear = generic roll
#define ROLL_ADV       0x100
#define ROLL_DISADV    0x200
#define ROLL_CRIT      0x400

#define MAX_DICE_GROUPS 8

typedef struct {
  char *label;   // drawn left of the row; nil for none
  i16 count;
  i16 dieIndex;  // index into the die type table (d4..d100), not a die size
  i16 mod;
  u32 source;    // the contributing card's id, or 0 — stamped by the
                 // group-adding traps; the row label displays it
  bool flat;     // authored with zero dice (Unarmed Strike's 1 + STR):
                 // the row shows only the flat value, no count/die fields
} DiceGroup;

// Runs the roll dialog with the caller's groups (pre-filled but editable).
// Returns the last-rolled total, or -1 if dismissed without rolling.
i32 RunRoll(char *title, u32 type, DiceGroup *groups, u32 numGroups);

// die size (6, 8, 20, ...) -> index into the die-type table, for building a
// DiceGroup from a stat like HitDieType
i16 DieIndexForSize(i32 size);

void RunDiceDialog(void);
i32 RunPoolDialog(char *title, DiceGroup *groups, u32 numGroups);

// A d20 test: 1d20 + modifier as an editable group, with advantage and
// disadvantage. The type (ROLL_CHECK, ROLL_SAVE, ...) matters: hook offers
// filter on it — Bless applies to saves, Guidance to checks.
void RunD20Test(char *title, u32 type, i32 modifier);

// The attack flow's attack roll: Hit/Miss verdict at the table (1/0, -1
// walked away); crit reports a nat 20 for the damage roll to carry.
i32 RunAttackRoll(CalcState *state, u32 specID, char *title, bool *crit);

// roll flow traps, implemented with the roll dialog, registered in traps.c
void TrapRoll(CalcState *state);
void TrapReroll(CalcState *state);
void TrapReopen(CalcState *state);
void TrapPickDie(CalcState *state);
void TrapSetAdv(CalcState *state);
void TrapSetDisadv(CalcState *state);
void TrapSetCrit(CalcState *state);
void TrapAddGroup(CalcState *state);
void TrapRollTotal(CalcState *state);
void TrapDamageRoll(CalcState *state);
void TrapRollSpec(CalcState *state);
void TrapRollResults(CalcState *state);
void TrapSaveRoll(CalcState *state);
void TrapSkillRoll(CalcState *state);

// cast flow traps (spell_picker.c) and the generic chooser (menu.c)
void TrapPrepareSpell(CalcState *state);
void TrapSwapSpell(CalcState *state);
void TrapPreparedList(CalcState *state);
void TrapExpendCast(CalcState *state);   // <spellId> <slotLevel> -- level
void TrapFreeCast(CalcState *state);     // <spellId> <level> -- level' (spell_picker.c)
void TrapSlotOffers(CalcState *state);   // <spellId> -- offers (spell_picker.c)
void TrapPickSpell(CalcState *state);   // <title> <current> -- id (spell_picker.c)
void TrapPickLevel(CalcState *state);   // <spellId> <current> -- level (spell_picker.c)
void TrapCast(CalcState *state);
void TrapCastable(CalcState *state);
void TrapSpellFlags(CalcState *state);
void TrapSpellSchool(CalcState *state);
void TrapSpellKnown(CalcState *state);
void TrapSpellLevel(CalcState *state);
void TrapSpellPrepared(CalcState *state);
void TrapLearnSpell(CalcState *state);  // <spellId> ^LearnSpell (spells.c)
void TrapLearnSpells(CalcState *state); // <spellIds> learn a list (spell_picker.c)
void TrapForgetSpells(CalcState *state); // <spellIds> forget a list (spell_picker.c)
void TrapChooseSpells(CalcState *state); // pure Choose-N spell dialog (spell_picker.c)
void TrapGrantFeature(CalcState *state); // <name> ^GrantFeature (feature.c)
void TrapChooseProfs(CalcState *state);  // skill-proficiency multi-select (feature.c)
void TrapGrantFeatureVersion(CalcState *state); // <version> <name> (feature.c)
void TrapRevokeFeatureVersion(CalcState *state); // <version> <name> (feature.c)
void TrapRevokeGrants(CalcState *state); // cascade the entity's grants (feature.c)
void TrapGranted(CalcState *state);      // <variant> <name> -- 0/1 (feature.c)
void TrapRevertBumps(CalcState *state); // reverse a bump distribution (ability_picker.c)
void TrapApplyBumps(CalcState *state);  // apply a bump distribution (ability_picker.c)
void TrapAbilityBumps(CalcState *state); // pure bump distribution dialog (ability_picker.c)
void TrapSpellDuration(CalcState *state);
void TrapMenu(CalcState *state);
void TrapChoose(CalcState *state);  // titled ^Menu with a message (menu.c)
void TrapToggleFlags(CalcState *state);  // feature_page.c
void TrapChooseFeat(CalcState *state);   // pure feat picker (feature_page.c)

/*
A scroll view draws its child translated up by the scroll offset and clipped
to the scroll view's bounds, with a scroll bar on the right edge. The child's
bounds are in content coordinates: (0,0) is the top-left of the scrollable
content, which appears at the scroll view's top-left when the offset is 0.

The scroll view handles no input itself; its owner drives the offset through
the Scroll* functions, which redraw when the offset changes.
*/

#define SCROLL_BAR_WIDTH 3

typedef struct {
  View asView;
  View *child;
  i16 offset;
  i16 contentHeight;
} ScrollView;

void InitScrollView(ScrollView *view, Rect *bounds, View *child, i16 contentHeight);
void ScrollTo(ScrollView *view, i16 offset);
void ScrollBy(ScrollView *view, i16 delta);
void ScrollToVisible(ScrollView *view, Rect *rect);

struct StatPage;

typedef struct {
  View asView;
  struct StatPage *page;
} StatGrid;

struct StatCell;

typedef struct StatPage {
  View asView;
  char *title;
  struct StatCell *cells;  // vec, final after init (observer ctx stability)
  u32 selected;
  u32 cursorSprite;
  StatGrid grid;
  ScrollView scroll;
} StatPage;

void InitStatPage(StatPage *page);

// the death save screen (death_save.c): takes over when Take Damage
// drops HP to 0; resolves with an alert at three passes or failures
void RunDeathSave(void);

typedef i32 (*GetNumFn)(View *view);
typedef void (*SetNumFn)(View *view, i32 value);

typedef struct {
  View asView;
  GetNumFn getDisplayValue;
  GetNumFn getEditValue;
  SetNumFn setValue;
  bool showSign;        // '+' prefix while editing
  bool signedDisplay;   // '+' prefix in the inactive display too
  void *data;  // context for the get/set callbacks
  bool editing;
  i32 editValue;
} EditNumView;

void InitEditNumView(EditNumView *view, Rect *bounds);
void ShowNumArrows(EditNumView *view, bool show);  // hot hosts' affordance

/*
EditNumView's sibling for enumerated values: (label, value) options, the
current value's label shown, editing stepping through the options with
horizontal arrows. setValue receives the chosen option's value.
*/
typedef struct {
  char *label;
  i32 value;
} SelectOption;

typedef struct {
  View asView;
  const SelectOption *options;
  i16 numOptions;
  GetNumFn getValue;
  SetNumFn setValue;
  void *data;  // context for the get/set callbacks
  bool editing;
  i16 editIndex;
} SelectView;

void InitSelectView(SelectView *view, Rect *bounds,
    const SelectOption *options, i16 numOptions);

typedef struct EditStatView {
  View asView;
  EditNumView numView;
  char *label;
  char *statName;
} EditStatView;

EditStatView *NewEditStatView(char *label, char *statName, bool editAdj, Rect *bounds);

typedef struct {
  View asView;
  char *text;
} LabelView;

LabelView *NewLabelView(char *text);

// an 8x8 spritesheet tile blitted straight into the row (^DrawTile), no
// OAM sprite — the pixels are copied from the loaded sheet like a glyph
typedef struct {
  View asView;
  u16 tile;
} TileView;

TileView *NewTileView(u16 tile);

/*
An HStack lays out its children left to right, offering space by layout
priority (see LayoutView). A spacer accepts whatever it's offered at priority
-1, absorbing leftover space and pushing later children right. Feature rows
are HStacks built by widget traps.
*/

typedef struct {
  View asView;
  View **children;  // vec; the stack owns them and destroys them with itself
  i16 spacing;
} HStack;

HStack *NewHStack(i16 spacing);
void HStackAdd(HStack *stack, View *child);
View *NewSpacer(void);

// runs a widget expression; the views it builds become an HStack row
HStack *BuildWidgetRow(char *viewDef);

// a read-only checkbox bound to a quoted expression, evaluated per draw
typedef struct {
  View asView;
  u8 *binding;
} CheckboxView;

CheckboxView *NewCheckboxView(u8 *binding);

// a number paired with a toggle, dimmed when the toggle is set;
// the binding pushes (value, used)
typedef struct {
  View asView;
  u8 *binding;
} SpentView;

SpentView *NewSpentView(u8 *binding);
bool IsSpentView(View *view);

// a row of pips showing a used count against a total;
// the binding pushes (total, used), or the view shows a pool's uses
typedef struct {
  View asView;
  u8 *binding;
  struct Instance *pool;  // without a binding: the pool's instance and slot
  u32 slot;
} ChargesView;

ChargesView *NewChargesView(u8 *binding);
ChargesView *NewPoolChargesView(struct Instance *inst, u32 slot);
// the row a card with pools and no viewdef gets: an optional label, then
// one charges strip per pool (instance.c)
View *PoolRow(struct Instance *inst, char *label);

// a bare number reflecting a quoted expression, re-evaluated per draw
typedef struct {
  View asView;
  u8 *binding;
} ValueView;

ValueView *NewValueView(u8 *binding);

// "used/total" text for pools too large for pips;
// the binding pushes (total, used)
typedef struct {
  View asView;
  u8 *binding;
} FractionView;

FractionView *NewFractionView(u8 *binding);

// a string chosen from a list of labels by a bound value
typedef struct {
  View asView;
  u32 *labels;  // vec of string hashes; the view owns it
  u8 *binding;
} OptionsView;

OptionsView *NewOptionsView(i32 *labels, u32 numLabels, u8 *binding);

// the charges drawing, shared with the slot-recovery dialog's rows; the
// caller sets the background for the erase
i16 ChargeCellSize(void);
i16 ChargesWidth(i32 total);
void DrawCharges(i16 left, i16 top, i32 total, i32 used);

// the slot-recovery dialog (slot_dialog.c)
void TrapPickSlots(CalcState *state);

// a modal number entry; returns the value, or -1 on cancel
i32 RunNumberPrompt(char *title, i32 initial, i32 min, i32 max);

// a modal yes/no confirm (confirm.c): a message over two buttons, the no
// button rightmost and pre-selected as the safe out. True for yes.
bool RunConfirm(char *text, char *yesLabel, char *noLabel);

// the card-scan flow (scan_dialog.c): scan dialog -> preview -> commit,
// looping until dismissed (design.md "Data Cards")
void RunScanDialog(void);

// hit-point changes: the Damage/heal action's implementation, shared with
// the ^Damage/^Heal traps (action_menu.c)
void ApplyDamage(i32 amount);
void ApplyHeal(i32 amount);
void ApplyTypedDamage(i32 amount, u32 type);  // runs the "predamage" flow
void TrapDamage(CalcState *state);
void TrapHeal(CalcState *state);
void TrapResist(CalcState *state);
void TrapVulnerable(CalcState *state);
void TrapImmune(CalcState *state);

struct Instance;
typedef struct {
  View asView;
  u32 selected;
  u32 cursorSprite;
  View list;
  ScrollView scroll;
  struct Instance **rows;  // vec: display order — descending viewpriority
                          // (ties keep grant order); rebuilt per layout
  u32 featuresSeen;       // FeaturesVersion() the rows were built at
} FeaturePage;

void InitFeaturePage(FeaturePage *page);

// Feature rows live in the scroll view's content coordinates; observers
// invalidate their on-screen rect through this translation.
void InvalFeatureRow(View *row);
void RelayoutFeatures(void);  // full relay + repaint (grant/revoke changes rows)
void RefreshFeatureRow(void *feat);  // one rebuilt row (^SetState): repaint it alone

typedef struct {
  View asView;
  u32 selected;
  u32 cursorSprite;
  u32 effectsSeen;  // EffectsVersion at the last layout
  View list;
  ScrollView scroll;
} EffectsPage;

void InitEffectsPage(EffectsPage *page);

typedef struct {
  View asView;
  u32 selected;     // content row: 0 gold, 1 attuned (skipped), 2.. entries
  u32 cursorSprite;
  u32 itemsSeen;    // ItemsVersion at the last layout
  EditNumView gold;
  View list;
  ScrollView scroll;
} ItemsPage;

void InitItemsPage(ItemsPage *page);

/*
A block of text, wrapped greedily at word boundaries within the view's
width; newlines force breaks. Line starts are computed at init for the
bounds' width and cached, so drawing touches only visible lines. TextViewHeight
gives the wrapped height, for sizing scrollable content.
*/
typedef struct {
  View asView;
  char *text;
  u32 *lineStarts;  // vec; FreeTextView releases it
} TextView;

void InitTextView(TextView *tv, Rect *bounds, char *text);
void FreeTextView(TextView *tv);
i16 TextViewHeight(TextView *tv);

typedef struct {
  View asView;
  u32 selected;
  u32 cursorSprite;
  View list;
  ScrollView scroll;
  u32 knownSeen;        // KnownVersion at the last rebuild
  u32 preparedSeen;     // PreparedVersion at the last rebuild
  u32 *visible;         // vec of spell indices currently listed
} SpellbookPage;

void InitSpellbookPage(SpellbookPage *page);


struct Card;
void RunSpellDetail(struct Card *spell);
// the scan preview's presentation: the spell detail with a footer
// button; true when the button closed it
bool RunSpellDetailButton(struct Card *spell, char *button);

/*
The card detail (card_detail.c): the universal [Select] answer — any UI
element that comes from a card opens its definition. Title, a metadata
header — a first line of left text plus a right-aligned segment, and an
optional second left-aligned line (an item's flag words) — and the
description as wrapped scrollable text. The view owns desc and frees it
on close: decompressed heap text, or a no-op for a def's resident
string. The optional action hook runs on [Start] (the spell actions
menu).
*/
typedef void (*CardActionFn)(void *ctx);
void RunCardDetail(char *title, char *metaLeft, char *metaRight,
    char *meta2, char *desc, CardActionFn action, void *actionCtx);
// the footer-button presentation (the scan preview's "Add"): a single
// always-selected button under the scroll area; true when the button
// closed it, false for [B]
bool RunCardDetailButton(char *title, char *metaLeft, char *metaRight,
    char *meta2, char *desc, char *button);
void ShowCardDetail(void *entity);  // resolve the kind, show its card

// Preparing past the maximum offers a swap: choose a prepared spell of the
// same kind to unprepare in its place. Shared by the spellbook detail and
// the prepare picker.
void PrepareWithSwap(struct Card *spell);

// The spell picker: the main casting flow (see spell_picker.c). pinnedLevel 0
// lists all prepared spells and collects cast offers after the spell; a
// positive level is a level feature's flow, pinned to that slot.

// Runs the cast-offer flow for a spell, from any entry point. Returns the
// offer action's result: the effective level cast (>= 0), -1 when the player
// backed out, or -2 when there is no offer at all (not castable).
i32 RunCastOffers(struct Card *spell);

// Spellcasting's Prepare Spell flow: toggle prepared spells across the book.
void RunPreparePicker(void);

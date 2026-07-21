#include "kit.h"
#include "sprite.h"
#include "effect.h"
#include "hooks.h"
#include "views.h"

#define cursorTile  512
#define sideMargin  10
#define topPad      4

#define rowPitch (LineHeight() + 2)

/*
The effects page: one name row per active *definition*, in add order —
same-name instances collapse to one row bound to the oldest instance, and
the row's menu lists each instance by source (design.md "Dependent
effects"). The cursor selects a row, wrapping at the ends; [A] opens the
row's menu: Use (when the def declares onuse) and removal. Effects are
added by flows (casting a Concentration spell) or manually via the action
menu's "Add Effect".
*/

static SpriteDef cursorDef = { SpriteSize8x8, 0, 0, 1, {cursorTile} };

static EffectsPage *effectsPage = 0;  // the single instance, for the observer

static u32 *rowFirst = 0;  // vec: row -> index of its oldest instance

static void RebuildRows(void)
{
  VecTrunc(rowFirst, 0);
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    Effect *e = ActiveEffectAt(i);
    bool dup = false;
    for (u32 r = 0; r < VecCount(rowFirst); r++) {
      if (ActiveEffectAt(rowFirst[r])->def == e->def) dup = true;
    }
    if (!dup) VecPush(rowFirst, i);
  }
}

static u32 NumRows(void) { return VecCount(rowFirst); }

static Effect *RowEffect(u32 r)
{
  Assert(r < VecCount(rowFirst));
  return ActiveEffectAt(rowFirst[r]);
}

static u32 RowCount(u32 r)  // instances collapsed into the row
{
  Card *def = RowEffect(r)->def;
  u32 count = 0;
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    if (ActiveEffectAt(i)->def == def) count++;
  }
  return count;
}

// a collapsed row shows the bare definition name; a lone instance keeps
// its own label ("Bless (Alia)")
static char *RowLabel(u32 r)
{
  Effect *e = RowEffect(r);
  return RowCount(r) > 1 ? GetString(e->def->id) : e->label;
}

// each row: the label leading, the def's widget row (durations, state)
// filling the rest, bound to the row's oldest instance
static void EffectsListDraw(View *view)
{
  FontInfo info;
  GetFontInfo(&info);
  for (u32 r = 0; r < NumRows(); r++) {
    Effect *effect = RowEffect(r);
    Rect row;
    SetRect(&row, sideMargin, topPad + r*rowPitch,
        SCREEN_W - SCROLL_BAR_WIDTH - sideMargin, topPad + (r + 1)*rowPitch);
    if (!RectVisible(&row)) continue;
    SetColor(BLACK);
    MoveTo(row.left, row.top + info.ascent);
    Print(RowLabel(r));
    if (effect->view) {
      void *prev = SetCurrentEntity(effect);  // bindings read instance state
      DrawView(effect->view);
      SetCurrentEntity(prev);
    }
  }
}

static void LayoutList(EffectsPage *page)
{
  RebuildRows();
  i16 rowRight = SCREEN_W - SCROLL_BAR_WIDTH - sideMargin;
  for (u32 r = 0; r < NumRows(); r++) {
    Effect *effect = RowEffect(r);
    if (!effect->view) continue;
    i16 left = sideMargin + (i16)TextWidth(RowLabel(r)) + 8;
    Point proposed;
    proposed.h = rowRight - left;
    proposed.v = LineHeight();
    PlaceView(effect->view, left, topPad + r*rowPitch);
    LayoutView(effect->view, proposed);
  }

  i16 contentHeight = topPad + NumRows()*rowPitch + topPad;
  SetRect(&page->list.bounds, 0, 0, SCREEN_W - SCROLL_BAR_WIDTH, contentHeight);
  page->scroll.contentHeight = contentHeight;
  i16 viewH = page->scroll.asView.bounds.bottom - page->scroll.asView.bounds.top;
  if (page->scroll.offset > contentHeight - viewH) page->scroll.offset = 0;
}

static Rect SelectedRow(EffectsPage *page)
{
  Rect row;
  SetRect(&row, sideMargin, topPad + page->selected*rowPitch,
      SCREEN_W - SCROLL_BAR_WIDTH - sideMargin,
      topPad + (page->selected + 1)*rowPitch);
  return row;
}

// positions the cursor sprite without surfacing it — safe from the
// observer, which may run while the page sits under a modal (visibility
// stays whatever it was; a hidden cursor is re-shown on activation)
static void MoveCursor(EffectsPage *page)
{
  if (page->selected >= NumRows()) {
    HideSprite(page->cursorSprite);
    return;
  }
  Rect r = SelectedRow(page);
  Rect *sb = &page->scroll.asView.bounds;
  OffsetRect(&r, sb->left, sb->top - page->scroll.offset);
  PlaceSprite(page->cursorSprite, r.left - sideMargin, (r.top + r.bottom)/2 - 4);
}

static void PlaceCursor(EffectsPage *page)
{
  MoveCursor(page);
  if (page->selected < NumRows()) ShowSprite(page->cursorSprite);
}

static void MoveSelection(EffectsPage *page, u32 selected)
{
  page->selected = selected;
  Rect r = SelectedRow(page);
  r.top -= topPad;
  r.bottom += topPad;
  ScrollToVisible(&page->scroll, &r);
  PlaceCursor(page);
}

static void EffectsPageDraw(View *view)
{
  EffectsPage *page = (EffectsPage*)view;
  DrawPageShell("Effects");
  DrawView((View*)&page->scroll);
}

static void RefreshEffectsPage(EffectsPage *page)
{
  page->effectsSeen = EffectsVersion();
  LayoutList(page);
  u32 count = NumRows();
  if (page->selected >= count) page->selected = count ? count - 1 : 0;
  RedrawPage();
  PlaceCursor(page);
}

/*
[A] on a row: Use (when the definition declares onuse — the correction
affordance), then removal. A lone instance gets "Remove Effect"; a
collapsed row lists each instance by its label ("Incapacitated
(Petrified)"), so inspection and exact removal are the same menu.
*/
static void RunRowMenu(u32 row)
{
  Effect *first = RowEffect(row);
  Card *def = first->def;

  u32 *idx = Alloc(NumActiveEffects() * sizeof(u32));
  u32 n = 0;
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    if (ActiveEffectAt(i)->def == def) idx[n++] = i;
  }

  bool hasUse = EffectHasUse(def);
  bool hasEdit = EffectHasEdit(def);
  MenuItem *items = Alloc((n + 2) * sizeof(MenuItem));
  for (u32 i = 0; i < n + 2; i++) {
    items[i].label = nil; items[i].handler = nil;
    items[i].detail = nil; items[i].disabled = false;
  }
  u32 num = 0;
  if (hasUse) items[num++].label = "Use";
  if (hasEdit) items[num++].label = "Edit";
  for (u32 k = 0; k < n; k++) {
    items[num++].label = n == 1 ? "Remove Effect" : ActiveEffectAt(idx[k])->label;
  }

  Menu menu;
  InitMenu(&menu, items, num);
  i32 choice = RunMenu(&menu);
  Free(items);
  if (choice >= 0) {
    u32 lead = 0;
    bool ran = false;
    if (hasUse && choice == (i32)lead) { RunEffectUse(first); ran = true; }
    if (hasUse) lead++;
    if (!ran && hasEdit && choice == (i32)lead) { RunEffectEdit(first); ran = true; }
    if (hasEdit) lead++;
    if (!ran) RemoveEffectAt(idx[choice - (i32)lead]);
  }
  Free(idx);
}

static bool EffectsPageInput(View *view, u16 input)
{
  EffectsPage *page = (EffectsPage*)view;
  u32 count = NumRows();
  if (count == 0) return false;

  u32 sel = page->selected;

  // autokey stops at the ends; wrapping around takes a fresh press
  if (KeyFired(BTN_UP)) {
    if (sel > 0) MoveSelection(page, sel - 1);
    else if (KeyPressed(BTN_UP)) MoveSelection(page, count - 1);
  }
  if (KeyFired(BTN_DOWN)) {
    if (sel + 1 < count) MoveSelection(page, sel + 1);
    else if (KeyPressed(BTN_DOWN)) MoveSelection(page, 0);
  }
  if (KeyPressed(BTN_A)) {
    RunRowMenu(page->selected);
    RefreshEffectsPage(page);
  }
  if (KeyPressed(BTN_SELECT)) {
    RunEffectDetail(RowEffect(page->selected));
  }
  return false;
}

/*
Existence changes push through this observer, so the page stays current no
matter where the change happened — a cast, the action menu, or a hook
firing under an open dialog (Concentration dropping mid-roll repaints
beneath the dialog). The cursor isn't touched here: the page may be under a
modal, and its activation re-places the cursor on return.
*/
static void EffectsChanged(void)
{
  EffectsPage *page = effectsPage;
  if (!page || !PageIsCurrent(&page->asView)) return;
  page->effectsSeen = EffectsVersion();
  LayoutList(page);
  u32 count = NumRows();
  if (page->selected >= count) page->selected = count ? count - 1 : 0;
  InvalRect(&page->scroll.asView.bounds);
  MoveCursor(page);  // covers removals with no reactivation to follow
}

// the page's action menu extra: adds any defined effect manually — mostly
// conditions the DM hands out. The generic "Spell" tracker is skipped;
// casts instance it themselves.
static Card **addEffectDefs;  // the open menu's rows, for [Select]

static void AddEffectSelect(Menu *menu, i32 index)
{
  RunEffectDefDetail(addEffectDefs[index]);
}

static char *effectCategories[] = { "Conditions", "Other" };

// lists one category's effects; true = one was picked (close the browse)
static bool AddEffectFromCategory(char *category)
{
  u32 want = HashStr(category);
  // sized to the whole kind — the menu scrolls, so no cap
  Card **defs = Alloc(NumCardsOfType('E') * sizeof(Card*));
  MenuItem *items = Alloc(NumCardsOfType('E') * sizeof(MenuItem));
  addEffectDefs = defs;
  u32 count = 0;
  for (u32 i = 0; i < NumCardsOfType('E'); i++) {
    Card *def = CardOfTypeAt('E', i);
    // manual adds are standalone effects (conditions, mostly): a spell's
    // embedded companion arrives via its cast, the generic tracker via the
    // flow, and Concentration is app-installed — none are offered here
    if (CardCompanion(def)) continue;
    if (def->id == HashStr("Spell")) continue;
    if (def->id == HashStr("Concentration")) continue;
    if (CardStringHash(def, HashStr("category")) != want) continue;
    defs[count] = def;
    items[count].label = GetString(def->id);
    items[count].handler = nil;
    items[count].detail = nil;
    items[count].disabled = false;
    count++;
  }
  Menu menu;
  InitMenuTitled(&menu, category, items, count);
  menu.onSelect = AddEffectSelect;
  i32 choice = RunMenu(&menu);
  Free(items);
  if (choice < 0) { Free(defs); addEffectDefs = 0; return false; }

  // an already-active pick opens the existing row's menu instead of
  // silently no-op'ing — landing on Use and Remove, which is how a
  // DM-announced Exhaustion level gets recorded (design.md "Effects")
  if (ActiveEffectNamed(defs[choice]->id, 0)) {
    RebuildRows();  // the row index may be stale under the open menu
    for (u32 r = 0; r < NumRows(); r++) {
      if (RowEffect(r)->def == defs[choice]) {
        RunRowMenu(r);
        break;
      }
    }
  } else {
    AddEffect(defs[choice]->id, 0);
  }
  Free(defs);
  addEffectDefs = 0;
  return true;
}

static void AddEffectAction(void)
{
  MenuItem items[ArrayCount(effectCategories)] = {0};
  for (u32 i = 0; i < ArrayCount(effectCategories); i++) {
    items[i].label = effectCategories[i];
  }
  Menu menu;
  InitMenu(&menu, items, ArrayCount(effectCategories));
  // [B] in a category's list returns here; picking an effect closes both
  for (;;) {
    i32 cat = RunMenu(&menu);
    if (cat < 0) return;
    if (AddEffectFromCategory(effectCategories[cat])) return;
  }
}

static void EffectsPageActivate(View *view, bool active)
{
  EffectsPage *page = (EffectsPage*)view;

  if (!active) {
    HideSprite(page->cursorSprite);
    return;
  }

  // effects change from anywhere (casts, hooks, the action menu)
  if (page->effectsSeen != EffectsVersion()) {
    page->effectsSeen = EffectsVersion();
    LayoutList(page);
    u32 count = NumRows();
    if (page->selected >= count) page->selected = count ? count - 1 : 0;
    RedrawPage();
  }
  PlaceCursor(page);
}

void InitEffectsPage(EffectsPage *page)
{
  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  effectsPage = page;
  InitView(&page->asView, &bounds, EffectsPageDraw, EffectsPageInput,
      EffectsPageActivate, nil);
  page->selected = 0;
  page->effectsSeen = EffectsVersion();
  page->cursorSprite = NewSprite(&cursorDef);
  ObserveEffects(EffectsChanged);
  SetPageAction(&page->asView, "Add Effect", AddEffectAction);

  Rect listBounds = {0, 0, SCREEN_W - SCROLL_BAR_WIDTH, 0};
  InitView(&page->list, &listBounds, EffectsListDraw, nil, nil, nil);

  Rect scrollBounds = {0, LineHeight() + 2, SCREEN_W, SCREEN_H};
  InitScrollView(&page->scroll, &scrollBounds, &page->list, 0);
  LayoutList(page);
}

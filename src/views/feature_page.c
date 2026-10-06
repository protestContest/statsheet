#include "kit.h"
#include "sprite.h"
#include "calc.h"
#include "feature.h"
#include "hooks.h"
#include "stats.h"
#include "ui.h"
#include "views.h"

#define cursorTile  512
#define sideMargin  10
#define topPad      4

#define rowPitch (LineHeight() + 2)

/*
The features page: one row per granted feature in a scroll view, laid out on
activation (the granted list is dynamic). Rows are in the scroll view's
content coordinates. The cursor selects a row, wrapping at the ends; [A]
runs the feature's activate expression. Widgets are read-only, so the page
repaints after an activation to reflect whatever stats it changed.
*/

static SpriteDef cursorDef = { SpriteSize8x8, 0, 0, 1, {cursorTile} };

static FeaturePage *featurePage = 0;  // the single instance, for observers

// Observers invalidate a row's on-screen rect; rows are in content
// coordinates, so translate and clip to the scroll view.
void InvalFeatureRow(View *row)
{
  FeaturePage *page = featurePage;
  if (!page) return;
  Rect r = row->bounds;
  if (r.right <= r.left || r.bottom <= r.top) return;  // not laid out yet
  Rect *sb = &page->scroll.asView.bounds;
  OffsetRect(&r, sb->left, sb->top - page->scroll.offset);
  if (r.bottom <= sb->top || r.top >= sb->bottom) return;
  r.top = Max(r.top, sb->top);
  r.bottom = Min(r.bottom, sb->bottom);
  InvalRect(&r);
}

// the display order: descending viewpriority (a generic int attr,
// default 0), ties keeping grant order — a stable insertion sort
static void RebuildRows(FeaturePage *page)
{
  static u32 hViewPriority = 0;
  if (!hViewPriority) hViewPriority = HashStr("viewpriority");

  FreeVec(page->rows);
  page->rows = 0;
  Feature **feats = GrantedFeatures();
  for (u32 i = 0; i < VecCount(feats); i++) {
    VecPush(page->rows, feats[i]);
  }
  for (u32 i = 1; i < VecCount(page->rows); i++) {
    Feature *key = page->rows[i];
    i32 pri = CardInt(key->def, hViewPriority, 0);
    u32 j = i;
    while (j > 0 && CardInt(page->rows[j-1]->def, hViewPriority, 0) < pri) {
      page->rows[j] = page->rows[j-1];
      j--;
    }
    page->rows[j] = key;
  }
}

static void LayoutRows(FeaturePage *page)
{
  RebuildRows(page);
  Feature **feats = page->rows;
  u32 count = VecCount(feats);
  for (u32 i = 0; i < count; i++) {
    View *row = feats[i]->view;
    Point proposed;
    proposed.h = SCREEN_W - SCROLL_BAR_WIDTH - 2*sideMargin;
    proposed.v = LineHeight();
    PlaceView(row, sideMargin, topPad + i*rowPitch);
    LayoutView(row, proposed);
  }

  i16 contentHeight = topPad + count*rowPitch + topPad;  // padded both ends
  SetRect(&page->list.bounds, 0, 0, SCREEN_W - SCROLL_BAR_WIDTH, contentHeight);
  page->scroll.contentHeight = contentHeight;
  // fewer rows: don't leave the view scrolled past the end
  i16 viewH = page->scroll.asView.bounds.bottom - page->scroll.asView.bounds.top;
  i16 maxOffset = contentHeight > viewH ? contentHeight - viewH : 0;
  if (page->scroll.offset > maxOffset) page->scroll.offset = maxOffset;
  page->featuresSeen = FeaturesVersion();
}

// a feature's state changed and its row was rebuilt (^SetState). A state
// write never adds, removes, or reorders rows and never changes a row's
// fixed size — so only the one rebuilt row needs laying out in place and
// repainting, not the whole page. Its index is stable (viewpriority order
// doesn't depend on state), so place the new view at that row's slot.
void RefreshFeatureRow(void *feat)
{
  FeaturePage *page = featurePage;
  if (!page || !PageIsCurrent(&page->asView)) return;
  for (u32 i = 0; i < VecCount(page->rows); i++) {
    if (page->rows[i] != feat) continue;
    View *row = ((Feature*)feat)->view;
    // Point is {v, h}: name the fields — a positional init here once put
    // the row's width in .v and laid the row ~10px wide (spacers to 0)
    Point proposed = { .v = LineHeight(),
                       .h = (i16)(SCREEN_W - SCROLL_BAR_WIDTH - 2*sideMargin) };
    PlaceView(row, sideMargin, topPad + (i16)i*rowPitch);
    LayoutView(row, proposed);
    InvalFeatureRow(row);
    return;
  }
  // not in the current row set (a just-granted feature not yet in rows):
  // fall back to a full relayout
  LayoutRows(page);
  RedrawPage();
}

// Sprites position in screen coordinates, so translate out of content space.
static void PlaceCursor(FeaturePage *page)
{
  Feature **feats = page->rows;
  if (page->selected >= VecCount(feats)) {
    HideSprite(page->cursorSprite);
    return;
  }
  Rect r = feats[page->selected]->view->bounds;
  Rect *sb = &page->scroll.asView.bounds;
  OffsetRect(&r, sb->left, sb->top - page->scroll.offset);
  PlaceSprite(page->cursorSprite, r.left - sideMargin, (r.top + r.bottom)/2 - 4);
  ShowSprite(page->cursorSprite);
}

// scrolls the selected row into view with a little context beyond it: the
// rect is inflated by the content padding, so the edge rows reveal their
// padding and interior rows pull the neighbor's edge into view
static void ScrollSelectionVisible(FeaturePage *page)
{
  Rect r = page->rows[page->selected]->view->bounds;
  r.top -= topPad;
  r.bottom += topPad;
  ScrollToVisible(&page->scroll, &r);
}

static void MoveSelection(FeaturePage *page, u32 selected)
{
  page->selected = selected;
  ScrollSelectionVisible(page);
  PlaceCursor(page);
}

/*
Left/Right page the VIEW, not the cursor: the scroll jumps by a window
and the cursor lands on the first row fully inside it (rows vary in
height here, so the search walks the laid-out bounds). Pinned at an end,
the press falls back to the extreme row.
*/
static void PageScroll(FeaturePage *page, i32 dir)
{
  u32 count = VecCount(page->rows);
  if (count == 0) return;
  Rect *sb = &page->scroll.asView.bounds;
  i16 viewH = sb->bottom - sb->top;
  i16 old = page->scroll.offset;
  ScrollBy(&page->scroll, (i16)(dir*viewH));
  if (page->scroll.offset == old) {
    MoveSelection(page, dir < 0 ? 0 : count - 1);
    return;
  }
  i16 top = page->scroll.offset;
  i16 bottom = (i16)(top + viewH);
  u32 sel = dir < 0 ? 0 : count - 1;
  for (u32 i = 0; i < count; i++) {
    Rect *r = &page->rows[i]->view->bounds;
    if (r->top >= top && r->bottom <= bottom) {
      sel = i;
      break;
    }
  }
  page->selected = sel;
  PlaceCursor(page);
}

// rows point at granted instances: rebuild them (and clamp the selection)
// whenever anything was granted or revoked since, before they're used
static void SyncRows(FeaturePage *page)
{
  if (page->featuresSeen == FeaturesVersion()) return;
  LayoutRows(page);
  u32 count = VecCount(page->rows);
  if (page->selected >= count) page->selected = count ? count - 1 : 0;
}

static void FeatureListDraw(View *view)
{
  SyncRows(featurePage);
  Feature **feats = featurePage->rows;
  for (u32 i = 0; i < VecCount(feats); i++) {
    if (!RectVisible(&feats[i]->view->bounds)) continue;
    void *prev = SetCurrentEntity(feats[i]);  // bindings read the card's state
    DrawView(feats[i]->view);
    SetCurrentEntity(prev);
  }
}

static void FeaturePageDraw(View *view)
{
  FeaturePage *page = (FeaturePage*)view;
  DrawPageShell("Features");
  DrawView((View*)&page->scroll);
}

static bool FeaturePageInput(View *view, u16 input)
{
  FeaturePage *page = (FeaturePage*)view;
  SyncRows(page);
  u32 count = VecCount(page->rows);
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
  // left/right page the view (see PageScroll)
  if (KeyFired(BTN_LEFT)) PageScroll(page, -1);
  if (KeyFired(BTN_RIGHT)) PageScroll(page, 1);
  if (KeyPressed(BTN_A)) {
    // [A] dispatches between the verb (onuse) and the correction (onedit):
    // the sole declared one runs directly, both offer a Use / Edit menu,
    // neither does nothing ([Select] still reads the card). Whatever the
    // activation changes repaints through the dep observers.
    Feature *feat = page->rows[page->selected];
    bool hasUse = FeatureHasUse(feat->def), hasEdit = FeatureHasEdit(feat->def);
    if (hasUse && hasEdit) {
      MenuItem items[2] = {0};
      items[0].label = "Use";
      items[1].label = "Edit";
      Menu menu;
      InitMenu(&menu, items, 2);
      i32 choice = RunMenu(&menu);
      if (choice == 0) UseFeature(feat);
      else if (choice == 1) EditFeature(feat);
    } else if (hasUse) {
      UseFeature(feat);
    } else if (hasEdit) {
      EditFeature(feat);
    }
  }
  SyncRows(page);  // the activation may have granted or revoked
  if (KeyPressed(BTN_SELECT) && page->selected < VecCount(page->rows)) {
    RunFeatureDefDetail(page->rows[page->selected]->def);
  }
  return false;
}

/*
Feature rows observe their stats while the page is shown. Scanning the
granted list on each show also picks up features granted while the page was
hidden. (A feature granted while this page sits under a modal isn't
observed until the next show — revisit when card scanning makes that
possible.)
*/
static void FeaturePageShown(View *view, bool shown)
{
  Feature **feats = GrantedFeatures();
  for (u32 i = 0; i < VecCount(feats); i++) {
    if (shown) ObserveFeature(feats[i]);
    else UnobserveFeature(feats[i]);
  }
}

// the page's action menu extra: grants any defined, ungranted feature —
// manual entry until every feature arrives by card scan
static Card **addFeatureDefs;  // the open menu's rows, for [Select]

static void AddFeatureSelect(Menu *menu, i32 index)
{
  RunFeatureDefDetail(addFeatureDefs[index]);
}

static char *featureCategories[] = {
  "Species", "Backgrounds", "Origin Feats", "General Feats",
  "Fighting Styles", "Epic Boons", "Wizard",
};

// ungranted features in a category; uncategorized defs (the engine-managed
// ones) are offered under no category at all
static u32 AvailableFeatures(u32 category)
{
  u32 count = 0;
  for (u32 i = 0; i < NumCardsOfType('F'); i++) {
    Card *feat = CardOfTypeAt('F', i);
    if (CardStringHash(feat, HashStr("category")) != category) continue;
    if (FeatureGranted(feat)) continue;
    count++;
  }
  return count;
}

// lists one category's ungranted features; true = one was granted
static bool AddFeatureFromCategory(char *category)
{
  u32 want = HashStr(category);
  // sized to the whole kind — the menu scrolls, so no cap
  Card **defs = Alloc(NumCardsOfType('F') * sizeof(Card*));
  MenuItem *items = Alloc(NumCardsOfType('F') * sizeof(MenuItem));
  addFeatureDefs = defs;
  u32 count = 0;
  for (u32 i = 0; i < NumCardsOfType('F'); i++) {
    Card *feat = CardOfTypeAt('F', i);
    if (CardStringHash(feat, HashStr("category")) != want) continue;
    if (FeatureGranted(feat)) continue;
    defs[count] = feat;
    items[count].label = GetString(feat->id);
    items[count].handler = nil;
    items[count].detail = nil;
    items[count].disabled = false;
    count++;
  }
  Menu menu;
  InitMenuTitled(&menu, category, items, count);
  menu.onSelect = AddFeatureSelect;
  i32 choice = RunMenu(&menu);
  Free(items);
  bool granted = choice >= 0;
  if (granted) {
    GrantFeature(defs[choice]);
    // grants normally happen before the page shows; this one is live, so
    // pick up the new row's stat observation the show pass would have done
    if (featurePage && PageIsCurrent(&featurePage->asView)) {
      Feature **g = GrantedFeatures();
      for (u32 i = 0; i < VecCount(g); i++) {
        if (g[i]->def == defs[choice]) { ObserveFeature(g[i]); break; }
      }
    }
  }
  Free(defs);
  addFeatureDefs = 0;
  return granted;
}

static void AddFeatureAction(void)
{
  MenuItem items[ArrayCount(featureCategories)] = {0};
  u32 total = 0;
  for (u32 i = 0; i < ArrayCount(featureCategories); i++) {
    u32 avail = AvailableFeatures(HashStr(featureCategories[i]));
    items[i].label = featureCategories[i];
    items[i].disabled = avail == 0;  // fully granted: browsable, dim
    total += avail;
  }
  if (total == 0) {
    Alert("All features granted");
    return;
  }
  Menu menu;
  InitMenu(&menu, items, ArrayCount(featureCategories));
  // [B] in a category's list returns here; granting closes both
  for (;;) {
    i32 cat = RunMenu(&menu);
    if (cat < 0) return;
    if (AddFeatureFromCategory(featureCategories[cat])) return;
  }
}

/*
title category current -- pick/0

^ChooseFeat (design.md "The Feat slot"): the PURE feat picker — a menu
over feat DEFINITIONS whose `featoffers:` predicate passes. `category` is
a category-name hash filter (0 = every feat category — the four below);
`current` (a name hash, 0 = none) preselects the standing pick. A held
feat lists DISABLED unless it is `repeatable:` or the current pick. [Select]
reads the card. Returns the picked def's name hash, 0 on cancel — the
caller applies (^RevokeGrants the old, grant the new versioned).
*/
static const char *kFeatCategories[] = {
  "General Feats", "Origin Feats", "Fighting Styles", "Epic Boons",
};

static bool IsFeatCategory(u32 cat)
{
  for (u32 i = 0; i < ArrayCount(kFeatCategories); i++) {
    if (HashStr((char*)kFeatCategories[i]) == cat) return true;
  }
  return false;
}

// evaluate a feat def's `featoffers:` predicate over the INERT definition:
// a bare stats-only context, no current entity (the predicate reads Level
// and ability scores only). Absent predicate = qualified.
static bool FeatQualifies(Card *def)
{
  char *pred = CardCode(def, HashStr("featoffers"));
  if (!pred) return true;
  CalcState st;
  InitCalcState(&st);
  st.pc = (u8*)pred;
  Eval(&st);
  Assert(st.auxTop == 0);
  bool ok = st.top >= 1 && st.stack[st.top - 1] != 0;
  st.top = 0;
  FreeContext(&st);
  return ok;
}

static Card **chooseFeatDefs;  // the open picker's rows, for [Select]

static void ChooseFeatSelect(Menu *menu, i32 index)
{
  RunFeatureDefDetail(chooseFeatDefs[index]);
}

void TrapChooseFeat(CalcState *state)
{
  Assert(state->top >= 3);
  u32 current = (u32)state->stack[--state->top];
  u32 category = (u32)state->stack[--state->top];
  u32 title = (u32)state->stack[--state->top];

  u32 hCategory = HashStr("category");
  u32 hRepeatable = HashStr("repeatable");
  // sized to the whole kind — the menu scrolls, so no cap
  Card **defs = Alloc(NumCardsOfType('F') * sizeof(Card*));
  MenuItem *items = Alloc(NumCardsOfType('F') * sizeof(MenuItem));
  chooseFeatDefs = defs;
  u32 count = 0, selected = 0;
  for (u32 i = 0; i < NumCardsOfType('F'); i++) {
    Card *def = CardOfTypeAt('F', i);
    u32 cat = CardStringHash(def, hCategory);
    if (category ? cat != category : !IsFeatCategory(cat)) continue;
    if (!FeatQualifies(def)) continue;
    bool held = FeatureGranted(def);
    bool repeatable = CardInt(def, hRepeatable, 0) != 0;
    bool isCurrent = def->id == current;
    defs[count] = def;
    items[count].label = GetString(def->id);
    items[count].handler = nil;
    items[count].detail = nil;
    items[count].disabled = held && !repeatable && !isCurrent;
    items[count].leaf = false;
    if (isCurrent) selected = count;
    count++;
  }

  u32 pick = 0;
  if (count > 0) {
    Menu menu;
    InitMenuTitled(&menu, GetString(title), items, count);
    menu.onSelect = ChooseFeatSelect;
    menu.selected = selected;
    i32 choice = RunMenu(&menu);
    if (choice >= 0) pick = defs[choice]->id;
  }
  Free(items);
  Free(defs);
  chooseFeatDefs = 0;
  state->stack[state->top++] = pick;
}

static void FeaturePageActivate(View *view, bool active)
{
  FeaturePage *page = (FeaturePage*)view;

  if (!active) {
    HideSprite(page->cursorSprite);
    return;
  }

  // the granted list is dynamic: lay it out fresh each activation
  LayoutRows(page);
  u32 count = VecCount(page->rows);
  if (page->selected >= count) page->selected = count ? count - 1 : 0;
  if (count > 0) ScrollSelectionVisible(page);
  PlaceCursor(page);
}

// the inline widget toggler ------------------------------------------------

/*
<flags> ^ToggleFlags: activation-time selection over the activated feature
row's Spent widgets (Portent spending a foretold roll on another creature's
turn). The row cursor moves between the widgets with [Left]/[Right], [A]
toggles the paired state slot — the row repaints directly — and [B] ends,
returning the cursor to the row. flags is a list of the feature's state
slot names, paired with the row's Spent widgets in order.
*/

#define maxToggles 8

typedef struct {
  View asView;
  Feature *feat;
  View *widgets[maxToggles];
  u32 flags[maxToggles];  // state slot name hashes
  i16 num;
  i16 sel;
} TogglePicker;

static void PlaceToggleCursor(TogglePicker *tp)
{
  FeaturePage *page = featurePage;
  Rect r = tp->widgets[tp->sel]->bounds;
  Rect *sb = &page->scroll.asView.bounds;
  OffsetRect(&r, sb->left, sb->top - page->scroll.offset);
  PlaceSprite(page->cursorSprite, r.left - 2, (r.top + r.bottom)/2 - 4);
}

static void ToggleDraw(View *view) {}

static bool ToggleInput(View *view, u16 input)
{
  TogglePicker *tp = (TogglePicker*)view;

  if (KeyFired(BTN_LEFT) && tp->sel > 0) {
    tp->sel--;
    PlaceToggleCursor(tp);
  }
  if (KeyFired(BTN_RIGHT) && tp->sel < tp->num - 1) {
    tp->sel++;
    PlaceToggleCursor(tp);
  }
  if (KeyPressed(BTN_A)) {
    i32 *slot = FeatureStateSlot(tp->feat, tp->flags[tp->sel]);
    Assert(slot);
    *slot = *slot ? 0 : 1;
    InvalFeatureRow(tp->feat->view);
  }
  if (KeyPressed(BTN_B)) return true;
  return false;
}

static void ToggleActivate(View *view, bool active)
{
  TogglePicker *tp = (TogglePicker*)view;
  if (active) {
    // Run deactivated the page below, which hid the shared cursor sprite
    PlaceToggleCursor(tp);
    ShowSprite(featurePage->cursorSprite);
  }
  // on deactivate the page reactivates and reclaims the cursor itself
}

void TrapToggleFlags(CalcState *state)
{
  Assert(state->top >= 1);
  i32 *flags = GetList(state, state->stack[--state->top]);

  FeaturePage *page = featurePage;
  if (!page || page->selected >= VecCount(page->rows)) return;
  Feature *feat = page->rows[page->selected];
  HStack *row = (HStack*)feat->view;

  TogglePicker tp;
  tp.feat = feat;
  tp.num = 0;
  u32 next = 0;
  for (u32 i = 0; i < VecCount(row->children) && tp.num < maxToggles; i++) {
    if (!IsSpentView(row->children[i])) continue;
    if (next >= VecCount(flags)) break;
    tp.widgets[tp.num] = row->children[i];
    tp.flags[tp.num] = (u32)flags[next++];
    tp.num++;
  }
  if (tp.num == 0) return;

  Rect bounds = {0, 0, 0, 0};  // input and cursor only; widgets draw themselves
  InitView(&tp.asView, &bounds, ToggleDraw, ToggleInput, ToggleActivate, nil);
  tp.sel = 0;
  Run(&tp.asView);
}

void InitFeaturePage(FeaturePage *page)
{
  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  featurePage = page;
  InitView(&page->asView, &bounds, FeaturePageDraw, FeaturePageInput,
      FeaturePageActivate, nil);
  page->asView.shown = FeaturePageShown;
  page->selected = 0;
  page->rows = 0;
  page->cursorSprite = NewSprite(&cursorDef);
  SetPageAction(&page->asView, "Add Feature", AddFeatureAction);

  Rect listBounds = {0, 0, SCREEN_W - SCROLL_BAR_WIDTH, 0};
  InitView(&page->list, &listBounds, FeatureListDraw, nil, nil, nil);

  Rect scrollBounds = {0, LineHeight() + 2, SCREEN_W, SCREEN_H};
  InitScrollView(&page->scroll, &scrollBounds, &page->list, 0);
}

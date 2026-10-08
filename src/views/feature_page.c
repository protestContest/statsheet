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
#define sectionGap  6  // extra space above a section's header, for its line

/*
The features page: one row per granted feature in a scroll view, laid out on
activation (the granted list is dynamic). Rows are in the scroll view's
content coordinates. The cursor selects a row, wrapping at the ends; [A]
runs the feature's activate expression. Widgets are read-only, so the page
repaints after an activation to reflect whatever stats it changed.
*/

static SpriteDef cursorDef = { SpriteSize8x8, 0, 0, 1, {cursorTile} };

static FeaturePage *featurePage = 0;  // the single instance, for observers

// a content-space rect onto the screen, clipped to the scroll view
static void InvalContentRect(FeaturePage *page, Rect r)
{
  if (r.right <= r.left || r.bottom <= r.top) return;  // not laid out yet
  Rect *sb = &page->scroll.asView.bounds;
  OffsetRect(&r, sb->left, sb->top - page->scroll.offset);
  if (r.bottom <= sb->top || r.top >= sb->bottom) return;
  r.top = Max(r.top, sb->top);
  r.bottom = Min(r.bottom, sb->bottom);
  InvalRect(&r);
}

// Observers invalidate a row's on-screen rect: every row that shows its
// view (a pinned feature shows twice)
void InvalFeatureRow(View *row)
{
  FeaturePage *page = featurePage;
  if (!page) return;
  for (u32 i = 0; i < VecCount(page->rows); i++) {
    if (page->rows[i] && page->rows[i]->view == row) InvalContentRect(page, page->rowRects[i]);
  }
}

/*
The display order (model.md "The Features page"): the pinned features (no
label), then each Level, newest first: its header (the Level
instance: [A] reopens its checklist), then the features it brought: rows with
something to do or see (a Use or a widget) first, then passive ones, then
origin cards (class, background, species); ties keep grant order. Features
from no level (added by hand) close the list. A Character section closes the
page: what the Character root grants every character (Heroic Inspiration,
the Light property, the weapon masteries), so core rules don't crowd level 1.
*/

#define characterLabel (-1)  // rowLevels: the Character section's label

static u32 RowRank(Feature *f)
{
  if (IsOriginCard(f->def)) return 2;
  bool widget = CardCode(f->def, HashStr("viewdef")) || HasPools(f->def);  // pools show pips
  return FeatureHasUse(f->def) || widget ? 0 : 1;
}

static void PushRow(FeaturePage *page, Feature *f, i32 level)
{
  VecPush(page->rows, f);
  VecPush(page->rowLevels, level);
}

// a row the cursor stops on: a feature or a level header (not the Character label)
static bool IsStop(FeaturePage *page, u32 i)
{
  return page->rows[i] || page->rowLevels[i] > 0;
}

// the rows in one pass: each feature's rank found once, then bucketed by
// its level (the Character root shows no row)
static void RebuildRows(FeaturePage *page)
{
  FreeVec(page->rows);
  FreeVec(page->rowLevels);
  page->rows = 0;
  page->rowLevels = 0;
  u32 n = NumFeatures();
  Feature **fs = Alloc((n ? n : 1) * sizeof(Feature*));
  u8 *rank = Alloc(n ? n : 1);
  bool *core = Alloc((n ? n : 1) * sizeof(bool));
  i32 top = 0;
  u32 shown = 0;
  for (u32 i = 0; i < n; i++) {
    Feature *f = FeatureAt(i);
    if (IsRulesCard(f->def)) continue;  // a core rule: never displayed
    fs[shown] = f;
    rank[shown] = (u8)RowRank(f);
    core[shown] = FromCharacter(f);
    top = Max(top, f->level);
    shown++;
  }
  n = shown;

  for (u32 i = 0; i < n; i++) {
    if (IsCharacterRoot(fs[i]) || !(fs[i]->flags & INST_PINNED)) continue;
    PushRow(page, fs[i], 0);
  }
  // each level, newest first, under its header
  for (i32 l = top; l >= 0; l--) {
    bool header = false;
    for (u32 r = 0; r < 3; r++) {
      for (u32 i = 0; i < n; i++) {
        if (fs[i]->level != l || rank[i] != r || IsCharacterRoot(fs[i]) || core[i]) continue;
        if (!header && l > 0) PushRow(page, nil, l);
        header = true;
        PushRow(page, fs[i], 0);
      }
    }
  }
  bool header = false;
  for (u32 r = 0; r < 3; r++) {
    for (u32 i = 0; i < n; i++) {
      if (!core[i] || rank[i] != r) continue;
      if (!header) PushRow(page, nil, characterLabel);
      header = true;
      PushRow(page, fs[i], 0);
    }
  }
  Free(fs);
  Free(rank);
  Free(core);
}

// a section's header (a level's, or the Character label) below other rows:
// a dividing line in a wider gap above it
static bool HasDivider(FeaturePage *page, u32 i)
{
  return i > 0 && !page->rows[i];
}

static void LayoutRows(FeaturePage *page)
{
  RebuildRows(page);
  Feature **feats = page->rows;
  u32 count = VecCount(feats);
  FreeVec(page->rowRects);
  page->rowRects = 0;
  i16 y = topPad;
  for (u32 i = 0; i < count; i++) {
    Point proposed;
    proposed.h = SCREEN_W - SCROLL_BAR_WIDTH - 2*sideMargin;
    proposed.v = LineHeight();
    if (HasDivider(page, i)) y += sectionGap;
    Rect rect;
    SetRect(&rect, sideMargin, y, sideMargin + proposed.h, y + LineHeight());
    y += rowPitch;
    VecPush(page->rowRects, rect);
    if (!feats[i]) continue;
    PlaceView(feats[i]->view, rect.left, rect.top);
    LayoutView(feats[i]->view, proposed);
  }

  i16 contentHeight = y + topPad;  // padded both ends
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
  bool found = false;
  for (u32 i = 0; i < VecCount(page->rows); i++) {
    if (page->rows[i] != feat) continue;
    View *row = ((Feature*)feat)->view;
    // Point is {v, h}: name the fields — a positional init here once put
    // the row's width in .v and laid the row ~10px wide (spacers to 0)
    Point proposed = { .v = LineHeight(),
                       .h = (i16)(SCREEN_W - SCROLL_BAR_WIDTH - 2*sideMargin) };
    PlaceView(row, page->rowRects[i].left, page->rowRects[i].top);
    LayoutView(row, proposed);
    InvalContentRect(page, page->rowRects[i]);
    found = true;
  }
  if (found) return;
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
  Rect r = page->rowRects[page->selected];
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
  Rect r = page->rowRects[page->selected];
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
    Rect *r = &page->rowRects[i];
    if (IsStop(page, i) && r->top >= top && r->bottom <= bottom) {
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
  if (count > 1 && !IsStop(page, page->selected)) page->selected++;
}

static void FeatureListDraw(View *view)
{
  SyncRows(featurePage);
  Feature **feats = featurePage->rows;
  for (u32 i = 0; i < VecCount(feats); i++) {
    Rect *r = &featurePage->rowRects[i];
    if (HasDivider(featurePage, i)) {  // centered in the gap above
      i16 y = (i16)(r->top - 1 - sectionGap/2);
      Rect line = { .left = view->bounds.left, .right = view->bounds.right, .top = y, .bottom = y + 1 };
      if (RectVisible(&line)) FillRect(&line, DK_GRAY);
    }
    if (!RectVisible(r)) continue;
    if (!feats[i]) {  // a label: a level's header, or Character (grey)
      FontInfo info;
      GetFontInfo(&info);
      i32 level = featurePage->rowLevels[i];
      SetColor(level > 0 ? BLACK : RGB(90, 90, 90));
      MoveTo(r->left, r->top + info.ascent);
      char text[12] = "Level ";
      if (level > 0) *NumToString(level, text + 6) = 0;
      Print(level > 0 ? text : "Character");
      SetColor(BLACK);
      continue;
    }
    View *row = feats[i]->view;
    if (row->bounds.top != r->top) {  // a pinned feature shows twice: move it here
      Point proposed = { .v = LineHeight(), .h = (i16)(r->right - r->left) };
      PlaceView(row, r->left, r->top);
      LayoutView(row, proposed);
    }
    void *prev = SetCurrentEntity(feats[i]);  // bindings read the card's state
    DrawView(row);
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

  // autokey stops at the ends; wrapping around takes a fresh press. The
  // Character label isn't a stop.
  if (KeyFired(BTN_UP)) {
    if (sel > 0) sel--;
    else if (KeyPressed(BTN_UP)) sel = count - 1;
    if (!IsStop(page, sel)) sel = sel > 0 ? sel - 1 : count - 1;
    if (IsStop(page, sel)) MoveSelection(page, sel);
  }
  if (KeyFired(BTN_DOWN)) {
    if (sel + 1 < count) sel++;
    else if (KeyPressed(BTN_DOWN)) sel = 0;
    if (!IsStop(page, sel)) sel = (sel + 1) % count;
    if (IsStop(page, sel)) MoveSelection(page, sel);
  }
  // left/right page the view (see PageScroll)
  if (KeyFired(BTN_LEFT)) PageScroll(page, -1);
  if (KeyFired(BTN_RIGHT)) PageScroll(page, 1);
  if (KeyPressed(BTN_A) && page->rowLevels[page->selected] > 0) {
    // a level's header reopens its checklist, every choice remembered
    RunLevelChecklist(page->rowLevels[page->selected]);
  } else if (KeyPressed(BTN_A) && page->rows[page->selected]) {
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
  // [Select] reads the card; its [Start] pins or unpins the feature
  if (KeyPressed(BTN_SELECT) && page->selected < VecCount(page->rows) && page->rows[page->selected]) {
    Feature *feat = page->rows[page->selected];
    if (RunFeatureDefDetailButton(feat->def, feat->flags & INST_PINNED ? "Unpin" : "Pin")) {
      feat->flags ^= INST_PINNED;
      LayoutRows(page);
      for (u32 i = 0; i < VecCount(page->rows); i++) {
        if (page->rows[i] == feat) page->selected = i;  // the last: its level's
      }
      ScrollSelectionVisible(page);
      PlaceCursor(page);
      RedrawPage();
    }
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
  for (u32 i = 0; i < NumFeatures(); i++) {
    if (shown) ObserveFeature(FeatureAt(i));
    else UnobserveFeature(FeatureAt(i));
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
  "Species", "Background", "Origin Feats", "General Feats",
  "Fighting Styles", "Epic Boons", "Wizard",
};

static bool FeatQualifies(Card *def);

// a category's features not yet granted (a `policy: many` one always is
// available); uncategorized defs (the engine-managed ones) are offered
// under no category at all
static bool Addable(Card *feat)
{
  return PolicyMany(feat) || !FeatureGranted(feat);
}

static u32 AvailableFeatures(u32 category)
{
  u32 count = 0;
  for (u32 i = 0; i < NumCardsOfType('F'); i++) {
    Card *feat = CardOfTypeAt('F', i);
    if (CardStringHash(feat, HashStr("category")) != category) continue;
    if (!Addable(feat)) continue;
    count++;
  }
  return count;
}

// lists one category's addable features, a feat whose prereq fails dimmed
// (taken anyway after a confirm: the DM's exception); true = one was granted.
// It takes the current level and opens that level's checklist on its rows
static bool AddFeatureFromCategory(char *category)
{
  u32 want = HashStr(category);
  // sized to the whole kind — the menu scrolls, so no cap
  Card **defs = Alloc(NumCardsOfType('F') * sizeof(Card*));
  MenuItem *items = NewMenuItems(NumCardsOfType('F'));
  addFeatureDefs = defs;
  u32 count = 0;
  for (u32 i = 0; i < NumCardsOfType('F'); i++) {
    Card *feat = CardOfTypeAt('F', i);
    if (CardStringHash(feat, HashStr("category")) != want) continue;
    if (!Addable(feat)) continue;
    defs[count] = feat;
    items[count].label = GetString(feat->id);
    items[count].handler = nil;
    items[count].detail = nil;
    items[count].dimmed = !FeatQualifies(feat);
    count++;
  }
  Menu menu;
  InitMenuTitled(&menu, category, items, count);
  menu.onSelect = AddFeatureSelect;
  i32 choice = RunMenu(&menu);
  if (choice >= 0 && items[choice].dimmed
      && !RunConfirm("Prerequisite not met. Take anyway?", "Take", "Cancel")) choice = -1;
  Free(items);
  bool granted = choice >= 0;
  if (granted) {
    Feature *feat = GrantFeatureVersion(defs[choice], CardVariant(defs[choice]));
    // grants normally happen before the page shows; this one is live, so
    // pick up the new row's stat observation the show pass would have done
    // nil: none of the card's levels has come yet, so nothing is granted
    if (!feat) Alert("That feature comes at a higher level: add it then");
    else {
      if (featurePage && PageIsCurrent(&featurePage->asView)) ObserveFeature(feat);
      OpenFeatureSetup(feat);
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
    if (AddFeatureFromCategory(featureCategories[cat])) { SetPendingMenuLeaf(nil); return; }
  }
}

/*
title category current -- pick/0

^ChooseFeat (design.md "The Feat slot"): the PURE feat picker — a menu
over feat DEFINITIONS whose `featoffers:` predicate passes. `category` is
a category-name hash filter (0 = every feat category — the four below);
`current` (a name hash, 0 = none) preselects the standing pick. A held
feat lists DISABLED unless it is `policy: many` or the current pick, and so
does one whose `prereq` fails. [Select]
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
  char *pred = CardCode(def, HashStr("prereq"));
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
  // sized to the whole kind — the menu scrolls, so no cap
  Card **defs = Alloc(NumCardsOfType('F') * sizeof(Card*));
  MenuItem *items = NewMenuItems(NumCardsOfType('F'));
  chooseFeatDefs = defs;
  u32 count = 0, selected = 0;
  for (u32 i = 0; i < NumCardsOfType('F'); i++) {
    Card *def = CardOfTypeAt('F', i);
    u32 cat = CardStringHash(def, hCategory);
    if (category ? cat != category : !IsFeatCategory(cat)) continue;
    // dimmed: a failed prereq, or held and not repeatable (`policy: many`)
    bool held = FeatureGranted(def);
    bool isCurrent = def->id == current;
    defs[count] = def;
    items[count].label = GetString(def->id);
    items[count].handler = nil;
    items[count].detail = nil;
    items[count].disabled = !isCurrent && (!FeatQualifies(def) || (held && !PolicyMany(def)));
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
  if (count > 1 && !IsStop(page, page->selected)) page->selected++;  // past a label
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



void InitFeaturePage(FeaturePage *page)
{
  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  featurePage = page;
  InitView(&page->asView, &bounds, FeaturePageDraw, FeaturePageInput,
      FeaturePageActivate, nil);
  page->asView.shown = FeaturePageShown;
  page->selected = 0;
  page->rows = 0;
  page->rowLevels = 0;
  page->rowRects = 0;
  page->cursorSprite = NewSprite(&cursorDef);
  SetPageAction(&page->asView, "Add Feature", AddFeatureAction);

  Rect listBounds = {0, 0, SCREEN_W - SCROLL_BAR_WIDTH, 0};
  InitView(&page->list, &listBounds, FeatureListDraw, nil, nil, nil);

  Rect scrollBounds = {0, LineHeight() + 2, SCREEN_W, SCREEN_H};
  InitScrollView(&page->scroll, &scrollBounds, &page->list, 0);
}

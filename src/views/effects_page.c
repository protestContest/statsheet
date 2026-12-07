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
The effects page: one row per (name, variant) group, in add order — a
group's instances stack into one row with a count ("Exhaustion x3"), bound
to the oldest instance (model.md "Instances"). The cursor selects a row,
wrapping at the ends; [A] opens the row's menu: Use and Edit (when the def
declares them) and Remove, which removes one instance. Effects are added by
flows (casting a Concentration spell) or manually via the action menu's
"Add Effect".
*/

static SpriteDef cursorDef = { SpriteSize8x8, 0, 0, 1, {cursorTile} };

static EffectsPage *effectsPage = 0;  // the single instance, for the observer

static u32 *rowFirst = 0;  // vec: row -> index of its oldest instance

static bool SameGroup(Effect *a, Effect *b)
{
  return a->def == b->def && a->variant == b->variant;
}

static void RebuildRows(void)
{
  VecTrunc(rowFirst, 0);
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    Effect *e = ActiveEffectAt(i);
    if (e->removing) continue;
    bool dup = false;
    for (u32 r = 0; r < VecCount(rowFirst); r++) {
      if (SameGroup(ActiveEffectAt(rowFirst[r]), e)) dup = true;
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

static u32 RowCount(u32 r)  // instances stacked into the row
{
  Effect *first = RowEffect(r);
  u32 count = 0;
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    Effect *e = ActiveEffectAt(i);
    if (!e->removing && SameGroup(e, first)) count++;
  }
  return count;
}

// "Name (Variant)", with the count when the group has several ("x3")
static char *RowLabel(u32 r)
{
  char *label = InstanceLabel(RowEffect(r));
  u32 count = RowCount(r);
  if (count < 2) return label;
  char buf[112];
  char *e = buf;
  for (char *p = label; *p && e < buf + sizeof(buf) - 14; p++) *e++ = *p;
  *e++ = ' ';
  *e++ = 'x';
  e = NumToString((i32)count, e);
  return GetString(InternString(buf, (u32)(e - buf)));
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

static Rect SelectedRow(EffectsPage *page)
{
  Rect row;
  SetRect(&row, sideMargin, topPad + page->selected*rowPitch,
      SCREEN_W - SCROLL_BAR_WIDTH - sideMargin,
      topPad + (page->selected + 1)*rowPitch);
  return row;
}

// the rows, the selection kept among them and in view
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
  u32 count = NumRows();
  if (page->selected >= count) page->selected = count ? count - 1 : 0;
  Rect row = SelectedRow(page);
  InsetRect(&row, 0, -topPad);
  ScrollSettle(&page->scroll, &row);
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
  if (!NumRows()) DrawEmptyMessage(&page->scroll, "No effects");
}

static void RefreshEffectsPage(EffectsPage *page)
{
  page->effectsSeen = EffectsVersion();
  LayoutList(page);
  RedrawPage();
  PlaceCursor(page);
}

/*
[A] on a row: Use and Edit (when the definition declares them — the
correction affordances) run as the row's oldest instance; Remove removes
the newest instance of the group.
*/
static void RunRowMenu(u32 row)
{
  Effect *first = RowEffect(row);
  Card *def = first->def;
  Effect *newest = first;
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    Effect *e = ActiveEffectAt(i);
    if (!e->removing && SameGroup(e, first)) newest = e;
  }

  bool hasUse = EffectHasUse(def);
  bool hasEdit = EffectHasEdit(def);
  MenuItem items[3] = {0};
  u32 num = 0;
  if (hasUse) items[num++].label = "Trigger";  // it happened (on another creature's turn)
  if (hasEdit) items[num++].label = "Edit";
  items[num++].label = "Remove Effect";

  Menu menu;
  InitMenu(&menu, items, num);
  i32 choice = RunMenu(&menu);
  if (choice < 0) return;
  if (hasUse && choice-- == 0) { RunEffectUse(first); return; }
  if (hasEdit && choice-- == 0) { RunEffectEdit(first); return; }
  RemoveEffectByHand(newest);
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

// the effect categories (card authoring.md §C.1), in menu order
static char *effectCategories[] = {
  "Conditions", "Combat", "Senses", "Spell Effects", "Feature Effects", "Item Effects", "Other",
};

// an effect the player can add by hand: any but the engine's own (a
// companion too: Bane from an enemy, Manacled; card authoring.md §J)
static bool HandAddable(Card *def)
{
  return def->id != HashStr("Spell") && def->id != HashStr("Concentration");
}

// lists one category's effects; true = one was picked (close the browse)
static bool AddEffectFromCategory(char *category)
{
  u32 want = HashStr(category);
  // sized to the whole kind — the menu scrolls, so no cap
  Card **defs = Alloc(NumCardsOfType('E') * sizeof(Card*));
  MenuItem *items = NewMenuItems(NumCardsOfType('E'));
  addEffectDefs = defs;
  u32 count = 0;
  for (u32 i = 0; i < NumCardsOfType('E'); i++) {
    Card *def = CardOfTypeAt('E', i);
    // the generic Spell tracker arrives via the flow and Concentration is
    // app-installed; every other effect is offered
    if (!HandAddable(def)) continue;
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

  // a card with variants asks which one (Cover: Half or Three-Quarters)
  Card *def = defs[choice];
  u32 variant = CardVariant(def);
  u32 numVariants;
  i32 *variants = CardList(def, HashStr("variants"), &numVariants);
  if (variants && !variant) {
    MenuItem *vitems = NewMenuItems(numVariants);
    for (u32 i = 0; i < numVariants; i++) {
      vitems[i].label = GetString((u32)variants[i]);
      vitems[i].handler = nil;
      vitems[i].detail = nil;
      vitems[i].disabled = false;
    }
    Menu vmenu;
    InitMenuTitled(&vmenu, GetString(def->id), vitems, numVariants);
    i32 pick = RunMenu(&vmenu);
    Free(vitems);
    if (pick < 0) { Free(defs); addEffectDefs = 0; return false; }
    variant = (u32)variants[pick];
  }

  // an already-active unique pick opens the existing row's menu (Use, Edit,
  // Remove); a many one gets another instance (model.md "Conditions and
  // effects")
  bool many = CardInt(def, HashStr("policy"), 0) == 1;
  if (!many && ActiveEffectNamed(def->id, variant)) {
    RebuildRows();  // the row index may be stale under the open menu
    for (u32 r = 0; r < NumRows(); r++) {
      if (RowEffect(r)->def == def && RowEffect(r)->variant == variant) {
        RunRowMenu(r);
        break;
      }
    }
  } else {
    Effect *e = AddEffect(def->id, variant, 0);
    if (e) RunFeatureSetup(e, GetString(def->id));  // its setup rows, if any
  }
  Free(defs);
  addEffectDefs = 0;
  return true;
}

// the categories that have a card to add
static void AddEffectAction(void)
{
  MenuItem items[ArrayCount(effectCategories)] = {0};
  char *shown[ArrayCount(effectCategories)];
  u32 n = 0;
  for (u32 i = 0; i < ArrayCount(effectCategories); i++) {
    u32 want = HashStr(effectCategories[i]);
    bool any = false;
    for (u32 k = 0; k < NumCardsOfType('E') && !any; k++) {
      Card *def = CardOfTypeAt('E', k);
      any = HandAddable(def) && CardStringHash(def, HashStr("category")) == want;
    }
    if (!any) continue;
    shown[n] = effectCategories[i];
    items[n++].label = effectCategories[i];
  }
  Menu menu;
  InitMenu(&menu, items, n);
  // [B] in a category's list returns here; picking an effect closes both
  for (;;) {
    i32 cat = RunMenu(&menu);
    if (cat < 0) return;
    if (AddEffectFromCategory(shown[cat])) { SetPendingMenuLeaf(nil); return; }
  }
}

static bool showSoon;

void ShowEffectsPage(void) { showSoon = true; }

void SyncEffectsPage(void)
{
  if (!showSoon) return;
  showSoon = false;
  if (!PageIsCurrent(&effectsPage->asView)) SelectPage((u32)PageIndex(&effectsPage->asView));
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

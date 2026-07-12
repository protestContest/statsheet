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
The effects page: one name row per active effect, in add order. The cursor
selects a row, wrapping at the ends; [A] opens a menu with "Remove Effect".
Effects are added by flows (casting a Concentration spell) or manually via
the action menu's "Add Effect".
*/

static SpriteDef cursorDef = { SpriteSize8x8, 0, 0, 1, {cursorTile} };

static EffectsPage *effectsPage = 0;  // the single instance, for the observer

// each row: the instance's label ("Name" or "Name (Version)") leading, the
// def's widget row (durations, state) filling the rest
static void EffectsListDraw(View *view)
{
  FontInfo info;
  GetFontInfo(&info);
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    Effect *effect = ActiveEffectAt(i);
    Rect row;
    SetRect(&row, sideMargin, topPad + i*rowPitch,
        SCREEN_W - SCROLL_BAR_WIDTH - sideMargin, topPad + (i + 1)*rowPitch);
    if (!RectVisible(&row)) continue;
    SetColor(BLACK);
    MoveTo(row.left, row.top + info.ascent);
    Print(effect->label);
    if (effect->view) {
      void *prev = SetCurrentEntity(effect);  // bindings read instance state
      DrawView(effect->view);
      SetCurrentEntity(prev);
    }
  }
}

static void LayoutList(EffectsPage *page)
{
  i16 rowRight = SCREEN_W - SCROLL_BAR_WIDTH - sideMargin;
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    Effect *effect = ActiveEffectAt(i);
    if (!effect->view) continue;
    i16 left = sideMargin + (i16)TextWidth(effect->label) + 8;
    Point proposed;
    proposed.h = rowRight - left;
    proposed.v = LineHeight();
    PlaceView(effect->view, left, topPad + i*rowPitch);
    LayoutView(effect->view, proposed);
  }

  i16 contentHeight = topPad + NumActiveEffects()*rowPitch + topPad;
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
  if (page->selected >= NumActiveEffects()) {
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
  if (page->selected < NumActiveEffects()) ShowSprite(page->cursorSprite);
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
  u32 count = NumActiveEffects();
  if (page->selected >= count) page->selected = count ? count - 1 : 0;
  RedrawPage();
  PlaceCursor(page);
}

static bool EffectsPageInput(View *view, u16 input)
{
  EffectsPage *page = (EffectsPage*)view;
  u32 count = NumActiveEffects();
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
    MenuItem items[1] = {0};
    items[0].label = "Remove Effect";
    Menu menu;
    InitMenu(&menu, items, 1);
    if (RunMenu(&menu) == 0) RemoveEffectAt(page->selected);
    RefreshEffectsPage(page);
  }
  if (KeyPressed(BTN_SELECT)) {
    RunEffectDetail(ActiveEffectAt(page->selected));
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
  u32 count = NumActiveEffects();
  if (page->selected >= count) page->selected = count ? count - 1 : 0;
  InvalRect(&page->scroll.asView.bounds);
  MoveCursor(page);  // covers removals with no reactivation to follow
}

// the page's action menu extra: adds any defined effect manually — mostly
// conditions the DM hands out. The generic "Spell" tracker is skipped;
// casts instance it themselves.
static EffectDef *addEffectDefs[24];  // the open menu's rows, for [Select]

static void AddEffectSelect(Menu *menu, i32 index)
{
  RunEffectDefDetail(addEffectDefs[index]);
}

static void AddEffectAction(void)
{
  EffectDef **defs = addEffectDefs;
  MenuItem items[24] = {0};
  u32 count = 0;
  for (u32 i = 0; i < NumEffectDefs() && count < ArrayCount(items); i++) {
    EffectDef *def = GetEffectDefAt(i);
    if (CompareStr(def->name, "Spell") == 0) continue;
    defs[count] = def;
    items[count].label = def->name;
    count++;
  }
  Menu menu;
  InitMenu(&menu, items, count);
  menu.onSelect = AddEffectSelect;
  i32 choice = RunMenu(&menu);
  if (choice >= 0) AddEffect(HashStr(defs[choice]->name), 0);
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
    u32 count = NumActiveEffects();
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

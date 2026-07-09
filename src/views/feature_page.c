#include "kit.h"
#include "sprite.h"
#include "feature.h"
#include "views.h"

#define cursorTile  512
#define sideMargin  10
#define rowGap      2
#define topPad      4

#define rowPitch (LineHeight() + 4 + rowGap)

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

static void LayoutRows(FeaturePage *page)
{
  Feature **feats = GrantedFeatures();
  u32 count = VecCount(feats);
  for (u32 i = 0; i < count; i++) {
    View *row = feats[i]->view;
    Point proposed;
    proposed.h = SCREEN_W - SCROLL_BAR_WIDTH - 2*sideMargin;
    proposed.v = LineHeight() + 4;
    PlaceView(row, sideMargin, topPad + i*rowPitch);
    LayoutView(row, proposed);
  }

  i16 contentHeight = topPad + count*rowPitch;
  SetRect(&page->list.bounds, 0, 0, SCREEN_W - SCROLL_BAR_WIDTH, contentHeight);
  page->scroll.contentHeight = contentHeight;
}

// Sprites position in screen coordinates, so translate out of content space.
static void PlaceCursor(FeaturePage *page)
{
  Feature **feats = GrantedFeatures();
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

static void MoveSelection(FeaturePage *page, u32 selected)
{
  page->selected = selected;
  ScrollToVisible(&page->scroll, &GrantedFeatures()[selected]->view->bounds);
  PlaceCursor(page);
}

static void FeatureListDraw(View *view)
{
  Feature **feats = GrantedFeatures();
  for (u32 i = 0; i < VecCount(feats); i++) {
    if (RectVisible(&feats[i]->view->bounds)) DrawView(feats[i]->view);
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
  u32 count = VecCount(GrantedFeatures());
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
    // whatever the activation changes repaints through the dep observers
    ActivateFeature(GrantedFeatures()[page->selected]);
  }
  return false;
}

static bool observed = false;

/*
Observation follows shown/hidden, like the stat page. Scanning the granted
list on each show also picks up features granted while the page was hidden.
(A feature granted while this page sits under a modal isn't observed until
the next show — revisit when card scanning makes that possible.)
*/
static void ObserveFeatures(bool on)
{
  Feature **feats = GrantedFeatures();
  for (u32 i = 0; i < VecCount(feats); i++) {
    if (on) ObserveFeature(feats[i]);
    else UnobserveFeature(feats[i]);
  }
}

static void FeaturePageActivate(View *view, bool active)
{
  FeaturePage *page = (FeaturePage*)view;

  bool shown = PageIsCurrent(view);
  if (shown && !observed) { ObserveFeatures(true); observed = true; }
  if (!shown && observed) { ObserveFeatures(false); observed = false; }

  if (!active) {
    HideSprite(page->cursorSprite);
    return;
  }

  // the granted list is dynamic: lay it out fresh each activation
  LayoutRows(page);
  u32 count = VecCount(GrantedFeatures());
  if (page->selected >= count) page->selected = count ? count - 1 : 0;
  if (count > 0) {
    ScrollToVisible(&page->scroll, &GrantedFeatures()[page->selected]->view->bounds);
  }
  PlaceCursor(page);
}

void InitFeaturePage(FeaturePage *page)
{
  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  featurePage = page;
  InitView(&page->asView, &bounds, FeaturePageDraw, FeaturePageInput,
      FeaturePageActivate, nil);
  page->selected = 0;
  page->cursorSprite = NewSprite(&cursorDef);

  Rect listBounds = {0, 0, SCREEN_W - SCROLL_BAR_WIDTH, 0};
  InitView(&page->list, &listBounds, FeatureListDraw, nil, nil, nil);

  Rect scrollBounds = {0, LineHeight() + 2, SCREEN_W, SCREEN_H};
  InitScrollView(&page->scroll, &scrollBounds, &page->list, 0);
}

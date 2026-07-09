#include "kit.h"
#include "sprite.h"
#include "feature.h"
#include "views.h"

#define cursorTile  512
#define sideMargin  10
#define rowGap      4

#define rowPitch (LineHeight() + 4 + rowGap)

/*
The features page: one row per granted feature, laid out on activation (the
granted list is dynamic). The cursor selects a row; [A] runs the feature's
activate expression. Widgets are read-only, so the page repaints after an
activation to reflect whatever stats it changed.
*/

static SpriteDef cursorDef = { SpriteSize8x8, 0, 0, 1, {cursorTile} };

static i16 ContentTop(void) { return LineHeight() + 2 + 6; }

static void LayoutRows(FeaturePage *page)
{
  Feature **feats = GrantedFeatures();
  for (u32 i = 0; i < VecCount(feats); i++) {
    View *row = feats[i]->view;
    Point proposed;
    proposed.h = SCREEN_W - 2*sideMargin;
    proposed.v = LineHeight() + 4;
    PlaceView(row, sideMargin, ContentTop() + i*rowPitch);
    LayoutView(row, proposed);
  }
}

static void PlaceCursor(FeaturePage *page)
{
  Feature **feats = GrantedFeatures();
  if (page->selected >= VecCount(feats)) {
    HideSprite(page->cursorSprite);
    return;
  }
  Rect *r = &feats[page->selected]->view->bounds;
  PlaceSprite(page->cursorSprite, r->left - sideMargin,
      (r->top + r->bottom)/2 - 4);
  ShowSprite(page->cursorSprite);
}

static void FeaturePageDraw(View *view)
{
  DrawPageShell("Features");

  Feature **feats = GrantedFeatures();
  for (u32 i = 0; i < VecCount(feats); i++) {
    if (RectVisible(&feats[i]->view->bounds)) DrawView(feats[i]->view);
  }
}

static bool FeaturePageInput(View *view, u16 input)
{
  FeaturePage *page = (FeaturePage*)view;
  u32 count = VecCount(GrantedFeatures());
  if (count == 0) return false;

  if (KeyFired(BTN_UP) && page->selected > 0) {
    page->selected--;
    PlaceCursor(page);
  }
  if (KeyFired(BTN_DOWN) && page->selected < count - 1) {
    page->selected++;
    PlaceCursor(page);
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
  PlaceCursor(page);
}

void InitFeaturePage(FeaturePage *page)
{
  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  InitView(&page->asView, &bounds, FeaturePageDraw, FeaturePageInput,
      FeaturePageActivate, nil);
  page->selected = 0;
  page->cursorSprite = NewSprite(&cursorDef);
}

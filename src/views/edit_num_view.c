#include "kit.h"
#include "sprite.h"
#include "views.h"

#define arrowTile 512

static SpriteDef arrowDef = {
  SpriteSize8x8,
  0,  // static sheet palette bank
  0,  // no animation
  1,
  {arrowTile}
};

// one edit session runs at a time, so all edit num views share one pair of arrows
static u32 leftArrow;
static u32 rightArrow;
static bool arrowsMade = false;

static void DrawEditNumView(View *view)
{
  EditNumView *enView = (EditNumView*)view;
  FontInfo info;
  GetFontInfo(&info);

  EraseRect(&view->bounds);

  char numStr[16] = {0};
  char *cur = numStr;
  i32 value;
  if (enView->editing) {
    value = enView->editValue;
    if (enView->showSign && value >= 0) *cur++ = '+';
  } else {
    value = enView->getDisplayValue(view);
    if (enView->signedDisplay && value >= 0) *cur++ = '+';
  }
  NumToString(value, cur);

  SetColor(BLACK);
  if (enView->editing) {
    FrameRect(&view->bounds);
  }
  MoveTo(view->bounds.right - TextWidth(numStr) - 2, view->bounds.top + info.ascent);
  Print(numStr);
}

static bool EditNumInput(View *view, u16 input)
{
  EditNumView *enView = (EditNumView*)view;

  if (KeyFired(BTN_LEFT)) {
    enView->editValue--;
    DrawEditNumView(view);
  }
  if (KeyFired(BTN_RIGHT)) {
    enView->editValue++;
    DrawEditNumView(view);
  }
  // coarse adjustment for big swings (damage amounts, HP)
  if (KeyFired(BTN_UP)) {
    enView->editValue += 5;
    DrawEditNumView(view);
  }
  if (KeyFired(BTN_DOWN)) {
    enView->editValue -= 5;
    DrawEditNumView(view);
  }
  if (KeyPressed(BTN_A)) {
    enView->setValue(view, enView->editValue);
    return true;
  }
  if (KeyPressed(BTN_B)) {
    return true;
  }
  return false;
}

static void EditNumActivate(View *view, bool active)
{
  EditNumView *enView = (EditNumView*)view;
  enView->editing = active;

  if (!active) {
    if (arrowsMade) {
      HideSprite(leftArrow);
      HideSprite(rightArrow);
    }
    return;
  }

  if (!arrowsMade) {
    leftArrow = NewSprite(&arrowDef);
    rightArrow = NewSprite(&arrowDef);
    FlipSprite(leftArrow, true, false);
    arrowsMade = true;
  }

  enView->editValue = enView->getEditValue(view);

  i16 rowHeight = view->bounds.bottom - view->bounds.top;
  i16 y = view->bounds.top + (rowHeight - 8)/2;  // the arrow centered on the box
  PlaceSprite(leftArrow, view->bounds.left - 6, y);
  PlaceSprite(rightArrow, view->bounds.right - 2, y);
  ShowSprite(leftArrow);
  ShowSprite(rightArrow);
}

/*
Place (or hide) the shared arrows around a view without entering its
modal edit — for hot hosts (the ability picker) that adjust the value in
place and just want the affordance on the selected row.
*/
void ShowNumArrows(EditNumView *view, bool show)
{
  if (!show) {
    if (arrowsMade) {
      HideSprite(leftArrow);
      HideSprite(rightArrow);
    }
    return;
  }
  if (!arrowsMade) {
    leftArrow = NewSprite(&arrowDef);
    rightArrow = NewSprite(&arrowDef);
    FlipSprite(leftArrow, true, false);
    arrowsMade = true;
  }
  i16 rowHeight = view->asView.bounds.bottom - view->asView.bounds.top;
  i16 y = view->asView.bounds.top + (rowHeight - 8)/2;  // the arrow centered on the box
  PlaceSprite(leftArrow, view->asView.bounds.left - 6, y);
  PlaceSprite(rightArrow, view->asView.bounds.right - 2, y);
  ShowSprite(leftArrow);
  ShowSprite(rightArrow);
}

void InitEditNumView(EditNumView *view, Rect *bounds)
{
  InitView((View*)view, bounds, DrawEditNumView, EditNumInput, EditNumActivate, nil);
  view->getDisplayValue = nil;
  view->getEditValue = nil;
  view->setValue = nil;
  view->showSign = false;
  view->signedDisplay = false;
  view->data = nil;
  view->editing = false;
  view->editValue = 0;
}

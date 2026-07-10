#include "kit.h"
#include "sprite.h"
#include "views.h"

/*
A select control: EditNumView's sibling for enumerated values. It carries
(label, value) options; the inactive state shows the current value's label,
and editing shows a frame with horizontal arrows, [Left]/[Right] stepping
through the options. [A] accepts — setValue receives the chosen option's
value — and [B] cancels.
*/

#define arrowTile 512

static SpriteDef arrowDef = { SpriteSize8x8, 0, 0, 1, {arrowTile} };

// one edit session runs at a time, so all select views share one pair
static u32 leftArrow;
static u32 rightArrow;
static bool arrowsMade = false;

static i16 IndexOfValue(SelectView *sv, i32 value)
{
  for (i16 i = 0; i < sv->numOptions; i++) {
    if (sv->options[i].value == value) return i;
  }
  return 0;
}

static void DrawSelectView(View *view)
{
  SelectView *sv = (SelectView*)view;
  FontInfo info;
  GetFontInfo(&info);

  EraseRect(&view->bounds);

  i16 index = sv->editing ? sv->editIndex
      : IndexOfValue(sv, sv->getValue(view));
  char *label = sv->options[index].label;

  SetColor(BLACK);
  if (sv->editing) FrameRect(&view->bounds);
  MoveTo(view->bounds.right - TextWidth(label) - 2, view->bounds.top + info.ascent);
  Print(label);
}

static bool SelectInput(View *view, u16 input)
{
  SelectView *sv = (SelectView*)view;

  if (KeyFired(BTN_LEFT) && sv->editIndex > 0) {
    sv->editIndex--;
    DrawSelectView(view);
  }
  if (KeyFired(BTN_RIGHT) && sv->editIndex < sv->numOptions - 1) {
    sv->editIndex++;
    DrawSelectView(view);
  }
  if (KeyPressed(BTN_A)) {
    sv->setValue(view, sv->options[sv->editIndex].value);
    return true;
  }
  if (KeyPressed(BTN_B)) return true;
  return false;
}

static void SelectActivate(View *view, bool active)
{
  SelectView *sv = (SelectView*)view;
  sv->editing = active;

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

  sv->editIndex = IndexOfValue(sv, sv->getValue(view));

  i16 rowHeight = view->bounds.bottom - view->bounds.top;
  i16 y = view->bounds.top + (rowHeight - 8)/2 + 1;
  PlaceSprite(leftArrow, view->bounds.left - 6, y);
  PlaceSprite(rightArrow, view->bounds.right - 2, y);
  ShowSprite(leftArrow);
  ShowSprite(rightArrow);
}

void InitSelectView(SelectView *view, Rect *bounds,
    const SelectOption *options, i16 numOptions)
{
  InitView((View*)view, bounds, DrawSelectView, SelectInput, SelectActivate, nil);
  view->options = options;
  view->numOptions = numOptions;
  view->getValue = nil;
  view->setValue = nil;
  view->data = nil;
  view->editing = false;
  view->editIndex = 0;
}

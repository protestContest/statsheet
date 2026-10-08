#include "kit.h"
#include "stats.h"
#include "views.h"

static void DrawEditStatView(View *view)
{
  EditStatView *esView = (EditStatView*)view;
  FontInfo info;
  GetFontInfo(&info);

  MoveTo(view->bounds.left, view->bounds.top + info.ascent);
  SetColor(BLACK);
  Print(esView->label);

  DrawView((View*)&esView->numView);
}

static i32 GetEditStatValue(View *view)
{
  EditNumView *enView = (EditNumView*)view;
  Stat *stat = GetStat((char*)enView->data);
  return stat->value + stat->adj;
}

static void SetEditStatValue(View *view, i32 value)
{
  EditNumView *enView = (EditNumView*)view;
  UpdateStat(GetStat((char*)enView->data), value);
}

// edits the total it shows: what differs from the calculated value
// becomes the stat's adjustment (UpdateStat)
EditStatView *NewEditStatView(char *label, char *statName, Rect *bounds)
{
  EditStatView *view = Alloc(sizeof(EditStatView));
  InitView((View*)view, bounds, DrawEditStatView, nil, nil, nil);
  view->label = label;
  view->statName = statName;

  // wide enough for a signed 2-digit value (or unsigned 3-digit: '+' is about
  // a digit wide), plus the frame and text margin
  Rect numBounds = *bounds;
  numBounds.left = numBounds.right - TextWidth("+00") - 4;
  InitEditNumView(&view->numView, &numBounds);
  view->numView.getDisplayValue = GetEditStatValue;
  view->numView.getEditValue = GetEditStatValue;
  view->numView.setValue = SetEditStatValue;
  view->numView.data = statName;
  return view;
}

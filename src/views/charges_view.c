#include "kit.h"
#include "ui.h"
#include "views.h"

/*
A row of pips showing a used count against a total (e.g. spell slots):
filled pips are available, hollow ones spent. The binding quote pushes
(total, used). The row is sized for the total at creation; a total that
grows relayouts on the next grant/show.
*/

#define pipSize  6
#define pipGap   3

static void ChargesDraw(View *view)
{
  ChargesView *charges = (ChargesView*)view;
  i32 total, used;
  EvalQuote2(charges->binding, &total, &used);
  i32 avail = total - used;

  i16 x = view->bounds.left;
  i16 top = view->bounds.top + (view->bounds.bottom - view->bounds.top - pipSize)/2;
  SetColor(BLACK);
  for (i32 i = 0; i < total; i++) {
    Rect pip;
    SetRect(&pip, x, top, x + pipSize, top + pipSize);
    if (i < avail) FillRect(&pip, BLACK);
    else {
      SetBackground(BG);
      EraseRect(&pip);
      FrameRect(&pip);
    }
    x += pipSize + pipGap;
  }
}

static void ChargesDestroy(View *view) { Free(view); }

ChargesView *NewChargesView(u8 *binding)
{
  ChargesView *charges = Alloc(sizeof(ChargesView));
  i32 total, used;
  EvalQuote2(binding, &total, &used);

  Rect bounds;
  SetRect(&bounds, 0, 0, (i16)(total*(pipSize + pipGap) - pipGap), LineHeight());
  InitView((View*)charges, &bounds, ChargesDraw, nil, nil, ChargesDestroy);
  charges->binding = binding;
  return charges;
}

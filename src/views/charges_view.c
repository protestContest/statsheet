#include "kit.h"
#include "views.h"

/*
Charge slots against a total (e.g. spell slots): a rectangle divided into
checkbox-sized squares, one per charge. A spent slot draws a filled square
inside its cell, leaving 1px of space; spent slots fill from the left. The
drawing is shared (DrawCharges) so the slot-recovery dialog's rows match
the widget exactly; the caller sets the background for the erase.

The widget's binding quote pushes (total, used). It is sized for the total
at creation; a total that grows relayouts on the next grant/show.
*/

i16 ChargeCellSize(void)
{
  return LineHeight() - 2;
}

i16 ChargesWidth(i32 total)
{
  return (i16)(total*(ChargeCellSize() - 1) + 1);
}

void DrawCharges(i16 left, i16 top, i32 total, i32 used)
{
  i16 sz = ChargeCellSize();

  Rect frame;
  SetRect(&frame, left, top, left + ChargesWidth(total), top + sz);
  SetColor(BLACK);
  EraseRect(&frame);
  FrameRect(&frame);

  for (i32 i = 0; i < total; i++) {
    i16 x = left + i*(sz - 1);
    if (i > 0) {
      Rect divider;
      SetRect(&divider, x, top, x + 1, top + sz);
      FillRect(&divider, BLACK);
    }
    if (i < used) {  // spent slots fill from the left
      Rect fill;
      SetRect(&fill, x + 2, top + 2, x + sz - 2, top + sz - 2);
      FillRect(&fill, BLACK);
    }
  }
}

static void ChargesDraw(View *view)
{
  ChargesView *charges = (ChargesView*)view;
  i32 total, used;
  EvalQuote2(charges->binding, &total, &used);

  i16 top = view->bounds.top
      + (view->bounds.bottom - view->bounds.top - ChargeCellSize())/2;
  SetBackground(BG);
  DrawCharges(view->bounds.left, top, total, used);
}

static void ChargesDestroy(View *view) { Free(view); }

ChargesView *NewChargesView(u8 *binding)
{
  ChargesView *charges = Alloc(sizeof(ChargesView));
  i32 total, used;
  EvalQuote2(binding, &total, &used);

  Rect bounds;
  SetRect(&bounds, 0, 0, ChargesWidth(total), LineHeight());
  InitView((View*)charges, &bounds, ChargesDraw, nil, nil, ChargesDestroy);
  charges->binding = binding;
  return charges;
}

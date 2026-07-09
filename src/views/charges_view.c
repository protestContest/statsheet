#include "kit.h"
#include "views.h"

/*
Charge slots against a total (e.g. spell slots): a rectangle divided into
checkbox-sized squares, one per charge. A spent slot draws a filled square
inside its cell, leaving 1px of space; available slots are empty. The binding
quote pushes (total, used). The widget is sized for the total at creation; a
total that grows relayouts on the next grant/show.
*/

static i16 CellSize(void) { return LineHeight() - 2; }

static void ChargesDraw(View *view)
{
  ChargesView *charges = (ChargesView*)view;
  i32 total, used;
  EvalQuote2(charges->binding, &total, &used);

  i16 sz = CellSize();
  i16 left = view->bounds.left;
  i16 top = view->bounds.top + (view->bounds.bottom - view->bounds.top - sz)/2;

  Rect frame;
  SetRect(&frame, left, top, left + total*(sz - 1) + 1, top + sz);
  SetColor(BLACK);
  SetBackground(BG);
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

static void ChargesDestroy(View *view) { Free(view); }

ChargesView *NewChargesView(u8 *binding)
{
  ChargesView *charges = Alloc(sizeof(ChargesView));
  i32 total, used;
  EvalQuote2(binding, &total, &used);

  i16 sz = CellSize();
  Rect bounds;
  SetRect(&bounds, 0, 0, (i16)(total*(sz - 1) + 1), LineHeight());
  InitView((View*)charges, &bounds, ChargesDraw, nil, nil, ChargesDestroy);
  charges->binding = binding;
  return charges;
}

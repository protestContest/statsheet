#include "kit.h"
#include "views.h"
#include "instance.h"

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

#define chargesGutter 4

void DrawCharges(i16 left, i16 top, i32 total, i32 used)
{
  DrawChargesSized(left, top, total, used, ChargeCellSize());
}

// with squares of another size (a strip too long for its row)
void DrawChargesSized(i16 left, i16 top, i32 total, i32 used, i16 sz)
{
  Rect frame;
  SetRect(&frame, left, top, left + (i16)(total*(sz - 1) + 1), top + sz);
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

static void ChargesValues(ChargesView *charges, i32 *total, i32 *used)
{
  if (charges->binding) {
    EvalQuote2(charges->binding, total, used);
    return;
  }
  *total = PoolMax(charges->pool, charges->slot);
  *used = *total - PoolRemaining(charges->pool, charges->slot);
}

static void ChargesDraw(View *view)
{
  ChargesView *charges = (ChargesView*)view;
  i32 total, used;
  ChargesValues(charges, &total, &used);

  i16 top = view->bounds.top
      + (view->bounds.bottom - view->bounds.top - ChargeCellSize())/2;
  SetBackground(BG);
  DrawCharges(view->bounds.left + chargesGutter, top, total, used);
}

static void ChargesDestroy(View *view) { Free(view); }

static ChargesView *NewCharges(u8 *binding, Instance *pool, u32 slot)
{
  ChargesView *charges = Alloc(sizeof(ChargesView));
  charges->binding = binding;
  charges->pool = pool;
  charges->slot = slot;
  i32 total, used;
  ChargesValues(charges, &total, &used);

  // a leading gutter separates the pips from a label before them
  Rect bounds;
  SetRect(&bounds, 0, 0, chargesGutter + ChargesWidth(total), LineHeight());
  InitView((View*)charges, &bounds, ChargesDraw, nil, nil, ChargesDestroy);
  return charges;
}

ChargesView *NewChargesView(u8 *binding)
{
  return NewCharges(binding, nil, 0);
}

ChargesView *NewPoolChargesView(Instance *inst, u32 slot)
{
  return NewCharges(nil, inst, slot);
}

View *PoolRow(Instance *inst, char *label)
{
  HStack *row = NewHStack(0);
  if (label) HStackAdd(row, (View*)NewLabelView(label));
  HStackAdd(row, NewSpacer());
  bool any = false;
  for (u32 s = 0; s < inst->def->numSlots; s++) {
    if (CardSlots(inst->def)[s].vtype != VALUE_POOL) continue;
    if (any) HStackAdd(row, NewSpacer());
    HStackAdd(row, (View*)NewPoolChargesView(inst, s));
    any = true;
  }
  return (View*)row;
}

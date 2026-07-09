#include "kit.h"
#include "ui.h"
#include "views.h"

/*
A read-only checkbox bound to a quoted expression: the binding is evaluated
on each draw, and the box shows an X when it's nonzero.
*/

static void CheckboxDraw(View *view)
{
  CheckboxView *check = (CheckboxView*)view;
  bool on = EvalQuote(check->binding) != 0;

  i16 sz = view->bounds.right - view->bounds.left;
  i16 boxTop = view->bounds.top + (view->bounds.bottom - view->bounds.top - sz)/2;
  Rect box;
  SetRect(&box, view->bounds.left, boxTop, view->bounds.right, boxTop + sz);
  DrawCheckbox(&box, on);
}

static void CheckboxDestroy(View *view) { Free(view); }

CheckboxView *NewCheckboxView(u8 *binding)
{
  CheckboxView *check = Alloc(sizeof(CheckboxView));
  i16 sz = LineHeight() - 2;
  Rect bounds;
  SetRect(&bounds, 0, 0, sz, LineHeight());
  InitView((View*)check, &bounds, CheckboxDraw, nil, nil, CheckboxDestroy);
  check->binding = binding;
  return check;
}

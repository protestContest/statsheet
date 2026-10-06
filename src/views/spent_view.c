#include "kit.h"
#include "views.h"

/*
A spent-value widget: a number paired with a toggle, struck through when the
toggle is set (e.g. a portent die that's been used). The binding quote pushes
(value, used).
*/

static void SpentDraw(View *view)
{
  SpentView *spent = (SpentView*)view;
  FontInfo info;
  GetFontInfo(&info);

  i32 value, used;
  EvalQuote2(spent->binding, &value, &used);

  char buf[12];  // any i32
  *NumToString(value, buf) = 0;
  i16 x = view->bounds.right - (i16)TextWidth(buf);

  SetColor(BLACK);
  MoveTo(x, view->bounds.top + info.ascent);
  Print(buf);

  if (used) {
    i16 y = view->bounds.top + info.ascent/2 + 1;
    MoveTo(x - 1, y);
    LineTo(view->bounds.right, y);
  }
}

static void SpentDestroy(View *view) { Free(view); }

// identifies Spent widgets in a feature row (see ^ToggleFlags)
bool IsSpentView(View *view)
{
  return view->draw == SpentDraw;
}

SpentView *NewSpentView(u8 *binding)
{
  SpentView *spent = Alloc(sizeof(SpentView));
  Rect bounds;
  // sized for two digits, with a leading gutter separating it from neighbors
  SetRect(&bounds, 0, 0, (i16)TextWidth("00") + 8, LineHeight());
  InitView((View*)spent, &bounds, SpentDraw, nil, nil, SpentDestroy);
  spent->binding = binding;
  return spent;
}

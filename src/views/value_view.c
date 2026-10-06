#include "kit.h"
#include "views.h"

/*
The remaining binding widgets: a bare number (^Value), a "used/total"
fraction for pools too large for pips (^Fraction), and a string chosen
from a list by a bound value (^Options — The Third Eye's active sense).
Like the other widgets they are display-only, re-evaluating their binding
quote on each draw.
*/

static void WidgetDestroy(View *view) { Free(view); }

static void ValueDraw(View *view)
{
  ValueView *v = (ValueView*)view;
  FontInfo info;
  GetFontInfo(&info);

  char buf[12];  // any i32
  *NumToString(EvalQuote(v->binding), buf) = 0;
  SetColor(BLACK);
  MoveTo(view->bounds.right - (i16)TextWidth(buf), view->bounds.top + info.ascent);
  Print(buf);
}

ValueView *NewValueView(u8 *binding)
{
  ValueView *v = Alloc(sizeof(ValueView));
  Rect bounds;
  // sized for two digits, with a leading gutter separating it from neighbors
  SetRect(&bounds, 0, 0, (i16)TextWidth("00") + 8, LineHeight());
  InitView((View*)v, &bounds, ValueDraw, nil, nil, WidgetDestroy);
  v->binding = binding;
  return v;
}

// "used/total", e.g. "3/15"
static void FractionText(i32 total, i32 used, char *buf)
{
  char *cur = NumToString(used, buf);
  *cur++ = '/';
  *NumToString(total, cur) = 0;
}

static void FractionDraw(View *view)
{
  FractionView *v = (FractionView*)view;
  FontInfo info;
  GetFontInfo(&info);

  i32 total, used;
  EvalQuote2(v->binding, &total, &used);
  char buf[24];
  FractionText(total, used, buf);
  SetColor(BLACK);
  MoveTo(view->bounds.right - (i16)TextWidth(buf), view->bounds.top + info.ascent);
  Print(buf);
}

FractionView *NewFractionView(u8 *binding)
{
  FractionView *v = Alloc(sizeof(FractionView));

  // sized for the total on both sides ("15/15"), the widest it gets
  i32 total, used;
  EvalQuote2(binding, &total, &used);
  char buf[24];
  FractionText(total, total, buf);

  Rect bounds;
  SetRect(&bounds, 0, 0, (i16)TextWidth(buf) + 8, LineHeight());
  InitView((View*)v, &bounds, FractionDraw, nil, nil, WidgetDestroy);
  v->binding = binding;
  return v;
}

static void OptionsDraw(View *view)
{
  OptionsView *v = (OptionsView*)view;
  FontInfo info;
  GetFontInfo(&info);

  i32 index = EvalQuote(v->binding);
  if (index < 0) index = 0;
  if ((u32)index >= VecCount(v->labels)) index = VecCount(v->labels) - 1;
  SetColor(BLACK);
  MoveTo(view->bounds.left, view->bounds.top + info.ascent);
  Print(GetString(v->labels[index]));
}

static void OptionsDestroy(View *view)
{
  FreeVec(((OptionsView*)view)->labels);
  Free(view);
}

OptionsView *NewOptionsView(i32 *labels, u32 numLabels, u8 *binding)
{
  Assert(numLabels > 0);
  OptionsView *v = Alloc(sizeof(OptionsView));

  // the labels list is transient (it dies with the build context), so the
  // view keeps its own copy of the hashes, sized for the widest label
  v->labels = 0;
  i16 width = 0;
  for (u32 i = 0; i < numLabels; i++) {
    VecPush(v->labels, (u32)labels[i]);
    i16 w = (i16)TextWidth(GetString((u32)labels[i]));
    if (w > width) width = w;
  }

  Rect bounds;
  SetRect(&bounds, 0, 0, width + 2, LineHeight());
  InitView((View*)v, &bounds, OptionsDraw, nil, nil, OptionsDestroy);
  v->binding = binding;
  return v;
}


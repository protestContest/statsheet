#include "kit.h"
#include "views.h"

static void LabelDraw(View *view)
{
  LabelView *label = (LabelView*)view;
  FontInfo info;
  GetFontInfo(&info);
  SetColor(BLACK);
  MoveTo(view->bounds.left, view->bounds.top + info.ascent);
  Print(label->text);
}

static void LabelDestroy(View *view) { Free(view); }

LabelView *NewLabelView(char *text)
{
  LabelView *label = Alloc(sizeof(LabelView));
  Rect bounds;
  SetRect(&bounds, 0, 0, (i16)TextWidth(text), LineHeight());
  InitView((View*)label, &bounds, LabelDraw, nil, nil, LabelDestroy);
  label->text = text;
  return label;
}

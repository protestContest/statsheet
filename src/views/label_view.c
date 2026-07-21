#include "kit.h"
#include "views.h"
#include "sprite.h"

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

// blits the tile at the view's top-left; the HStack centers the 8px-tall
// view in the row, so no vertical offset is needed here
static void TileDraw(View *view)
{
  TileView *v = (TileView*)view;
  DrawTile(v->tile, view->bounds.left, view->bounds.top);
}

TileView *NewTileView(u16 tile)
{
  TileView *v = Alloc(sizeof(TileView));
  Rect bounds;
  SetRect(&bounds, 0, 0, 8, 8);  // a static-sheet tile is 8x8
  InitView((View*)v, &bounds, TileDraw, nil, nil, LabelDestroy);
  v->tile = tile;
  return v;
}

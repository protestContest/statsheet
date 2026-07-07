#include "kit.h"
#include "views.h"

static void DrawScrollBar(ScrollView *sv)
{
  Rect *b = &sv->asView.bounds;
  i16 viewHeight = b->bottom - b->top;

  Rect bar;
  SetRect(&bar, b->right - SCROLL_BAR_WIDTH, b->top, b->right, b->bottom);
  FillRect(&bar, WHITE);

  if (sv->contentHeight <= viewHeight) return;

  Rect track;
  SetRect(&track, bar.left + 1, bar.top + 1, bar.left + 2, bar.bottom - 1);
  FillRect(&track, GRAY);

  i16 trackHeight = track.bottom - track.top;
  i16 thumbHeight = Max(1, trackHeight * viewHeight / sv->contentHeight);
  i16 maxOffset = sv->contentHeight - viewHeight;
  i16 thumbTop = track.top + (trackHeight - thumbHeight) * sv->offset / maxOffset;

  Rect thumb;
  SetRect(&thumb, track.left, thumbTop, track.right, thumbTop + thumbHeight);
  FillRect(&thumb, DK_GRAY);
}

static void ScrollViewDraw(View *view)
{
  ScrollView *sv = (ScrollView*)view;

  DrawState saved;
  GetDrawState(&saved);

  Rect content = view->bounds;
  content.right -= SCROLL_BAR_WIDTH;
  ClipRect(&content);
  EraseRect(&content);
  OffsetOrigin(content.left, content.top - sv->offset);
  DrawView(sv->child);

  SetDrawState(&saved);
  DrawScrollBar(sv);
}

static void ScrollViewActivate(View *view, bool active)
{
  ScrollView *sv = (ScrollView*)view;
  ActivateView(sv->child, active);
}

void InitScrollView(ScrollView *view, Rect *bounds, View *child, i16 contentHeight)
{
  InitView((View*)view, bounds, ScrollViewDraw, nil, ScrollViewActivate, nil);
  view->child = child;
  view->offset = 0;
  view->contentHeight = contentHeight;
}

void ScrollTo(ScrollView *view, i16 offset)
{
  i16 viewHeight = view->asView.bounds.bottom - view->asView.bounds.top;
  i16 maxOffset = Max(0, view->contentHeight - viewHeight);
  offset = Max(0, Min(offset, maxOffset));

  if (offset == view->offset) return;
  view->offset = offset;
  DrawView((View*)view);
}

void ScrollBy(ScrollView *view, i16 delta)
{
  ScrollTo(view, view->offset + delta);
}

// Brings a content-space rect into view, jumping by full pages: a rect below
// the view lands at the top, one above lands at the bottom. Redraws are slow
// enough that walking a selection through a long list should scroll once per
// page, not once per row.
void ScrollToVisible(ScrollView *view, Rect *rect)
{
  i16 viewHeight = view->asView.bounds.bottom - view->asView.bounds.top;

  if (rect->top < view->offset) {
    ScrollTo(view, rect->bottom - viewHeight);
  } else if (rect->bottom > view->offset + viewHeight) {
    ScrollTo(view, rect->top);
  }
}

#include "kit.h"
#include "views.h"

static void DrawScrollBar(ScrollView *sv)
{
  Rect *b = &sv->asView.bounds;
  i16 viewHeight = b->bottom - b->top;

  // black border and track, so the bar reads as one black strip with a
  // light gray thumb riding in it
  Rect bar;
  SetRect(&bar, b->right - SCROLL_BAR_WIDTH, b->top, b->right, b->bottom);
  FillRect(&bar, BLACK);

  if (sv->contentHeight <= viewHeight) return;

  Rect track;
  SetRect(&track, bar.left + 1, bar.top + 1, bar.left + 2, bar.bottom - 1);

  i16 trackHeight = track.bottom - track.top;
  i16 thumbHeight = Max(1, trackHeight * viewHeight / sv->contentHeight);
  i16 maxOffset = sv->contentHeight - viewHeight;
  i16 thumbTop = track.top + (trackHeight - thumbHeight) * sv->offset / maxOffset;

  Rect thumb;
  SetRect(&thumb, track.left, thumbTop, track.right, thumbTop + thumbHeight);
  FillRect(&thumb, LT_GRAY);
}

static void ScrollViewDraw(View *view)
{
  ScrollView *sv = (ScrollView*)view;
  if (!RectVisible(&view->bounds)) return;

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
  i16 delta = offset - view->offset;
  view->offset = offset;

  if (Abs(delta) >= viewHeight) {
    // nothing on screen survives the jump
    DrawView((View*)view);
    return;
  }

  // shift the surviving pixels, then repaint only the exposed strip
  Rect content = view->asView.bounds;
  content.right -= SCROLL_BAR_WIDTH;
  ScrollRect(&content, 0, -delta);
  UpdateScreen();
  DrawScrollBar(view);
}

// after the content changed: keeps the offset in range and the content-space
// rect in view, without drawing (the caller repaints)
void ScrollSettle(ScrollView *view, Rect *rect)
{
  i16 viewHeight = view->asView.bounds.bottom - view->asView.bounds.top;
  i16 offset = view->offset;
  if (rect->bottom > offset + viewHeight) offset = rect->bottom - viewHeight;
  if (rect->top < offset) offset = rect->top;
  view->offset = Max(0, Min(offset, Max(0, view->contentHeight - viewHeight)));
}

// an empty page's message, centered over the (empty) list
void DrawEmptyMessage(ScrollView *view, char *text)
{
  FontInfo info;
  GetFontInfo(&info);
  Rect *b = &view->asView.bounds;
  SetColor(BLACK);
  MoveTo((b->left + b->right - SCROLL_BAR_WIDTH - (i16)TextWidth(text))/2,
      (b->top + b->bottom - LineHeight())/2 + info.ascent);
  Print(text);
}

void ScrollBy(ScrollView *view, i16 delta)
{
  ScrollTo(view, view->offset + delta);
}

// Scrolls the minimum amount to bring a content-space rect fully into view.
// ScrollRect makes small steps cheap, so this scrolls line by line rather
// than jumping by pages.
void ScrollToVisible(ScrollView *view, Rect *rect)
{
  i16 viewHeight = view->asView.bounds.bottom - view->asView.bounds.top;

  if (rect->top < view->offset) {
    ScrollTo(view, rect->top);
  } else if (rect->bottom > view->offset + viewHeight) {
    ScrollTo(view, rect->bottom - viewHeight);
  }
}

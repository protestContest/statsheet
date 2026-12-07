#include "view.h"
#include "ui.h"
#include "views.h"

static View **runStack = 0;

void InitView(View *view, Rect *bounds, ViewDrawFn draw, ViewInputFn onInput,
    ViewActivateFn activate, ViewDestroyFn destroy)
{
  view->bounds = *bounds;
  view->draw = draw;
  view->onInput = onInput;
  view->activate = activate;
  view->shown = nil;
  view->destroy = destroy;
  view->layout = nil;
  view->layoutPriority = 0;
}

Point LayoutView(View *view, Point proposed)
{
  Point size;
  if (view->layout) {
    size = view->layout(view, proposed);
  } else {
    size.h = view->bounds.right - view->bounds.left;
    size.v = view->bounds.bottom - view->bounds.top;
  }
  view->bounds.right = view->bounds.left + size.h;
  view->bounds.bottom = view->bounds.top + size.v;
  return size;
}

void PlaceView(View *view, i16 x, i16 y)
{
  OffsetRect(&view->bounds, x - view->bounds.left, y - view->bounds.top);
}

// whether inner lies entirely within outer
static bool RectContains(Rect *outer, Rect *inner)
{
  return inner->left >= outer->left && inner->right <= outer->right &&
         inner->top >= outer->top && inner->bottom <= outer->bottom;
}

void UpdateScreen(void)
{
  Rect dirty;
  if (!GetInvalRect(&dirty)) return;
  ClearInvalRect();

  // Views are opaque within their bounds, so anything under a view that fully
  // covers the dirty rect is hidden. Start from the topmost such view: this
  // skips repainting the page (and its background erase) under a modal, which
  // is what makes the background flash through during a partial redraw.
  u32 start = 0;
  for (u32 i = VecCount(runStack); i-- > 0; ) {
    if (RectContains(&runStack[i]->bounds, &dirty)) {
      start = i;
      break;
    }
  }

  DrawState saved;
  GetDrawState(&saved);
  ClipRect(&dirty);
  for (u32 i = start; i < VecCount(runStack); i++) {
    if (RectVisible(&runStack[i]->bounds)) {
      DrawView(runStack[i]);
    }
  }
  SetDrawState(&saved);
}

static u32 dismissMask = 0;  // run-stack depths marked for dismissal

/*
Dismisses the modal running when this is called (the top of the run stack)
once its current input handler returns. Modals pushed deeper in the meantime
— e.g. a flow the handler starts — are unaffected: the mark is a stack
depth, not the view, since one view instance can run at two depths.
*/
void DismissModal(void)
{
  dismissMask |= 1 << VecCount(runStack);
}

static bool CheckDismiss(void)
{
  u32 bit = 1 << VecCount(runStack);
  if (dismissMask & bit) {
    dismissMask &= ~bit;
    return true;
  }
  return false;
}

void Run(View *view)
{
  u16 input;

  // erase first: a just-closed view's hole (its repaint coalesces into
  // the next UpdateScreen) must never linger under this view's first
  // paint — a menu chain closing into a dialog would tear (dialog, then
  // the erase, then the dialog again). Flushing against the old stack
  // paints the holes before this view draws at all.
  UpdateScreen();

  if (VecCount(runStack) > 0) {
    ActivateView(runStack[VecCount(runStack)-1], false);
  }
  VecPush(runStack, view);
  // a mark left at this depth by an earlier modal (its handler dismissed
  // and also returned true) must not close this one
  dismissMask &= ~(1u << VecCount(runStack));
  ShownView(view, true);   // visibility, then focus
  ActivateView(view, true);
  DrawView(view);
  do {
    UpdateSaveIcon();
    UpdateScreen();
    VSync();
    input = GetInput();
    IdleSleep(input);
  } while (!InputView(view, input) && !CheckDismiss());
  dismissMask &= ~(1u << VecCount(runStack));
  // clear the input edge that dismissed this view so a handler resuming
  // underneath (this Run may be nested inside one) doesn't misread it
  FlushInput();
  ActivateView(view, false);
  ShownView(view, false);  // focus, then visibility
  VecPop(runStack);
  if (VecCount(runStack) > 0) {
    ActivateView(runStack[VecCount(runStack)-1], true);
    // mark the hole this view leaves; the repaint COALESCES into the
    // resuming loop's next UpdateScreen, after the caller's own
    // post-close state changes — one fresh paint, not stale-then-fresh
    InvalRect(&view->bounds);
  } else {
    // a root modal: no view owns the area beneath, so no inval would ever
    // repaint it — erase the hole to the app background ourselves
    DismissDialog(&view->bounds);
  }
}

#include "view.h"

static View **runStack = 0;

void InitView(View *view, Rect *bounds, ViewDrawFn draw, ViewInputFn onInput,
    ViewActivateFn activate, ViewDestroyFn destroy)
{
  view->bounds = *bounds;
  view->draw = draw;
  view->onInput = onInput;
  view->activate = activate;
  view->destroy = destroy;
}

void UpdateScreen(void)
{
  Rect dirty;
  if (!GetInvalRect(&dirty)) return;
  ClearInvalRect();

  DrawState saved;
  GetDrawState(&saved);
  ClipRect(&dirty);
  for (u32 i = 0; i < VecCount(runStack); i++) {
    if (RectVisible(&runStack[i]->bounds)) {
      DrawView(runStack[i]);
    }
  }
  SetDrawState(&saved);
}

void Run(View *view)
{
  u16 input;

  if (VecCount(runStack) > 0) {
    ActivateView(runStack[VecCount(runStack)-1], false);
  }
  VecPush(runStack, view);
  ActivateView(view, true);
  DrawView(view);
  do {
    UpdateScreen();
    VSync();
    input = GetInput();
  } while (!InputView(view, input));
  // clear the input edge that dismissed this view so a handler resuming
  // underneath (this Run may be nested inside one) doesn't misread it
  FlushInput();
  ActivateView(view, false);
  VecPop(runStack);
  if (VecCount(runStack) > 0) {
    ActivateView(runStack[VecCount(runStack)-1], true);
  }

  // repaint the hole this view leaves before returning to the caller
  InvalRect(&view->bounds);
  UpdateScreen();
}

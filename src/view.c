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
    VSync();
    input = GetInput();
  } while (!InputView(view, input));
  ActivateView(view, false);
  VecPop(runStack);
    if (VecCount(runStack) > 0) {
    ActivateView(runStack[VecCount(runStack)-1], true);
  }
}

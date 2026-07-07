#pragma once
#include "kit.h"

struct View;
typedef void (*ViewDrawFn)(struct View *view);
typedef bool (*ViewInputFn)(struct View *view, u16 input);
typedef void (*ViewActivateFn)(struct View *view, bool active);
typedef void (*ViewDestroyFn)(struct View *view);

typedef struct View {
  Rect bounds;
  ViewDrawFn draw;
  ViewInputFn onInput;
  ViewActivateFn activate;
  ViewDestroyFn destroy;
} View;
#define InputView(v,i)    ((v)->onInput && (v)->onInput(v,i))
#define DrawView(v)       ((v)->draw && ((v)->draw(v),0))
#define ActivateView(v,a) ((v)->activate && ((v)->activate(v,a),0))
#define DestroyView(v)    ((v)->destroy && ((v)->destroy(v),0))

void InitView(View *view, Rect *bounds, ViewDrawFn draw, ViewInputFn onInput,
  ViewActivateFn activate, ViewDestroyFn destroy);
void Run(View *view);
void SelectView(View *view);

// Repaints the accumulated update region (see InvalRect): every running view
// intersecting it redraws, clipped to it, bottom of the stack up. Run calls
// this each frame and after a view exits; call it directly to force a repaint
// mid-handler.
void UpdateScreen(void);

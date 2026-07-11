#pragma once
#include "kit.h"

struct View;
typedef void (*ViewDrawFn)(struct View *view);
typedef bool (*ViewInputFn)(struct View *view, u16 input);
typedef void (*ViewActivateFn)(struct View *view, bool active);
typedef void (*ViewShownFn)(struct View *view, bool shown);
typedef void (*ViewDestroyFn)(struct View *view);
typedef Point (*ViewLayoutFn)(struct View *view, Point proposed);

typedef struct View {
  Rect bounds;
  ViewDrawFn draw;
  ViewInputFn onInput;
  ViewActivateFn activate;  // focus: gained/lost (a child may be above)
  ViewShownFn shown;        // visibility: entered/left the screen
  ViewDestroyFn destroy;
  ViewLayoutFn layout;   // nil = rigid: the view keeps its bounds size
  i16 layoutPriority;    // stacks offer space to higher priorities first
} View;
#define InputView(v,i)    ((v)->onInput && (v)->onInput(v,i))
#define DrawView(v)       ((v)->draw && ((v)->draw(v),0))
#define ActivateView(v,a) ((v)->activate && ((v)->activate(v,a),0))
#define ShownView(v,s)    ((v)->shown && ((v)->shown(v,s),0))
#define DestroyView(v)    ((v)->destroy && ((v)->destroy(v),0))

void InitView(View *view, Rect *bounds, ViewDrawFn draw, ViewInputFn onInput,
  ViewActivateFn activate, ViewDestroyFn destroy);

/*
Layout: a container proposes a size to each child and the child answers with
the size it takes, resizing its bounds to match (position unchanged). Views
without a layout method are rigid — they keep their current size. PlaceView
moves a view's top-left without resizing it.
*/
Point LayoutView(View *view, Point proposed);
void PlaceView(View *view, i16 x, i16 y);

void Run(View *view);

// dismisses the currently-running modal once its input handler returns
void DismissModal(void);

// Repaints the accumulated update region (see InvalRect): every running view
// intersecting it redraws, clipped to it, bottom of the stack up. Run calls
// this each frame and after a view exits; call it directly to force a repaint
// mid-handler.
void UpdateScreen(void);

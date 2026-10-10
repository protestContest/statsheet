#include "kit.h"
#include "views.h"

/*
An HStack lays out its children left to right within a proposed width. Space
is offered by layout priority, highest first: each child at a level is
offered an equal share of what remains and takes what it needs. Rigid views
(no layout method) keep their intrinsic size; a spacer (priority -1) accepts
whatever it's offered, so it absorbs the leftover space and pushes later
children to the right. Children are centered vertically in the row.
*/

static Point HStackLayout(View *view, Point proposed)
{
  HStack *stack = (HStack*)view;
  u32 numChildren = VecCount(stack->children);
  i16 spaceLeft = proposed.h;
  i16 width = 0, height = 0;

  i16 lowest = 0, highest = 0;
  for (u32 i = 0; i < numChildren; i++) {
    lowest = Min(lowest, stack->children[i]->layoutPriority);
    highest = Max(highest, stack->children[i]->layoutPriority);
  }

  i16 totalSpacing = numChildren ? (numChildren - 1)*stack->spacing : 0;
  spaceLeft -= totalSpacing;

  for (i16 priority = highest; priority >= lowest; priority--) {
    i16 childrenLeft = 0;
    for (u32 i = 0; i < numChildren; i++) {
      if (stack->children[i]->layoutPriority == priority) childrenLeft++;
    }

    for (u32 i = 0; i < numChildren && childrenLeft; i++) {
      View *child = stack->children[i];
      if (child->layoutPriority != priority) continue;

      Point childProposal;
      childProposal.h = (spaceLeft + childrenLeft - 1)/childrenLeft;
      childProposal.v = proposed.v;
      Point childSize = LayoutView(child, childProposal);
      width += childSize.h;
      height = Max(height, childSize.v);
      spaceLeft -= childSize.h;
      childrenLeft--;
    }
  }

  // sizes settled; place children left to right from the stack's origin
  i16 x = view->bounds.left;
  for (u32 i = 0; i < numChildren; i++) {
    View *child = stack->children[i];
    i16 childH = child->bounds.bottom - child->bounds.top;
    PlaceView(child, x, view->bounds.top + (height - childH)/2);
    x += (child->bounds.right - child->bounds.left) + stack->spacing;
  }

  Point size;
  size.h = width + totalSpacing;
  size.v = height;
  return size;
}

static void HStackDraw(View *view)
{
  HStack *stack = (HStack*)view;
  for (u32 i = 0; i < VecCount(stack->children); i++) {
    DrawView(stack->children[i]);
  }
}

static void HStackDestroy(View *view)
{
  HStack *stack = (HStack*)view;
  for (u32 i = 0; i < VecCount(stack->children); i++) {
    DestroyView(stack->children[i]);
  }
  FreeVec(stack->children);
  Free(stack);
}

HStack *NewHStack(i16 spacing)
{
  HStack *stack = Alloc(sizeof(HStack));
  Rect z = {0, 0, 0, 0};
  InitView((View*)stack, &z, HStackDraw, nil, nil, HStackDestroy);
  stack->asView.layout = HStackLayout;
  stack->children = 0;
  stack->spacing = spacing;
  return stack;
}

void HStackAdd(HStack *stack, View *child)
{
  VecPush(stack->children, child);
}

// A spacer takes whatever width it's offered and no height. At priority -1
// it's sized after its siblings, absorbing the row's leftover space.
static Point SpacerLayout(View *view, Point proposed)
{
  Point size;
  size.h = Max(0, proposed.h);
  size.v = 0;
  return size;
}

static void SpacerDestroy(View *view) { Free(view); }

View *NewSpacer(void)
{
  View *view = Alloc(sizeof(View));
  Rect z = {0, 0, 0, 0};
  InitView(view, &z, nil, nil, nil, SpacerDestroy);
  view->layout = SpacerLayout;
  view->layoutPriority = -1;
  return view;
}

/*
Runs a widget expression: each widget trap pops its arguments, builds a
view, and pushes it; the views left on the stack become the children of a
new HStack row, right-aligned: after `label` and a spacer when there is one
(a feature's row is its name, then its widgets), else after a spacer alone
(effect and item rows, whose pages draw the name). Feature, effect and item
rows are all built this way.
*/
HStack *BuildWidgetRow(char *label, char *viewDef)
{
  CalcState state;
  InitPrivateCalcState(&state);  // view building never touches flow state
  state.pc = (u8*)viewDef;
  Eval(&state);
  Assert(state.auxTop == 0);

  // the widgets sit right-aligned: after the label, or (a page that draws
  // the name itself: effects, items) from the row's left edge
  HStack *row = NewHStack(0);
  if (label) HStackAdd(row, (View*)NewLabelView(label));
  HStackAdd(row, NewSpacer());
  for (u32 i = 0; i < state.top; i++) {
    HStackAdd(row, (View*)state.stack[i]);
  }
  state.top = 0;
  FreeContext(&state);
  return row;
}

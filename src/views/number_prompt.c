#include "kit.h"
#include "ui.h"
#include "views.h"

/*
A modal number entry: a title over the standard number control, already in
its editing state — box, side arrows, [Left]/[Right] adjusting with autokey,
[A] confirms, [B] cancels. RunNumberPrompt returns the value (clamped to
min..max), or -1 on cancel.
*/

#define windowPad 6

typedef struct {
  View asView;
  EditNumView num;
  char *title;
  i32 value;
  bool confirmed;
} NumberPrompt;

static i32 PromptValue(View *view)
{
  NumberPrompt *p = (NumberPrompt*)((EditNumView*)view)->data;
  return p->value;
}

static void PromptSet(View *view, i32 value)
{
  NumberPrompt *p = (NumberPrompt*)((EditNumView*)view)->data;
  p->value = value;
  p->confirmed = true;
}

static void PromptDraw(View *view)
{
  NumberPrompt *p = (NumberPrompt*)view;
  DrawWindow(&view->bounds);
  DrawDialogTitle(&view->bounds, p->title);
  SetBackground(WIN_BG);
  DrawView((View*)&p->num);
}

// the prompt is a thin window around the number control: input and
// activation pass straight through, so the control opens already editing
static bool PromptInput(View *view, u16 input)
{
  NumberPrompt *p = (NumberPrompt*)view;
  return InputView((View*)&p->num, input);
}

static void PromptActivate(View *view, bool active)
{
  NumberPrompt *p = (NumberPrompt*)view;
  ActivateView((View*)&p->num, active);
}

i32 RunNumberPrompt(char *title, i32 initial, i32 min, i32 max)
{
  NumberPrompt p;
  p.title = title;
  p.value = initial;
  p.confirmed = false;

  i16 fieldW = (i16)TextWidth("000") + 6;
  i16 width = Max((i16)TextWidth(title) + 12, (i16)(fieldW + 24)) + 2*windowPad;
  i16 height = 3 + DialogTitleHeight() + 6 + LineHeight() + 2 + windowPad;

  Rect bounds;
  bounds.left = SCREEN_W/2 - width/2;
  bounds.top = SCREEN_H/2 - height/2;
  bounds.right = bounds.left + width;
  bounds.bottom = bounds.top + height;
  InitView(&p.asView, &bounds, PromptDraw, PromptInput, PromptActivate, nil);

  Rect field;
  field.left = SCREEN_W/2 - fieldW/2;
  field.top = bounds.top + 3 + DialogTitleHeight() + 5;
  field.right = field.left + fieldW;
  field.bottom = field.top + LineHeight() + 2;
  InitEditNumView(&p.num, &field);
  p.num.getDisplayValue = PromptValue;
  p.num.getEditValue = PromptValue;
  p.num.setValue = PromptSet;
  p.num.data = &p;

  Run(&p.asView);
  return p.confirmed ? Max(min, Min(max, p.value)) : -1;
}

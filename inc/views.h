#pragma once
#include "view.h"

#define BG      RGB(128,184,128)
#define WIN_BG  RGB(200,200,200)

typedef struct {
  View asView;
  View **pages;
  u32 curPage;
} PageList;

void InitPageList(void);
void AddPage(View *page);
void SelectPage(u32 pageNum);
View *GetPageList(void);
void RedrawPage(void);
void DrawPageShell(char *title);

/*
A menu is a modal dialog showing a vertical list of options. [Up] and [Down]
move the cursor, [A] chooses the selected option, [B] dismisses. Run one with
RunMenu, which returns the chosen item index (or -1 on dismiss) — the caller
dispatches on the result after the menu has closed, so handlers are free to
run dialogs of their own. The caller redraws whatever the menu covered.
*/

typedef struct {
  char *label;
  void (*handler)(void);
} MenuItem;

typedef struct {
  View asView;
  MenuItem *items;
  u32 numItems;
  u32 selected;
  bool chosen;
} Menu;

void InitMenu(Menu *menu, MenuItem *items, u32 numItems);
i32 RunMenu(Menu *menu);

/*
The dice roller: rows of "N dX + C" hot fields, a Roll button, and a result
readout. The action-menu entry point (RunDiceDialog) keeps its own persistent
groups and shows a roll history when there's a single row. Flows call
RunPoolDialog with pre-filled groups (still editable in the dialog); it
returns the last-rolled total, or -1 if dismissed without rolling.
*/

#define MAX_DICE_GROUPS 4

typedef struct {
  char *label;   // drawn left of the row; nil for none
  i16 count;
  i16 dieIndex;  // index into the die type table (d4..d100), not a die size
  i16 mod;
} DiceGroup;

void RunDiceDialog(void);
i32 RunPoolDialog(char *title, DiceGroup *groups, u32 numGroups);

// A d20 test: one d20 + modifier, with advantage/disadvantage. The modifier is
// pre-filled but adjustable. Used for skill checks, saves, and initiative.
void RunD20Test(char *title, i32 modifier);

/*
A scroll view draws its child translated up by the scroll offset and clipped
to the scroll view's bounds, with a scroll bar on the right edge. The child's
bounds are in content coordinates: (0,0) is the top-left of the scrollable
content, which appears at the scroll view's top-left when the offset is 0.

The scroll view handles no input itself; its owner drives the offset through
the Scroll* functions, which redraw when the offset changes.
*/

#define SCROLL_BAR_WIDTH 3

typedef struct {
  View asView;
  View *child;
  i16 offset;
  i16 contentHeight;
} ScrollView;

void InitScrollView(ScrollView *view, Rect *bounds, View *child, i16 contentHeight);
void ScrollTo(ScrollView *view, i16 offset);
void ScrollBy(ScrollView *view, i16 delta);
void ScrollToVisible(ScrollView *view, Rect *rect);

struct StatPage;

typedef struct {
  View asView;
  struct StatPage *page;
} StatGrid;

typedef struct StatPage {
  View asView;
  char *title;
  struct EditStatView **stats;
  u32 selected;
  u32 cursorSprite;
  StatGrid grid;
  ScrollView scroll;
} StatPage;

void InitStatPage(StatPage *page);

typedef i32 (*GetNumFn)(View *view);
typedef void (*SetNumFn)(View *view, i32 value);

typedef struct {
  View asView;
  GetNumFn getDisplayValue;
  GetNumFn getEditValue;
  SetNumFn setValue;
  bool showSign;
  void *data;  // context for the get/set callbacks
  bool editing;
  i32 editValue;
} EditNumView;

void InitEditNumView(EditNumView *view, Rect *bounds);

typedef struct EditStatView {
  View asView;
  EditNumView numView;
  char *label;
  char *statName;
} EditStatView;

EditStatView *NewEditStatView(char *label, char *statName, bool editAdj, Rect *bounds);

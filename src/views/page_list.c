#include "kit.h"
#include "sprite.h"
#include "stats.h"
#include "ui.h"
#include "views.h"

#define heartTile   514
#define shieldTile  515

static PageList pageList;

// action menu stubs; each will grow into its dialog flow
static void SkillCheckAction(void)  { Alert("Not implemented"); }
static void SavingThrowAction(void) { Alert("Not implemented"); }
static void AttackAction(void)      { Alert("Not implemented"); }
static void CastSpellAction(void)   { Alert("Not implemented"); }
static void DamageHealAction(void)  { Alert("Not implemented"); }
static void RollDiceAction(void)    { RunDiceDialog(); }
static void InitiativeAction(void)  { RunD20Test("Initiative", StatValue("Initiative")); }
static void ShortRestAction(void)   { Alert("Not implemented"); }
static void LongRestAction(void)    { Alert("Not implemented"); }

static MenuItem actionItems[] = {
  {"Skill check", SkillCheckAction},
  {"Saving throw", SavingThrowAction},
  {"Attack", AttackAction},
  {"Cast spell", CastSpellAction},
  {"Damage/heal", DamageHealAction},
  {"Roll dice", RollDiceAction},
  {"Initiative", InitiativeAction},
  {"Short rest", ShortRestAction},
  {"Long rest", LongRestAction},
};

static Menu actionMenu;

static void PageListDraw(View *view)
{
  PageList *list = (PageList*)view;

  // the page list owns the screen background; pages draw content over it
  SetBackground(BG);
  EraseRect(&view->bounds);

  if (VecCount(list->pages) == 0) return;
  DrawView(list->pages[list->curPage]);
}

static bool PageListInput(View *view, u16 input)
{
  PageList *list = (PageList*)view;
  if (VecCount(list->pages) == 0) return false;

  View *page = list->pages[list->curPage];
  if (VecCount(list->pages) > 1) {
    if (KeyPressed(BTN_L)) {
      u32 newPage = list->curPage == 0 ? VecCount(list->pages) - 1 : list->curPage - 1;
      SelectPage(newPage);
      return false;
    }
    if (KeyPressed(BTN_R)) {
      u32 newPage = list->curPage < VecCount(list->pages) - 1 ? list->curPage + 1 : 0;
      SelectPage(newPage);
      return false;
    }
  }

  if (KeyPressed(BTN_START)) {
    // Run repaints the menu's hole on exit, so the action starts on a clean
    // page, and anything it draws repaints via the update region afterward
    i32 choice = RunMenu(&actionMenu);
    if (choice >= 0) actionItems[choice].handler();
    return false;
  }

  InputView(page, input);
  return false;
}

static void PageListActivate(View *view, bool active)
{
  PageList *list = (PageList*)view;
  if (VecCount(list->pages) == 0) return;
  ActivateView(list->pages[list->curPage], active);
}

void InitPageList(void)
{
  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  InitView((View*)&pageList, &bounds, PageListDraw, PageListInput, PageListActivate, nil);
  pageList.pages = 0;
  pageList.curPage = 0;

  InitMenu(&actionMenu, actionItems, ArrayCount(actionItems));
}

void AddPage(View *page)
{
  VecPush(pageList.pages, page);
}

void SelectPage(u32 pageNum)
{
  ActivateView(pageList.pages[pageList.curPage], false);
  pageList.curPage = pageNum;
  ActivateView(pageList.pages[pageList.curPage], true);
  RedrawPage();
}

View *GetPageList(void)
{
  return &pageList.asView;
}

void RedrawPage(void)
{
  Rect screen = {0, 0, SCREEN_W, SCREEN_H};
  InvalRect(&screen);
  UpdateScreen();
}

void DrawPageShell(char *title)
{
  FontInfo info;
  GetFontInfo(&info);
  // the drawn shell spans the fill plus the 2px divider below it; guard on the
  // full height so a modal flush with the bar's bottom edge still repaints it
  Rect full = {0, 0, SCREEN_W, LineHeight() + 2};
  if (!RectVisible(&full)) return;
  Rect rect = {0, 0, SCREEN_W, LineHeight()};
  FillRect(&rect, DK_GRAY);

  PenSize(1, 2);
  // SetColor(RGB(40,56,40));
  SetColor(RGB(56, 64, 56));

  MoveTo(0, info.ascent+info.descent);
  LineTo(SCREEN_W-1, info.ascent+info.descent);
  PenSize(1, 1);

  SetColor(WHITE);
  MoveTo(10, info.ascent);
  Print(title);

  char numStr[16] = {0};
  i32 hp = StatValue("HP");
  i32 maxHP = StatValue("MaxHP");

  i32 hpLen = NumDigits(hp, 10);
  NumToString(hp, numStr);
  numStr[hpLen] = '/';
  NumToString(maxHP, numStr+hpLen+1);
  DrawTile(heartTile, 150, 2);
  MoveTo(160, info.ascent);
  Print(numStr);

  i32 ac = StatValue("AC");
  NumToString(ac, numStr);
  numStr[NumDigits(ac, 10)] = 0;
  DrawTile(shieldTile, 210, 2);
  MoveTo(220, info.ascent);
  Print(numStr);
}

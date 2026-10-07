#include "kit.h"
#include "sprite.h"
#include "stats.h"
#include "ui.h"
#include "views.h"

#define heartTile   514
#define shieldTile  515

static PageList pageList;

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
    RunActionMenu();
    return false;
  }

  InputView(page, input);
  return false;
}

static void PageListShown(View *view, bool shown)
{
  PageList *list = (PageList*)view;
  ShownView(list->pages[list->curPage], shown);
}

static void PageListActivate(View *view, bool active)
{
  PageList *list = (PageList*)view;
  if (VecCount(list->pages) == 0) return;
  ActivateView(list->pages[list->curPage], active);
}

// the title bar shows HP/MaxHP/AC; repaint its stat region when they change
static void ShellStatChanged(void *ctx)
{
  Rect r = {148, 0, SCREEN_W, 0};
  r.bottom = LineHeight() + 2;
  InvalRect(&r);
}

void InitPageList(void)
{
  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  InitView((View*)&pageList, &bounds, PageListDraw, PageListInput, PageListActivate, nil);
  pageList.asView.shown = PageListShown;
  pageList.pages = 0;
  pageList.curPage = 0;

  // the page list is the root and always showing, so it observes permanently
  ObserveStat(HashStr("HP"), ShellStatChanged, &pageList);
  ObserveStat(HashStr("TmpHP"), ShellStatChanged, &pageList);
  ObserveStat(HashStr("MaxHP"), ShellStatChanged, &pageList);
  ObserveStat(HashStr("AC"), ShellStatChanged, &pageList);

  InitActionMenu();
}

void AddPage(View *page)
{
  VecPush(pageList.pages, page);
}

void SelectPage(u32 pageNum)
{
  u32 oldPage = pageList.curPage;
  pageList.curPage = pageNum;
  ActivateView(pageList.pages[oldPage], false);
  ShownView(pageList.pages[oldPage], false);
  ShownView(pageList.pages[pageNum], true);
  ActivateView(pageList.pages[pageNum], true);
  RedrawPage();
}

View *GetPageList(void)
{
  return &pageList.asView;
}

bool PageIsCurrent(View *page)
{
  if (VecCount(pageList.pages) == 0) return false;
  return pageList.pages[pageList.curPage] == page;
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

  Rect titleBarRect = {0, 0, SCREEN_W, LineHeight() + 2};
  if (!RectVisible(&titleBarRect)) return;

  Rect bgRect = titleBarRect;
  bgRect.bottom -= 2;
  FillRect(&bgRect, DK_GRAY);

  PenSize(1, 2);
  SetColor(RGB(40,56,40));

  MoveTo(0, info.ascent+info.descent);
  LineTo(SCREEN_W-1, info.ascent+info.descent);
  PenSize(1, 1);

  SetColor(WHITE);
  MoveTo(10, info.ascent);
  Print(title);

  char numStr[16] = {0};
  i32 hp = StatValue("HP") + StatValue("TmpHP");  // temporary HP on top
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

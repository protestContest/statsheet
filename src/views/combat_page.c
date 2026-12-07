#include "kit.h"
#include "sprite.h"
#include "combat.h"
#include "stats.h"
#include "ui.h"
#include "views.h"

/*
The Combat page (model.md "The Combat page"): in combat it sits between
Features and Effects. Under the header, a rail like creation's: between turns
Start Turn, Defend, React, End Combat; during a turn the turn's rows
(Movement, Action, Bonus Action, the cards' turn.rows, End Turn), checked as
they're used. The right column shows the list the rail's selected row opens,
following the cursor; [A] or [Right] moves into it, [B] or [Left] comes back,
and a pick that goes ahead returns to the rail. A used row asks Take another
or Mark unused first.
*/

#define cursorTile 512
#define railGutter 22  // the cursor, then the check, then the labels
#define railPad    6
#define railEdge   3
#define listGutter 14
#define listPad    6
#define topPad     4

enum { ROW_START, ROW_DEFEND, ROW_REACT, ROW_END, NUM_BETWEEN };
static char *betweenLabels[NUM_BETWEEN] = {"Start Turn", "Defend", "React", "End Combat"};

typedef struct {
  View asView;
  u32 railSel;
  bool inList;       // the right column has the cursor
  bool again;        // the list was opened by Take another
  CombatList list;   // the right column: what the rail's row opens
  u32 listSel, listOffset;
  u32 shown;         // what the rail and the list showed when last painted (Contents)
  u32 cursorSprite;
  bool added;        // in the page list
  bool inited;
} CombatPage;

static CombatPage combatPage;
static SpriteDef cursorDef = { SpriteSize8x8, 0, 0, 1, {cursorTile} };

static bool Turn(void) { return TurnOpen(); }
static u32 NumRail(void) { return Turn() ? NumTurnRows() : NUM_BETWEEN; }
static char *RailLabel(u32 i) { return Turn() ? TurnRowLabel(i) : betweenLabels[i]; }
static char *RailDetail(u32 i) { return Turn() ? TurnRowDetail(i) : nil; }
static bool RailDone(u32 i) { return Turn() && TurnRowDone(i); }

static i16 Top(void) { return (i16)(LineHeight() + 2); }
static i16 RailPitch(void) { return (i16)(LineHeight() + 4); }
static i16 RailRowTop(u32 i) { return (i16)(Top() + topPad + (i16)i*RailPitch()); }

// fitted to the widest row of either rail (the turn's with their details),
// so it holds still between them
static i16 RailWidth(void)
{
  i16 w = 0;
  for (u32 i = 0; i < NUM_BETWEEN; i++) w = Max(w, (i16)TextWidth(betweenLabels[i]));
  for (u32 i = 0; i < NumTurnRows(); i++) {
    char *d = TurnRowDetail(i);
    w = Max(w, (i16)(TextWidth(TurnRowLabel(i)) + (d ? 10 + TextWidth(d) : 0)));
  }
  return (i16)Min(railGutter + w + railPad + railEdge, 130);
}

// the list the rail's row opens: kind, and an extra row's index
static u32 RailList(u32 i, u32 *extra)
{
  *extra = 0;
  if (Turn()) return TurnRowList(i, extra);
  return i == ROW_DEFEND ? LIST_DEFEND : i == ROW_REACT ? LIST_REACT : LIST_NONE;
}

static void RebuildList(CombatPage *p)
{
  FreeCombatList(&p->list);
  u32 extra, kind = RailList(p->railSel, &extra);
  if (kind != LIST_NONE) BuildCombatList(&p->list, kind, extra);
  else p->list.kind = LIST_NONE;
  u32 n = VecCount(p->list.items);
  if (p->listSel >= n) p->listSel = n ? n - 1 : 0;
}

// what changed anywhere (a cast from the spellbook spends the Action)
static void Refresh(CombatPage *p)
{
  RefreshTurnRows();
  if (p->railSel >= NumRail()) p->railSel = NumRail() - 1;
  RebuildList(p);
}

static i16 ListLeft(void) { return RailWidth(); }
static i16 ListRowTop(u32 row) { return (i16)(Top() + topPad + (i16)row*LineHeight()); }
static u32 ListVisible(void) { return (u32)((SCREEN_H - Top() - 2*topPad)/LineHeight()); }
static bool ListScrolls(CombatPage *p) { return VecCount(p->list.items) > ListVisible(); }
static i16 ListRight(CombatPage *p) { return SCREEN_W - (ListScrolls(p) ? SCROLL_BAR_WIDTH : 0); }

static void PlaceCursor(CombatPage *p)
{
  i16 y;
  i16 x;
  if (p->inList) {
    x = ListLeft() + 3;
    y = ListRowTop(p->listSel - p->listOffset);
  } else {
    x = 2;
    y = RailRowTop(p->railSel);
  }
  PlaceSprite(p->cursorSprite, x, y + (LineHeight() - 8)/2 + 1);
  ShowSprite(p->cursorSprite);
}

static void DrawRail(CombatPage *p)
{
  FontInfo info;
  GetFontInfo(&info);
  i16 rw = RailWidth();
  Rect rail = {0, Top(), (i16)(rw - railEdge), SCREEN_H};
  FillRect(&rail, WIN_BG);
  // the right border, as creation's rail: the mid tone, then two dark lines
  Rect edge = {(i16)(rw - railEdge), Top(), (i16)(rw - railEdge + 1), SCREEN_H};
  FillRect(&edge, RGB(90,90,90));
  edge.left += 1;
  edge.right = rw;
  FillRect(&edge, RGB(48,48,48));
  for (u32 i = 0; i < NumRail(); i++) {
    DrawListRow(railGutter, rw - railEdge - railPad, RailRowTop(i) + info.ascent,
        RailLabel(i), RailDetail(i), false, RailDone(i));
  }
}

// the scroll bar: the right edge, flush with the title bar and the screen
static void DrawBar(CombatPage *p)
{
  if (!ListScrolls(p)) return;
  Rect bar = {ListRight(p), Top(), SCREEN_W, SCREEN_H};
  DrawListScrollbar(&bar, VecCount(p->list.items), ListVisible(), p->listOffset);
}

static void DrawList(CombatPage *p)
{
  FontInfo info;
  GetFontInfo(&info);
  Rect area = {ListLeft(), Top(), SCREEN_W, SCREEN_H};
  FillRect(&area, BG);
  u32 n = VecCount(p->list.items);
  i16 right = ListRight(p) - listPad;
  u32 last = Min(p->listOffset + ListVisible(), n);
  for (u32 i = p->listOffset; i < last; i++) {
    MenuItem *m = &p->list.items[i];
    Rect row = {area.left, ListRowTop(i - p->listOffset), area.right, ListRowTop(i - p->listOffset + 1)};
    if (!RectVisible(&row)) continue;
    DrawListRow(ListLeft() + listGutter, right, ListRowTop(i - p->listOffset) + info.ascent,
        m->label, m->detail, m->disabled, false);
  }
  DrawBar(p);
}

static void CombatPageDraw(View *view)
{
  CombatPage *p = (CombatPage*)view;
  DrawPageShell("Combat");
  DrawRail(p);
  DrawList(p);
}

static u32 Mix(u32 h, u32 n) { return h*33 + n; }

// a hash of everything the rail and the list show
static u32 Contents(CombatPage *p)
{
  u32 h = Mix(NumRail(), Turn());
  for (u32 i = 0; i < NumRail(); i++) {
    char *d = RailDetail(i);
    h = Mix(Mix(Mix(h, HashStr(RailLabel(i))), d ? HashStr(d) : 0), RailDone(i));
  }
  for (u32 i = 0; i < VecCount(p->list.items); i++) {
    MenuItem *m = &p->list.items[i];
    h = Mix(Mix(Mix(h, HashStr(m->label)), m->detail ? HashStr(m->detail) : 0), m->disabled);
  }
  return Mix(h, p->listOffset);
}

// repaints what's under the title bar, only when what it shows changed
static void Repaint(CombatPage *p)
{
  u32 now = Contents(p);
  if (now != p->shown) {
    Rect r = {0, Top(), SCREEN_W, SCREEN_H};
    InvalRect(&r);
  }
  p->shown = now;
  PlaceCursor(p);
}

// the list alone (the rail's cursor moved to another row)
static void RepaintList(CombatPage *p)
{
  u32 now = Contents(p);
  if (now != p->shown) {
    Rect r = {ListLeft(), Top(), SCREEN_W, SCREEN_H};
    InvalRect(&r);
  }
  p->shown = now;
  PlaceCursor(p);
}

// the list's rows scroll as pixels, the exposed ones repainted
static void MoveListSel(CombatPage *p, u32 sel)
{
  u32 old = p->listOffset;
  p->listSel = sel;
  if (sel < p->listOffset) p->listOffset = sel;
  if (sel >= p->listOffset + ListVisible()) p->listOffset = sel - ListVisible() + 1;
  if (p->listOffset != old) {
    Rect rows = {ListLeft(), ListRowTop(0), ListRight(p), ListRowTop(ListVisible())};
    ScrollRect(&rows, 0, (i16)(((i32)old - (i32)p->listOffset)*LineHeight()));
    UpdateScreen();
    DrawBar(p);
    p->shown = Contents(p);
  }
  PlaceCursor(p);
}

// a used row: Take another (the DM granted one) or Mark unused; true to
// take it
static bool TakeAgain(u32 row)
{
  MenuItem items[2] = {{.label = "Take another"}, {.label = "Mark unused"}};
  Menu menu;
  InitMenu(&menu, items, 2);
  i32 pick = RunMenu(&menu);
  if (pick == 1) SetTurnRowDone(row, false);
  return pick == 0;
}

static void EnterList(CombatPage *p, bool again)
{
  if (!VecCount(p->list.items)) return;
  p->inList = true;
  p->again = again;
  p->listSel = 0;
  p->listOffset = 0;
  Repaint(p);
}

// [A] on the rail
static void RailPress(CombatPage *p)
{
  u32 i = p->railSel;
  u32 extra;
  bool hasList = RailList(i, &extra) != LIST_NONE;
  if (!Turn()) {
    if (i == ROW_START) {
      StartTurn();
      p->railSel = 0;
    } else if (i == ROW_END) {
      EndCombat();
      SyncCombatPage();
      return;
    } else {
      EnterList(p, false);
      return;
    }
  } else if (i == 0) {
    SetTurnRowDone(0, !TurnRowDone(0));
  } else if (i == NumTurnRows() - 1) {
    EndTurn();
    p->railSel = ROW_START;
  } else if (hasList) {
    if (!TurnRowDone(i)) {
      EnterList(p, false);
      return;
    }
    if (TakeAgain(i)) {
      Refresh(p);
      EnterList(p, true);
      return;
    }
  }
  Refresh(p);
  Repaint(p);
}

// [A] on the list: the pick runs from a list the page no longer holds, since
// the flows it opens refresh the page as they close
static void ListPress(CombatPage *p)
{
  if (p->listSel >= VecCount(p->list.items) || p->list.items[p->listSel].disabled) return;
  CombatList l = p->list;
  p->list = (CombatList){.kind = LIST_NONE};
  RebuildList(p);  // its own copy to show meanwhile
  bool done = PickCombatList(&l, p->listSel, p->again);
  FreeCombatList(&l);
  if (!InCombat()) {  // a flow ended combat
    SyncCombatPage();
    return;
  }
  if (done) p->inList = false;
  u32 keep = p->listSel;
  Refresh(p);
  if (p->inList && keep < VecCount(p->list.items)) p->listSel = keep;
  if (p->inList && !VecCount(p->list.items)) p->inList = false;
  Repaint(p);
}

static bool CombatPageInput(View *view, u16 input)
{
  CombatPage *p = (CombatPage*)view;
  if (p->inList) {
    u32 n = VecCount(p->list.items);
    if (KeyFired(BTN_UP) && n) {
      if (p->listSel > 0) MoveListSel(p, p->listSel - 1);
      else if (KeyPressed(BTN_UP)) MoveListSel(p, n - 1);
    }
    if (KeyFired(BTN_DOWN) && n) {
      if (p->listSel + 1 < n) MoveListSel(p, p->listSel + 1);
      else if (KeyPressed(BTN_DOWN)) MoveListSel(p, 0);
    }
    if (KeyPressed(BTN_SELECT) && p->listSel < n) ShowCombatRow(&p->list, p->listSel);
    else if (KeyPressed(BTN_A)) ListPress(p);
    else if (KeyPressed(BTN_B) || KeyPressed(BTN_LEFT)) {
      p->inList = false;
      Repaint(p);
    }
    return false;
  }
  u32 n = NumRail();
  u32 sel = p->railSel;
  if (KeyFired(BTN_UP)) {
    if (sel > 0) sel--;
    else if (KeyPressed(BTN_UP)) sel = n - 1;
  }
  if (KeyFired(BTN_DOWN)) {
    if (sel + 1 < n) sel++;
    else if (KeyPressed(BTN_DOWN)) sel = 0;
  }
  if (sel != p->railSel) {
    p->railSel = sel;
    p->listSel = p->listOffset = 0;
    RebuildList(p);
    RepaintList(p);
  }
  u32 extra;
  bool hasList = RailList(p->railSel, &extra) != LIST_NONE;
  if (KeyPressed(BTN_A) || (KeyPressed(BTN_RIGHT) && hasList)) RailPress(p);
  return false;
}

static void CombatPageActivate(View *view, bool active)
{
  CombatPage *p = (CombatPage*)view;
  if (!active) {
    HideSprite(p->cursorSprite);
    return;
  }
  // the turn and the lists change from anywhere (a cast, the Start menu)
  Refresh(p);
  if (p->inList && !VecCount(p->list.items)) p->inList = false;
  if (p->listSel >= p->listOffset + ListVisible()) p->listOffset = 0;
  Repaint(p);
}

static void InitCombatPage(CombatPage *p)
{
  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  InitView(&p->asView, &bounds, CombatPageDraw, CombatPageInput, CombatPageActivate, nil);
  p->cursorSprite = NewSprite(&cursorDef);
  p->list.kind = LIST_NONE;
  p->inited = true;
}

/*
The page is there exactly while the character is in combat: it arrives
after Features as combat begins, and leaves for the Effects page (the page
after it) as combat ends.
*/
void SyncCombatPage(void)
{
  CombatPage *p = &combatPage;
  if (InCombat() == p->added) return;
  if (!p->inited) InitCombatPage(p);
  p->added = InCombat();
  if (p->added) {
    p->railSel = ROW_START;
    p->inList = false;
    RebuildList(p);
    InsertPage(1, &p->asView);
  } else {
    p->inList = false;
    FreeCombatList(&p->list);
    p->list.kind = LIST_NONE;
    RemovePage(&p->asView);
  }
}

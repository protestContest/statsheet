#include "views.h"
#include "kit.h"
#include "sprite.h"
#include "stats.h"
#include "card.h"
#include "gear.h"
#include "item.h"

#define cursorTile  512
#define cellMargin  10

static SpriteDef cursorDef = {
  SpriteSize8x8,
  0,  // static sheet palette bank
  0,  // no animation
  1,
  {cursorTile}
};

/*
The page is a grid of CELLS grouped into visual rows: a cell pairs a drawn
view (its bounds are the cursor target) with the editor [A] runs — a
numeric editor (EditStatView) or an enumerated selector (SelectView: the
hit-die type, a proficiency tier). The cursor walks cells: [Left]/[Right]
within the row, [Up]/[Down] to the nearest cell of the neighboring row by
x-center. Rows are the sheet's blocks — identity, health, attacks, spell
slots as used/max pairs, abilities as score + modifier + save tier,
skills with their tier — separated by half-line gaps.
*/

typedef struct StatCell {
  View *view;        // drawn; bounds = cursor target
  View *editor;      // run on [A] (the num view or the selector); nil: read-only
  u16 row;
  bool toggle;       // an on/off stat: [A] flips it
  char *statName;    // observed for repaint
  char *statName2;   // second observed stat (a selector's Exp flag), or nil
} StatCell;

// a labeled selector: EditStatView's shape with a SelectView inside
typedef struct {
  View asView;
  SelectView sel;
  char *label;
} SelStatView;

static void DrawSelStatView(View *view)
{
  SelStatView *v = (SelStatView*)view;
  FontInfo info;
  GetFontInfo(&info);

  MoveTo(view->bounds.left, view->bounds.top + info.ascent);
  SetColor(BLACK);
  Print(v->label);
  DrawView((View*)&v->sel);
}

static StatPage *statPage = 0;  // the single instance, for observer callbacks

/*
Each cell observes its stat(s) while the page is shown: when the value
changes — directly, through a dependent recalculation, or from a hook's
^SetStat — the cell invalidates its on-screen rect so the next update repaints
it, even under an open dialog. Observation follows shown/hidden, not
activation: a page under a modal is still showing, so a modal's
deactivation leaves observers attached (see StatPageActivate).
*/
static void StatChanged(void *ctx)
{
  StatCell *cell = (StatCell*)ctx;
  StatPage *page = statPage;
  if (!page) return;

  Rect r = cell->view->bounds;  // content coordinates
  Rect *sb = &page->scroll.asView.bounds;
  OffsetRect(&r, sb->left, sb->top - page->scroll.offset);
  if (r.bottom <= sb->top || r.top >= sb->bottom) return;
  r.top = Max(r.top, sb->top);
  r.bottom = Min(r.bottom, sb->bottom);
  InvalRect(&r);
}

static Rect *SelectedBounds(StatPage *page)
{
  return &page->cells[page->selected].view->bounds;
}

// Sprites position in screen coordinates, so translate out of content space.
static void PlaceCursor(StatPage *page)
{
  Rect r = *SelectedBounds(page);
  Rect *sb = &page->scroll.asView.bounds;
  OffsetRect(&r, sb->left, sb->top - page->scroll.offset);

  i16 rowHeight = r.bottom - r.top;
  PlaceSprite(page->cursorSprite, r.left - cellMargin, r.top + (rowHeight - 8)/2 + 1);
}

static void MoveSelection(StatPage *page, u32 selected)
{
  page->selected = selected;
  Rect r = *SelectedBounds(page);
  r.top -= 4;     // inflate by the content padding: keep a sliver of the
  r.bottom += 4;  // neighboring row in view past the selection
  ScrollToVisible(&page->scroll, &r);
  PlaceCursor(page);
}

static i16 CellCenter(StatCell *cell)
{
  Rect *b = &cell->view->bounds;
  return (i16)((b->left + b->right)/2);
}

// the cell in `row` whose x-center is nearest to x
static i32 NearestInRow(StatPage *page, u32 row, i16 x)
{
  i32 best = -1;
  i16 bestDist = 0;
  for (u32 i = 0; i < VecCount(page->cells); i++) {
    if (page->cells[i].row != row) continue;
    i16 d = CellCenter(&page->cells[i]) - x;
    if (d < 0) d = -d;
    if (best < 0 || d < bestDist) {
      best = (i32)i;
      bestDist = d;
    }
  }
  return best;
}

static u32 MaxRow(StatPage *page)
{
  u32 max = 0;
  for (u32 i = 0; i < VecCount(page->cells); i++) {
    if (page->cells[i].row > max) max = page->cells[i].row;
  }
  return max;
}

// the neighboring cell within the row: dir -1 left, +1 right; -1 when none
static i32 RowNeighbor(StatPage *page, u32 sel, i32 dir)
{
  StatCell *cur = &page->cells[sel];
  i16 x = CellCenter(cur);
  i32 best = -1;
  i16 bestDist = 0;
  for (u32 i = 0; i < VecCount(page->cells); i++) {
    if (i == sel || page->cells[i].row != cur->row) continue;
    i16 d = CellCenter(&page->cells[i]) - x;
    if (dir < 0 ? d >= 0 : d <= 0) continue;
    if (d < 0) d = -d;
    if (best < 0 || d < bestDist) {
      best = (i32)i;
      bestDist = d;
    }
  }
  return best;
}

static void StatGridDraw(View *view)
{
  StatGrid *grid = (StatGrid*)view;
  StatPage *page = grid->page;

  for (u32 i = 0; i < VecCount(page->headers); i++) {
    if (RectVisible(&page->headers[i]->bounds)) DrawView(page->headers[i]);
  }
  for (u32 i = 0; i < VecCount(page->cells); i++) {
    View *cell = page->cells[i].view;
    if (RectVisible(&cell->bounds)) DrawView(cell);
  }
}

static void StatPageDraw(View *view)
{
  StatPage *page = (StatPage*)view;
  DrawPageShell(page->title);
  DrawView((View*)&page->scroll);
}

// the modal edit runs outside the scroll draw context, so give the editor
// screen bounds for the duration, then repaint its area in content space
static void RunCellEditor(StatPage *page, StatCell *cell)
{
  View *editor = cell->editor;
  Rect *sb = &page->scroll.asView.bounds;
  Rect saved = editor->bounds;
  OffsetRect(&editor->bounds, sb->left, sb->top - page->scroll.offset);
  Run(editor);
  // Run's pop repaint ran while the editor still had screen bounds, so it
  // drew double-translated; repaint its area now that the content bounds
  // are back (commits also repaint via the stat observers)
  Rect hole = editor->bounds;
  editor->bounds = saved;
  InvalRect(&hole);
  // for a bare selector the editor IS the cell view, so the pop's
  // reactivation placed the cursor from the still-translated bounds —
  // re-place now that content coordinates are back
  PlaceCursor(page);
}

static bool StatPageInput(View *view, u16 input)
{
  StatPage *page = (StatPage*)view;
  u32 count = VecCount(page->cells);
  if (count == 0) return false;

  u32 sel = page->selected;
  StatCell *cur = &page->cells[sel];
  i16 x = CellCenter(cur);

  // autokey stops at the ends; wrapping around takes a fresh press
  if (KeyFired(BTN_UP)) {
    if (cur->row > 0) {
      MoveSelection(page, (u32)NearestInRow(page, cur->row - 1, x));
    } else if (KeyPressed(BTN_UP)) {
      MoveSelection(page, (u32)NearestInRow(page, MaxRow(page), x));
    }
  }
  if (KeyFired(BTN_DOWN)) {
    if (cur->row < MaxRow(page)) {
      MoveSelection(page, (u32)NearestInRow(page, cur->row + 1, x));
    } else if (KeyPressed(BTN_DOWN)) {
      MoveSelection(page, (u32)NearestInRow(page, 0, x));
    }
  }
  if (KeyPressed(BTN_LEFT)) {
    i32 next = RowNeighbor(page, sel, -1);
    if (next >= 0) MoveSelection(page, (u32)next);
  }
  if (KeyPressed(BTN_RIGHT)) {
    i32 next = RowNeighbor(page, sel, 1);
    if (next >= 0) MoveSelection(page, (u32)next);
  }
  if (KeyPressed(BTN_A)) {
    StatCell *cell = &page->cells[page->selected];
    if (cell->toggle) {
      Stat *s = GetStat(cell->statName);
      UpdateStat(s, StatEffective(s) > 0 ? 0 : 1);
    } else if (cell->editor) {
      RunCellEditor(page, cell);
    }
  }
  return false;
}

// cells observe their stats while the page is shown; the shown/hidden
// transition fires exactly once per visibility change, so no flag needed
static void StatPageShown(View *view, bool shown)
{
  StatPage *page = (StatPage*)view;
  for (u32 i = 0; i < VecCount(page->cells); i++) {
    StatCell *cell = &page->cells[i];
    if (shown) {
      ObserveStat(HashStr(cell->statName), StatChanged, cell);
      if (cell->statName2) ObserveStat(HashStr(cell->statName2), StatChanged, cell);
    } else {
      UnobserveStat(HashStr(cell->statName), cell);
      if (cell->statName2) UnobserveStat(HashStr(cell->statName2), cell);
    }
  }
}

static void StatPageActivate(View *view, bool active)
{
  StatPage *page = (StatPage*)view;

  if (active && VecCount(page->cells) > 0) {
    PlaceCursor(page);
    ShowSprite(page->cursorSprite);
  } else {
    HideSprite(page->cursorSprite);
  }
}

// selector plumbing --------------------------------------------------------

// a stat-backed selector (the hit-die type): data is the stat name
static i32 SelStatGet(View *view)
{
  SelectView *sv = (SelectView*)view;
  Stat *stat = GetStat((char*)sv->data);
  return stat->value + stat->adj;
}

static void SelStatSet(View *view, i32 value)
{
  SelectView *sv = (SelectView*)view;
  UpdateStat(GetStat((char*)sv->data), value);
}

// a proficiency selector: data is a (Prof, Exp) stat-name pair; the value
// is the tier — 0 none, 1 proficient, 2 expertise (Prof and Exp both set,
// matching the formulas' Prof PB * + Exp PB * + shape)
typedef struct {
  char *prof;
  char *exp;
} ProfPair;

static i32 ProfGet(View *view)
{
  SelectView *sv = (SelectView*)view;
  ProfPair *pair = (ProfPair*)sv->data;
  Stat *exp = GetStat(pair->exp);
  if (exp->value + exp->adj > 0) return 2;
  Stat *prof = GetStat(pair->prof);
  return prof->value + prof->adj > 0 ? 1 : 0;
}

static void ProfSet(View *view, i32 value)
{
  SelectView *sv = (SelectView*)view;
  ProfPair *pair = (ProfPair*)sv->data;
  UpdateStat(GetStat(pair->prof), value >= 1 ? 1 : 0);
  UpdateStat(GetStat(pair->exp), value == 2 ? 1 : 0);
}

static const SelectOption dieOptions[] = {
  {"-", 0}, {"d4", 4}, {"d6", 6}, {"d8", 8}, {"d10", 10}, {"d12", 12},
};

static const SelectOption profOptions[] = {
  {"-", 0}, {"P", 1}, {"E", 2},
};

// builders -----------------------------------------------------------------

// an on/off stat's cell: its label and a box, checked while it's above 0
typedef struct {
  View asView;
  char *label;
  char *stat;
} CheckStatView;

static void DrawCheckStatView(View *view)
{
  CheckStatView *v = (CheckStatView*)view;
  FontInfo info;
  GetFontInfo(&info);
  SetColor(BLACK);
  MoveTo(view->bounds.left, view->bounds.top + info.ascent);
  Print(v->label);
  i16 sz = LineHeight() - 4;
  Rect box;
  SetRect(&box, view->bounds.right - sz - 2, view->bounds.top + 2, view->bounds.right - 2,
      view->bounds.top + 2 + sz);
  SetBackground(WIN_BG);
  EraseRect(&box);
  FrameRect(&box);
  if (StatValue(v->stat) > 0) {
    MoveTo(box.left + 1, box.top + 1); LineTo(box.right - 2, box.bottom - 2);
    MoveTo(box.right - 2, box.top + 1); LineTo(box.left + 1, box.bottom - 2);
  }
}

// a name-valued stat (Class, Species, the spellcasting ability): read-only
typedef struct {
  View asView;
  char *label;
  char *stat;
} TextStatView;

static void DrawTextStatView(View *view)
{
  TextStatView *v = (TextStatView*)view;
  FontInfo info;
  GetFontInfo(&info);
  SetColor(BLACK);
  MoveTo(view->bounds.left, view->bounds.top + info.ascent);
  Print(v->label);
  i32 value = StatValue(v->stat);
  char *text = value ? LookupString((u32)value) : nil;
  if (!text) text = "-";
  MoveTo(view->bounds.right - (i16)TextWidth(text) - 2, view->bounds.top + info.ascent);
  Print(text);
}

static void AddNumCell(StatPage *page, u32 row, Rect *bounds, char *label,
    char *stat, bool adj, bool signedDisplay)
{
  StatCell cell = {0};
  cell.row = (u16)row;
  cell.statName = stat;
  EditStatView *num = NewEditStatView(label, stat, adj, bounds);
  num->numView.signedDisplay = signedDisplay;
  cell.view = (View*)num;
  cell.editor = (View*)&num->numView;
  VecPush(page->cells, cell);
}

static void AddCheckCell(StatPage *page, u32 row, Rect *bounds, char *label, char *stat)
{
  StatCell cell = {0};
  cell.row = (u16)row;
  cell.statName = stat;
  cell.toggle = true;
  CheckStatView *v = Alloc(sizeof(CheckStatView));
  InitView((View*)v, bounds, DrawCheckStatView, nil, nil, nil);
  v->label = label;
  v->stat = stat;
  cell.view = (View*)v;
  VecPush(page->cells, cell);
}

static void AddTextCell(StatPage *page, u32 row, Rect *bounds, char *label, char *stat)
{
  StatCell cell = {0};
  cell.row = (u16)row;
  cell.statName = stat;
  TextStatView *v = Alloc(sizeof(TextStatView));
  InitView((View*)v, bounds, DrawTextStatView, nil, nil, nil);
  v->label = label;
  v->stat = stat;
  cell.view = (View*)v;
  VecPush(page->cells, cell);
}

static SelectView *NewSelCell(StatPage *page, u32 row, Rect *bounds,
    GetNumFn get, SetNumFn set, void *data, char *stat, char *stat2,
    const SelectOption *options, i16 numOptions)
{
  StatCell cell = {0};
  cell.row = (u16)row;
  cell.statName = stat;
  cell.statName2 = stat2;
  SelectView *sel = Alloc(sizeof(SelectView));
  InitSelectView(sel, bounds, options, numOptions);
  sel->getValue = get;
  sel->setValue = set;
  sel->data = data;
  cell.view = (View*)sel;
  cell.editor = (View*)sel;
  VecPush(page->cells, cell);
  return sel;
}

// a labeled selector cell: the wrapper draws the label, [A] runs the
// selector inside (right-aligned like a num cell's editor)
static void AddLabeledSelCell(StatPage *page, u32 row, Rect *bounds,
    char *label, i16 selWidth,
    GetNumFn get, SetNumFn set, void *data, char *stat, char *stat2,
    const SelectOption *options, i16 numOptions)
{
  StatCell cell = {0};
  cell.row = (u16)row;
  cell.statName = stat;
  cell.statName2 = stat2;
  SelStatView *v = Alloc(sizeof(SelStatView));
  InitView((View*)v, bounds, DrawSelStatView, nil, nil, nil);
  v->label = label;
  Rect selBounds = *bounds;
  selBounds.left = selBounds.right - selWidth;
  InitSelectView(&v->sel, &selBounds, options, numOptions);
  v->sel.getValue = get;
  v->sel.setValue = set;
  v->sel.data = data;
  cell.view = (View*)v;
  cell.editor = (View*)&v->sel;
  VecPush(page->cells, cell);
}

// the (Prof, Exp) pairs the selectors point at — static, since the cells
// keep the pointers for the page's lifetime
static ProfPair savePairs[] = {
  {"SaveSTRProf", "SaveSTRExp"}, {"SaveDEXProf", "SaveDEXExp"},
  {"SaveCONProf", "SaveCONExp"}, {"SaveINTProf", "SaveINTExp"},
  {"SaveWISProf", "SaveWISExp"}, {"SaveCHAProf", "SaveCHAExp"},
};

static ProfPair skillPairs[] = {
  {"AcrobaticsProf", "AcrobaticsExp"},
  {"AnimalHandlingProf", "AnimalHandlingExp"},
  {"ArcanaProf", "ArcanaExp"},
  {"AthleticsProf", "AthleticsExp"},
  {"DeceptionProf", "DeceptionExp"},
  {"HistoryProf", "HistoryExp"},
  {"InsightProf", "InsightExp"},
  {"IntimidationProf", "IntimidationExp"},
  {"InvestigationProf", "InvestigationExp"},
  {"MedicineProf", "MedicineExp"},
  {"NatureProf", "NatureExp"},
  {"PerceptionProf", "PerceptionExp"},
  {"PerformanceProf", "PerformanceExp"},
  {"PersuasionProf", "PersuasionExp"},
  {"ReligionProf", "ReligionExp"},
  {"SleightOfHandProf", "SleightOfHandExp"},
  {"StealthProf", "StealthExp"},
  {"SurvivalProf", "SurvivalExp"},
};

/*
The layout: sections (design.md "The stats page"), each a header label, then
its cells flowing two to a row; a cell too wide for half the row (a long
tool name with its box) takes the whole row. The builder's state is the
next cell's place.
*/
typedef struct {
  StatPage *page;
  i16 y;
  u32 row;
  i16 col;     // 0 or 1: the next cell's column
  i16 pairW;   // a column's width
  i16 fullW;   // a full row's width
} Layout;

static i16 Col(Layout *l, i16 i) { return cellMargin + i*(l->pairW + cellMargin); }

static void EndRow(Layout *l)
{
  if (l->col == 0) return;
  l->col = 0;
  l->y += LineHeight();
  l->row++;
}

static void Header(Layout *l, char *text)
{
  EndRow(l);
  l->y += LineHeight()/2;
  LabelView *v = NewLabelView(text);
  SetRect(&v->asView.bounds, cellMargin - 6, l->y, cellMargin + l->fullW, l->y + LineHeight());
  VecPush(l->page->headers, (View*)v);
  l->y += LineHeight();
}

// the next cell's bounds: half a row, or a whole one when `wide`
static void Place(Layout *l, bool wide, Rect *r)
{
  if (wide) EndRow(l);
  SetRect(r, Col(l, l->col), l->y, Col(l, l->col) + (wide ? l->fullW : l->pairW), l->y + LineHeight());
  if (wide || l->col == 1) {
    l->col = 0;
    l->y += LineHeight();
    l->row++;
  } else {
    l->col = 1;
  }
}

static bool Derived(char *stat) { return GetStat(stat)->numDeps > 0; }

// a number: derived stats edit as an adjustment on their formula, the rest
// as the value itself
static void Num(Layout *l, char *label, char *stat, bool sign)
{
  Rect r;
  u32 row = l->row;
  Place(l, false, &r);
  AddNumCell(l->page, row, &r, label, stat, Derived(stat), sign);
}

static void Check(Layout *l, char *label, char *stat)
{
  Rect r;
  bool wide = (i16)TextWidth(label) + LineHeight() + 4 > l->pairW;
  u32 row = wide && l->col ? l->row + 1 : l->row;
  Place(l, wide, &r);
  AddCheckCell(l->page, row, &r, label, stat);
}

static void Text(Layout *l, char *label, char *stat)
{
  Rect r;
  u32 row = l->col ? l->row + 1 : l->row;
  Place(l, true, &r);
  AddTextCell(l->page, row, &r, label, stat);
}

// "Leatherworker's Tools" -> LeatherworkersToolsProf: a card's name with
// spaces, apostrophes and hyphens removed, plus the suffix
static char *StatFromName(char *name, char *suffix)
{
  char buf[48];
  u32 k = 0;
  for (char *c = name; *c && k < sizeof buf - 12; c++) {
    if (*c != ' ' && *c != '\'' && *c != '-') buf[k++] = *c;
  }
  char *end = StrAppend(buf + k, buf + sizeof buf - 1, suffix);
  return GetString(InternString(buf, (u32)(end - buf)));
}

// the weapon masteries: one per weapon card with a mastery property
static void Masteries(Layout *l)
{
  for (u32 i = 0; i < NumCardsOfType('I'); i++) {
    Card *c = CardOfTypeAt('I', i);
    WeaponData w;
    if (!WeaponDataOf(c, &w) || !w.mastery) continue;
    char *stat = StatFromName(GetString(c->id), "Mastery");
    if (StatExists(stat)) Check(l, GetString(c->id), stat);
  }
}

// the tools: one per tool card, or per variant for a tool with variants
static void Tools(Layout *l)
{
  for (u32 i = 0; i < NumCardsOfType('I'); i++) {
    Card *c = CardOfTypeAt('I', i);
    if (!ItemIsTool(c)) continue;
    u32 n = 0;
    i32 *variants = CardList(c, HashStr("variants"), &n);
    if (!n) {
      char *stat = StatFromName(GetString(c->id), "Prof");
      if (StatExists(stat)) Check(l, GetString(c->id), stat);
    }
    for (u32 k = 0; k < n; k++) {
      char *name = GetString((u32)variants[k]);
      char *stat = StatFromName(name, "Prof");
      if (StatExists(stat)) Check(l, name, stat);
    }
  }
}

void InitStatPage(StatPage *page)
{
  i16 lineHeight = LineHeight();
  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  statPage = page;
  InitView(&page->asView, &bounds, StatPageDraw, StatPageInput, StatPageActivate, nil);
  page->asView.shown = StatPageShown;
  page->title = "Stats";
  page->cells = 0;
  page->headers = 0;
  page->selected = 0;
  page->cursorSprite = NewSprite(&cursorDef);
  page->grid.page = page;

  i16 W = SCREEN_W - SCROLL_BAR_WIDTH;
  i16 pairW = (W - 3*cellMargin)/2;
  Layout lay = {page, 0, 0, 0, pairW, (i16)(W - 2*cellMargin)};
  Layout *l = &lay;
  Rect r;

  // adj (see NewEditStatView): stats with a constant base edit as totals;
  // derived stats edit as adjustments on top of their calculated value

  Header(l, "Character");
  Num(l, "Level", "Level", false);
  Num(l, "Prof Bonus", "PB", true);
  Num(l, "Gold", "Gold", false);
  Check(l, "Inspiration", "HeroicInspiration");
  Text(l, "Class", "Class");
  Text(l, "Subclass", "Subclass");
  Text(l, "Species", "Species");
  Text(l, "Background", "Background");

  Header(l, "Health");
  Num(l, "HP", "HP", false);
  Num(l, "Max HP", "MaxHP", false);
  Num(l, "Temp HP", "TmpHP", false);
  Num(l, "Hit Dice", "NumHitDie", false);
  Place(l, false, &r);
  AddLabeledSelCell(page, l->col ? l->row : l->row - 1, &r, "Hit Die", 26,
      SelStatGet, SelStatSet, "HitDieType", "HitDieType", nil,
      dieOptions, (i16)ArrayCount(dieOptions));
  Num(l, "HP / level", "MaxHPPerLevel", false);
  Num(l, "Max HP bonus", "MaxHPBonus", false);
  Num(l, "Death passes", "DeathPasses", false);
  Num(l, "Death fails", "DeathFails", false);
  Check(l, "Dying", "Dying");

  Header(l, "Defense");
  Num(l, "AC", "AC", false);
  Num(l, "Armor base", "ArmorBase", false);
  Num(l, "DEX cap", "ArmorDexCap", false);
  Num(l, "AC bonus", "ACBonus", true);
  Num(l, "AC floor", "ACFloor", false);
  Num(l, "Armor type", "ArmorType", false);
  Num(l, "Shields", "WieldingShield", false);

  Header(l, "Movement");
  Num(l, "Speed", "Speed", false);
  Num(l, "Speed bonus", "SpeedBonus", true);
  Num(l, "Fly", "FlySpeed", false);
  Num(l, "Climb", "ClimbSpeed", false);
  Num(l, "Swim", "SwimSpeed", false);
  Num(l, "Can't walk", "CantWalk", false);

  // abilities: score, modifier, save tier — two to a row; then each base
  // score and floor
  Header(l, "Abilities");
  EndRow(l);
  struct {char *label; char *score; char *mod;} abl[] = {
    {"STR", "STR", "ModSTR"}, {"DEX", "DEX", "ModDEX"},
    {"CON", "CON", "ModCON"}, {"INT", "INT", "ModINT"},
    {"WIS", "WIS", "ModWIS"}, {"CHA", "CHA", "ModCHA"},
  };
  // the modifier column shares the skills' value column (right edge at
  // pairW - 22), and the score column sits one column-pitch left of it,
  // so the three ability columns read at an even rhythm
  for (u32 i = 0; i < ArrayCount(abl); i++) {
    i16 col = (i16)(i % 2);
    i16 left = Col(l, col);
    SetRect(&r, left, l->y, left + pairW - 44, l->y + lineHeight);
    AddNumCell(page, l->row, &r, abl[i].label, abl[i].score, false, false);
    SetRect(&r, left + pairW - 42, l->y, left + pairW - 22, l->y + lineHeight);
    AddNumCell(page, l->row, &r, "", abl[i].mod, true, true);
    SetRect(&r, left + pairW - 14, l->y, left + pairW, l->y + lineHeight);
    NewSelCell(page, l->row, &r, ProfGet, ProfSet, &savePairs[i],
        savePairs[i].prof, savePairs[i].exp,
        profOptions, (i16)ArrayCount(profOptions));
    if (col == 1) { l->y += lineHeight; l->row++; }
  }
  static char *bases[] = {"STRBase", "DEXBase", "CONBase", "INTBase", "WISBase", "CHABase"};
  static char *floors[] = {"STRFloor", "DEXFloor", "CONFloor", "INTFloor", "WISFloor", "CHAFloor"};
  static char *baseLabels[] = {"STR base", "DEX base", "CON base", "INT base", "WIS base", "CHA base"};
  static char *floorLabels[] = {"STR floor", "DEX floor", "CON floor", "INT floor", "WIS floor", "CHA floor"};
  for (u32 i = 0; i < 6; i++) {
    Num(l, baseLabels[i], bases[i], false);
    Num(l, floorLabels[i], floors[i], false);
  }

  // skills: total + proficiency tier, two to a row
  Header(l, "Skills");
  EndRow(l);
  struct {char *label; char *stat;} skl[] = {
    {"Acrobatics", "Acrobatics"},   {"Animal Hndl", "AnimalHandling"},
    {"Arcana", "Arcana"},           {"Athletics", "Athletics"},
    {"Deception", "Deception"},     {"History", "History"},
    {"Insight", "Insight"},         {"Intimidation", "Intimidation"},
    {"Investig", "Investigation"},  {"Medicine", "Medicine"},
    {"Nature", "Nature"},           {"Perception", "Perception"},
    {"Performance", "Performance"}, {"Persuasion", "Persuasion"},
    {"Religion", "Religion"},       {"Sleight", "SleightOfHand"},
    {"Stealth", "Stealth"},         {"Survival", "Survival"},
  };
  for (u32 i = 0; i < ArrayCount(skl); i++) {
    i16 col = (i16)(i % 2);
    i16 left = Col(l, col);
    SetRect(&r, left, l->y, left + pairW - 22, l->y + lineHeight);
    AddNumCell(page, l->row, &r, skl[i].label, skl[i].stat, true, true);
    SetRect(&r, left + pairW - 14, l->y, left + pairW, l->y + lineHeight);
    NewSelCell(page, l->row, &r, ProfGet, ProfSet, &skillPairs[i],
        skillPairs[i].prof, skillPairs[i].exp,
        profOptions, (i16)ArrayCount(profOptions));
    if (col == 1) { l->y += lineHeight; l->row++; }
  }
  Num(l, "Pasv Percep", "PasvPercep", false);
  Num(l, "Initiative", "Initiative", true);
  Check(l, "Initiative prof", "InitiativeProf");

  Header(l, "Combat");
  Num(l, "Melee Atk", "MeleeAttackMod", true);
  Num(l, "Range Atk", "RangeAttackMod", true);
  Num(l, "Finesse mod", "FinesseMod", true);
  Num(l, "Finesse Atk", "FinesseAttackMod", true);
  Num(l, "Grapple DC", "GrappleDC", false);
  Num(l, "Shove DC", "ShoveDC", false);
  Num(l, "Attacks", "Attacks", false);
  Num(l, "Save bonus", "SaveBonus", true);
  Check(l, "Reaction used", "ReactionUsed");
  Check(l, "Bonus Act used", "BonusActionUsed");

  // spellcasting: the numbers, then slots as used/max per level, two levels
  // to a row (used edits the raw count, max an adjustment on the formula)
  Header(l, "Spellcasting");
  Text(l, "Ability", "SpellAbility");
  Num(l, "Spell Atk", "SpellAttackMod", true);
  Num(l, "Spell DC", "SpellSaveDC", false);
  Num(l, "Spell mod", "SpellMod", true);
  Num(l, "Highest level", "MaxSpellLevel", false);
  Num(l, "Cantrips", "KnownCantrips", false);
  Num(l, "Prepared", "PreparedSpells", false);
  Num(l, "Cantrip dice", "CantripBonus", false);
  EndRow(l);
  static char *slotLabels[9] = {
    "L1 Spells", "L2 Spells", "L3 Spells", "L4 Spells", "L5 Spells",
    "L6 Spells", "L7 Spells", "L8 Spells", "L9 Spells",
  };
  static char *slotUsed[9] = {
    "L1SlotsUsed", "L2SlotsUsed", "L3SlotsUsed", "L4SlotsUsed",
    "L5SlotsUsed", "L6SlotsUsed", "L7SlotsUsed", "L8SlotsUsed",
    "L9SlotsUsed",
  };
  static char *slotMax[9] = {
    "L1Slots", "L2Slots", "L3Slots", "L4Slots", "L5Slots",
    "L6Slots", "L7Slots", "L8Slots", "L9Slots",
  };
  for (u32 i = 0; i < 9; i++) {
    i16 col = (i16)(i % 2);
    i16 left = Col(l, col);
    SetRect(&r, left, l->y, left + pairW - 34, l->y + lineHeight);
    AddNumCell(page, l->row, &r, slotLabels[i], slotUsed[i], false, false);
    SetRect(&r, left + pairW - 28, l->y, left + pairW, l->y + lineHeight);
    AddNumCell(page, l->row, &r, "/", slotMax[i], true, false);
    if (col == 1) { l->y += lineHeight; l->row++; }
  }
  l->y += lineHeight; l->row++;  // the odd ninth level half-fills the last row

  Header(l, "Proficiencies");
  Check(l, "Simple weapons", "SimpleWeaponProf");
  Check(l, "Martial weapons", "MartialWeaponProf");
  Check(l, "Improvised", "ImprovisedWeaponProf");
  Check(l, "Light armor", "LightArmorTraining");
  Check(l, "Medium armor", "MediumArmorTraining");
  Check(l, "Heavy armor", "HeavyArmorTraining");
  Check(l, "Shields", "ShieldTraining");
  Num(l, "Max attuned", "MaxAttuned", false);
  Header(l, "Weapon masteries");
  Masteries(l);
  Header(l, "Tools");
  Tools(l);
  Header(l, "Languages");
  static char *langs[][2] = {
    {"Common", "LangCommon"}, {"Common Sign", "LangCommonSign"}, {"Draconic", "LangDraconic"},
    {"Dwarvish", "LangDwarvish"}, {"Elvish", "LangElvish"}, {"Giant", "LangGiant"},
    {"Gnomish", "LangGnomish"}, {"Goblin", "LangGoblin"}, {"Halfling", "LangHalfling"},
    {"Orc", "LangOrc"},
  };
  for (u32 i = 0; i < ArrayCount(langs); i++) Check(l, langs[i][0], langs[i][1]);
  EndRow(l);

  Rect gridBounds = {0, 0, W, l->y};
  InitView((View*)&page->grid, &gridBounds, StatGridDraw, nil, nil, nil);

  Rect scrollBounds = {0, lineHeight + 2, SCREEN_W, SCREEN_H};
  InitScrollView(&page->scroll, &scrollBounds, (View*)&page->grid,
      l->y + 4);  // a little bottom padding past the last row
}

#include "views.h"
#include "kit.h"
#include "sprite.h"
#include "stats.h"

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
  View *editor;      // run on [A] (the num view or the selector)
  u8 row;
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
    RunCellEditor(page, &page->cells[page->selected]);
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

static void AddNumCell(StatPage *page, u32 row, Rect *bounds, char *label,
    char *stat, bool adj, bool signedDisplay)
{
  StatCell cell = {0};
  cell.row = (u8)row;
  cell.statName = stat;
  EditStatView *num = NewEditStatView(label, stat, adj, bounds);
  num->numView.signedDisplay = signedDisplay;
  cell.view = (View*)num;
  cell.editor = (View*)&num->numView;
  VecPush(page->cells, cell);
}

static SelectView *NewSelCell(StatPage *page, u32 row, Rect *bounds,
    GetNumFn get, SetNumFn set, void *data, char *stat, char *stat2,
    const SelectOption *options, i16 numOptions)
{
  StatCell cell = {0};
  cell.row = (u8)row;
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
  cell.row = (u8)row;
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

void InitStatPage(StatPage *page)
{
  i16 lineHeight = LineHeight();
  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  statPage = page;
  InitView(&page->asView, &bounds, StatPageDraw, StatPageInput, StatPageActivate, nil);
  page->asView.shown = StatPageShown;
  page->title = "Stats";
  page->cells = 0;
  page->selected = 0;
  page->cursorSprite = NewSprite(&cursorDef);
  page->grid.page = page;

  i16 W = SCREEN_W - SCROLL_BAR_WIDTH;
  i16 pairW = (W - 3*cellMargin)/2;
  i16 topW = 78;  // the top blocks' cells: value pulled in beside the label
  i16 y = 0;
  u32 row = 0;
  Rect r;

#define COL2(i) (cellMargin + (i16)(i)*(pairW + cellMargin))

  // adj (see NewEditStatView): stats with a constant base edit as totals;
  // derived stats edit as adjustments on top of their calculated value

  // identity — two-column rows
  SetRect(&r, COL2(0), y, COL2(0) + topW, y + lineHeight);
  AddNumCell(page, row, &r, "Level", "Level", false, false);
  SetRect(&r, COL2(1), y, COL2(1) + topW, y + lineHeight);
  AddNumCell(page, row, &r, "Prof Bonus", "PB", true, true);
  y += lineHeight; row++;

  SetRect(&r, COL2(0), y, COL2(0) + topW, y + lineHeight);
  AddNumCell(page, row, &r, "Speed", "Speed", false, false);
  SetRect(&r, COL2(1), y, COL2(1) + topW, y + lineHeight);
  AddNumCell(page, row, &r, "Initiative", "Initiative", true, true);
  y += lineHeight; row++;

  SetRect(&r, COL2(0), y, COL2(0) + topW, y + lineHeight);
  AddNumCell(page, row, &r, "Pasv Percep", "PasvPercep", true, false);
  y += lineHeight + lineHeight/2; row++;

  // health
  SetRect(&r, COL2(0), y, COL2(0) + topW, y + lineHeight);
  AddNumCell(page, row, &r, "HP", "HP", false, false);
  SetRect(&r, COL2(1), y, COL2(1) + topW, y + lineHeight);
  AddNumCell(page, row, &r, "Max HP", "MaxHP", true, false);
  y += lineHeight; row++;

  SetRect(&r, COL2(0), y, COL2(0) + topW, y + lineHeight);
  AddNumCell(page, row, &r, "Temp HP", "TmpHP", false, false);
  SetRect(&r, COL2(1), y, COL2(1) + topW, y + lineHeight);
  AddNumCell(page, row, &r, "AC", "AC", true, false);
  y += lineHeight; row++;

  SetRect(&r, COL2(0), y, COL2(0) + topW, y + lineHeight);
  AddNumCell(page, row, &r, "Hit Dice", "NumHitDie", true, false);
  SetRect(&r, COL2(1), y, COL2(1) + topW, y + lineHeight);
  AddLabeledSelCell(page, row, &r, "Hit Die", 26,
      SelStatGet, SelStatSet, "HitDieType", "HitDieType", nil,
      dieOptions, (i16)ArrayCount(dieOptions));
  y += lineHeight + lineHeight/2; row++;

  // attacks and DCs — two columns
  struct {char *label; char *stat; bool sign;} atk[] = {
    {"Melee Atk", "MeleeAttackMod", true}, {"Range Atk", "RangeAttackMod", true},
    {"Spell Atk", "SpellAttackMod", true}, {"Spell DC", "SpellSaveDC", false},
    {"Grapple DC", "GrappleDC", false},    {"Shove DC", "ShoveDC", false},
  };
  for (u32 i = 0; i < ArrayCount(atk); i++) {
    i16 col = (i16)(i % 2);
    SetRect(&r, COL2(col), y, COL2(col) + topW, y + lineHeight);
    AddNumCell(page, row, &r, atk[i].label, atk[i].stat, true, atk[i].sign);
    if (col == 1) { y += lineHeight; row++; }
  }
  y += lineHeight/2;

  // spell slots: used/max per level, two levels to a row (used edits the
  // raw count, max an adjustment on the level formula)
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
    i16 left = COL2(col);
    SetRect(&r, left, y, left + pairW - 34, y + lineHeight);
    AddNumCell(page, row, &r, slotLabels[i], slotUsed[i], false, false);
    SetRect(&r, left + pairW - 28, y, left + pairW, y + lineHeight);
    AddNumCell(page, row, &r, "/", slotMax[i], true, false);
    if (col == 1) { y += lineHeight; row++; }
  }
  y += lineHeight; row++;  // the odd ninth level half-fills the last row
  y += lineHeight/2;

  // abilities: score, modifier, save tier — two to a row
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
    i16 left = COL2(col);
    SetRect(&r, left, y, left + pairW - 44, y + lineHeight);
    AddNumCell(page, row, &r, abl[i].label, abl[i].score, false, false);
    SetRect(&r, left + pairW - 42, y, left + pairW - 22, y + lineHeight);
    AddNumCell(page, row, &r, "", abl[i].mod, true, true);
    SetRect(&r, left + pairW - 14, y, left + pairW, y + lineHeight);
    NewSelCell(page, row, &r, ProfGet, ProfSet, &savePairs[i],
        savePairs[i].prof, savePairs[i].exp,
        profOptions, (i16)ArrayCount(profOptions));
    if (col == 1) { y += lineHeight; row++; }
  }
  y += lineHeight/2;

  // skills: total + proficiency tier, two to a row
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
    i16 left = COL2(col);
    SetRect(&r, left, y, left + pairW - 22, y + lineHeight);
    AddNumCell(page, row, &r, skl[i].label, skl[i].stat, true, true);
    SetRect(&r, left + pairW - 14, y, left + pairW, y + lineHeight);
    NewSelCell(page, row, &r, ProfGet, ProfSet, &skillPairs[i],
        skillPairs[i].prof, skillPairs[i].exp,
        profOptions, (i16)ArrayCount(profOptions));
    if (col == 1) { y += lineHeight; row++; }
  }

#undef COL2

  Rect gridBounds = {0, 0, W, y};
  InitView((View*)&page->grid, &gridBounds, StatGridDraw, nil, nil, nil);

  Rect scrollBounds = {0, lineHeight + 2, SCREEN_W, SCREEN_H};
  InitScrollView(&page->scroll, &scrollBounds, (View*)&page->grid,
      y + 4);  // a little bottom padding past the last row
}

#include "views.h"
#include "kit.h"
#include "sprite.h"
#include "stats.h"
#include "card.h"
#include "gear.h"
#include "item.h"
#include "prof.h"
#include "save.h"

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
left edge. Rows are the sheet's blocks — identity, health, attacks, spell
slots as used/max pairs, abilities as score + modifier + save tier,
skills with their tier — separated by half-line gaps.
*/

typedef struct StatCell {
  View *view;        // drawn; bounds = cursor target
  View *editor;      // run on [A] (the num view or the selector); nil: read-only
  u16 row;
  bool toggle;       // an on/off stat or proficiency row: [A] flips it
  char *statName;    // observed for repaint, or nil
  char *statName2;   // second observed stat, or nil
  u8 profKind;       // a proficiency's cell: its kind…
  u32 profName;      // …and name
  bool profRow;      // a Proficiencies row: [A] opens its menu (Remove)
  bool addProf;      // the Proficiencies section's Add row
  bool rename;       // the Name row: [A] opens the keyboard
  void *owned;       // freed with the cell (a selector's ProfRef)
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
  if (page->cells[selected].row == 0) r.top = 0;  // the first header too
  ScrollToVisible(&page->scroll, &r);
  PlaceCursor(page);
}

static i16 CellCenter(StatCell *cell)
{
  Rect *b = &cell->view->bounds;
  return (i16)((b->left + b->right)/2);
}

// the cell in `row` whose left edge is nearest to x: columns line up on
// their left edges, and a full-width cell leads to the left column
static i32 NearestInRow(StatPage *page, u32 row, i16 x)
{
  i32 best = -1;
  i16 bestDist = 0;
  for (u32 i = 0; i < VecCount(page->cells); i++) {
    if (page->cells[i].row != row) continue;
    i16 d = page->cells[i].view->bounds.left - x;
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
  SetBackground(BG);  // the number cells erase to it (a dialog leaves WIN_BG)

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

static void SyncCells(StatPage *page);
static void Observe(StatPage *page, bool on);
static u32 RunAddProf(u32 *kind);
static void RunProfMenu(u32 kind, u32 name);

static bool StatPageInput(View *view, u16 input)
{
  StatPage *page = (StatPage*)view;
  u32 count = VecCount(page->cells);
  if (count == 0) return false;

  u32 sel = page->selected;
  StatCell *cur = &page->cells[sel];
  i16 x = cur->view->bounds.left;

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
    if (cell->toggle && cell->statName) {
      Stat *s = GetStat(cell->statName);
      UpdateStat(s, StatEffective(s) > 0 ? 0 : 1);
    } else if (cell->rename) {
      char name[16];
      CopyStr(CharacterName(), name);
      if (RunKeyboard("Character Name", name, 15) && name[0]) RenameCharacter(name);
      RedrawPage();
    } else if (cell->profRow) {
      RunProfMenu(cell->profKind, cell->profName);
      SyncCells(page);
      MoveSelection(page, Min(page->selected, VecCount(page->cells) - 1));
    } else if (cell->addProf) {
      u32 kind = 0;
      u32 name = RunAddProf(&kind);
      SyncCells(page);
      for (u32 i = 0; name && i < VecCount(page->cells); i++) {
        StatCell *c = &page->cells[i];
        if (c->profRow && c->profName == name && c->profKind == kind) { page->selected = i; break; }
      }
      MoveSelection(page, page->selected);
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
  Observe(page, shown);
  page->observing = shown;
}

static void StatPageActivate(View *view, bool active)
{
  StatPage *page = (StatPage*)view;

  if (active) SyncCells(page);  // a grant elsewhere changed the set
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

/*
An ability's score cell shows the score (STR: the higher of your own and any
item's floor) but edits your own (STRBase): that's the score you mean.
*/
static char *abilities[] = {"STR", "DEX", "CON", "INT", "WIS", "CHA"};
static char *abilityBases[] = {"STRBase", "DEXBase", "CONBase", "INTBase", "WISBase", "CHABase"};
static char *abilityFloors[] = {"STRFloor", "DEXFloor", "CONFloor", "INTFloor", "WISFloor", "CHAFloor"};

static char *BaseOf(View *view)
{
  char *score = (char*)((EditNumView*)view)->data;
  for (u32 i = 0; i < ArrayCount(abilities); i++) {
    if (StrEq(score, abilities[i])) return abilityBases[i];
  }
  return score;
}

static i32 AbilityBaseGet(View *view) { return StatValue(BaseOf(view)); }
static void AbilityBaseSet(View *view, i32 value) { UpdateStat(GetStat(BaseOf(view)), value); }

// the floors in force, one bit each: a change rebuilds the page's rows
static u32 FloorsMask(void)
{
  u32 mask = 0;
  for (u32 i = 0; i < ArrayCount(abilityFloors); i++) {
    if (StatValue(abilityFloors[i]) > 0) mask |= 1u << i;
  }
  return mask;
}

// a proficiency selector: data is the row's kind and name; the value is
// its tier (0 none, 1 proficient, 2 expertise), set as a hand edit
typedef struct {
  u32 kind;
  u32 name;
} ProfRef;

static i32 ProfGet(View *view)
{
  ProfRef *ref = (ProfRef*)((SelectView*)view)->data;
  return ProfRowTier(ref->kind, ref->name);
}

static void ProfSet(View *view, i32 value)
{
  ProfRef *ref = (ProfRef*)((SelectView*)view)->data;
  SetProfTier(ref->kind, ref->name, value);
}

static const SelectOption dieOptions[] = {
  {"-", 0}, {"d4", 4}, {"d6", 6}, {"d8", 8}, {"d10", 10}, {"d12", 12},
};

static const SelectOption armorOptions[] = {
  {"None", ARMOR_NONE}, {"Light", ARMOR_LIGHT}, {"Medium", ARMOR_MEDIUM}, {"Heavy", ARMOR_HEAVY},
};

static const SelectOption profOptions[] = {
  {"-", 0}, {"P", 1}, {"E", 2},  // a skill: expertise is skills only
};

static const SelectOption saveOptions[] = {
  {"-", 0}, {"P", 1},
};

// builders -----------------------------------------------------------------

// an on/off cell: its label and a box, checked while the stat is above 0
// (or, with no stat, while the proficiency row's tier is)
typedef struct {
  View asView;
  char *label;
  char *stat;
  u32 kind, name;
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
  SetBackground(BG);
  EraseRect(&box);
  FrameRect(&box);
  if ((v->stat ? StatValue(v->stat) : ProfRowTier(v->kind, v->name)) > 0) {
    MoveTo(box.left + 1, box.top + 1); LineTo(box.right - 2, box.bottom - 2);
    MoveTo(box.right - 2, box.top + 1); LineTo(box.left + 1, box.bottom - 2);
  }
}

/*
A charges cell: its label and a strip of squares, the spent ones filled. A
stat that counts what's left (Hit Dice) has its formula as the total; the
others count what's filled, of `total`. [A] edits the strip in place.
*/
typedef struct {
  View asView;
  EditNumView strip;  // edits the filled count
  char *label;
  char *stat;
  i16 total;          // 0: the stat counts what's left
} ChargeStatView;

static i32 ChargeTotal(ChargeStatView *v)
{
  return v->total ? v->total : Max(0, GetStat(v->stat)->value);
}

static i32 ChargesFilled(View *view)
{
  ChargeStatView *v = ((EditNumView*)view)->data;
  i32 value = StatValue(v->stat);
  i32 total = ChargeTotal(v);
  return Max(0, Min(total, v->total ? value : total - value));
}

static void SetChargesFilled(View *view, i32 filled)
{
  ChargeStatView *v = ((EditNumView*)view)->data;
  UpdateStat(GetStat(v->stat), v->total ? filled : ChargeTotal(v) - filled);
}

static void DrawChargeStrip(View *view)
{
  EditNumView *strip = (EditNumView*)view;
  i32 total = ChargeTotal(strip->data);
  strip->editValue = Max(0, Min(total, strip->editValue));
  SetBackground(BG);
  if (total) {
    DrawChargesSized(view->bounds.left, view->bounds.top, total,
        strip->editing ? strip->editValue : ChargesFilled(view), view->bounds.bottom - view->bounds.top);
  }
}

// the strip against the right edge, its squares shrunk to fit a long one
static void DrawChargeStatView(View *view)
{
  ChargeStatView *v = (ChargeStatView*)view;
  FontInfo info;
  GetFontInfo(&info);
  SetColor(BLACK);
  MoveTo(view->bounds.left, view->bounds.top + info.ascent);
  Print(v->label);
  if (v->strip.editing) return;  // it draws itself, over the page
  i32 total = ChargeTotal(v);
  i16 space = view->bounds.right - view->bounds.left - (i16)TextWidth(v->label) - 8;
  i16 sz = ChargeCellSize();
  while (sz > 4 && total*(sz - 1) + 1 > space) sz--;
  Rect r;
  SetRect(&r, view->bounds.right - 2 - (i16)(total*(sz - 1) + 1), view->bounds.top, view->bounds.right - 2,
      view->bounds.top + sz);
  OffsetRect(&r, 0, (LineHeight() - sz)/2);
  v->strip.asView.bounds = r;
  DrawChargeStrip((View*)&v->strip);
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
    char *stat, bool signedDisplay)
{
  StatCell cell = {0};
  cell.row = (u16)row;
  cell.statName = stat;
  EditStatView *num = NewEditStatView(label, stat, bounds);
  num->numView.signedDisplay = num->numView.showSign = signedDisplay;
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

static void AddChargeCell(StatPage *page, u32 row, Rect *bounds, char *label, char *stat, i16 total)
{
  StatCell cell = {0};
  cell.row = (u16)row;
  cell.statName = stat;
  ChargeStatView *v = Alloc(sizeof(ChargeStatView));
  InitView((View*)v, bounds, DrawChargeStatView, nil, nil, nil);
  v->label = label;
  v->stat = stat;
  v->total = total;
  InitEditNumView(&v->strip, bounds);
  v->strip.asView.draw = DrawChargeStrip;
  v->strip.getDisplayValue = v->strip.getEditValue = ChargesFilled;
  v->strip.setValue = SetChargesFilled;
  v->strip.data = v;
  cell.view = (View*)v;
  cell.editor = (View*)&v->strip;
  VecPush(page->cells, cell);
}

/*
The Proficiencies section's rows (model.md "Proficiencies"): the name, its
kind on the right. Holding it is the row; [A] opens its menu.
*/
static char *profKindLabels[NUM_PROF_KINDS] = {
  "Skill", "Save", "Weapon", "Armor", "Tool", "Language", "Mastery", "Check",
};

typedef struct {
  View asView;
  u8 kind;
  u32 name;
} ProfRowView;

static void DrawProfRowView(View *view)
{
  ProfRowView *v = (ProfRowView*)view;
  FontInfo info;
  GetFontInfo(&info);
  SetColor(BLACK);
  MoveTo(view->bounds.left, view->bounds.top + info.ascent);
  char *name = LookupString(v->name);
  Print(name ? name : "?");
  char *type = profKindLabels[v->kind];
  SetColor(GRAY);
  MoveTo(view->bounds.right - (i16)TextWidth(type) - 2, view->bounds.top + info.ascent);
  Print(type);
  SetColor(BLACK);
}

static void AddProfRowCell(StatPage *page, u32 row, Rect *bounds, u32 kind, u32 name)
{
  StatCell cell = {0};
  cell.row = (u16)row;
  cell.profRow = true;
  cell.profKind = (u8)kind;
  cell.profName = name;
  ProfRowView *v = Alloc(sizeof(ProfRowView));
  InitView((View*)v, bounds, DrawProfRowView, nil, nil, nil);
  v->kind = (u8)kind;
  v->name = name;
  cell.view = (View*)v;
  VecPush(page->cells, cell);
}

// the section's Add row: [A] asks the kind, then the name
static void AddAddCell(StatPage *page, u32 row, Rect *bounds)
{
  StatCell cell = {0};
  cell.row = (u16)row;
  cell.addProf = true;
  LabelView *v = NewLabelView("Add...");
  v->asView.bounds = *bounds;
  cell.view = (View*)v;
  VecPush(page->cells, cell);
}

// the character's name, from the save: [A] renames it
static void DrawNameView(View *view)
{
  FontInfo info;
  GetFontInfo(&info);
  SetColor(BLACK);
  MoveTo(view->bounds.left, view->bounds.top + info.ascent);
  Print("Name");
  char *name = CharacterName();
  MoveTo(view->bounds.right - (i16)TextWidth(name) - 2, view->bounds.top + info.ascent);
  Print(name);
}

static void AddNameCell(StatPage *page, u32 row, Rect *bounds)
{
  StatCell cell = {0};
  cell.row = (u16)row;
  cell.rename = true;
  View *v = Alloc(sizeof(View));
  InitView(v, bounds, DrawNameView, nil, nil, nil);
  cell.view = v;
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

// a number: edits as the total it shows
static void Num(Layout *l, char *label, char *stat, bool sign)
{
  Rect r;
  u32 row = l->row;
  Place(l, false, &r);
  AddNumCell(l->page, row, &r, label, stat, sign);
}

// one of a list of values
static void Selector(Layout *l, char *label, i16 width, char *stat, const SelectOption *options, i16 n)
{
  Rect r;
  u32 row = l->row;
  Place(l, false, &r);
  AddLabeledSelCell(l->page, row, &r, label, width, SelStatGet, SelStatSet, stat, stat, nil, options, n);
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

// a selector cell for a proficiency row (a skill's or save's tier), its
// ProfRef owned by the cell; it repaints with `stat`
static void ProfSel(StatPage *page, u32 row, Rect *r, u32 kind, char *name, char *stat)
{
  ProfRef *ref = Alloc(sizeof(ProfRef));
  ref->kind = kind;
  ref->name = InternString(name, StrLen(name));
  bool skill = kind == PROF_SKILL;  // expertise is skills only
  NewSelCell(page, row, r, ProfGet, ProfSet, ref, stat, nil,
      skill ? profOptions : saveOptions,
      skill ? (i16)ArrayCount(profOptions) : (i16)ArrayCount(saveOptions));
  StatCell *cell = &page->cells[VecCount(page->cells) - 1];
  cell->owned = ref;
  cell->profKind = (u8)kind;
  cell->profName = ref->name;
}

// the kinds the Proficiencies section lists, in its order (skills and
// saves have their own sections)
static const u8 listedKinds[] = {PROF_WEAPON, PROF_ARMOR, PROF_MASTERY, PROF_TOOL, PROF_LANGUAGE,
    PROF_CHECK};

/*
The Proficiencies section: every row held (tier above 0) of the listed
kinds, a full-width row each, by kind then in the order they were made; then
one Add row.
*/
static void ProfList(Layout *l)
{
  Header(l, "Proficiencies");
  for (u32 k = 0; k < ArrayCount(listedKinds); k++) {
    for (u32 i = 0; i < NumProfRows(); i++) {
      ProfRow *row = ProfRowAt(i);
      if (row->kind != listedKinds[k] || RowTier(row) <= 0) continue;
      Rect r;
      u32 cellRow = l->col ? l->row + 1 : l->row;
      Place(l, true, &r);
      AddProfRowCell(l->page, cellRow, &r, row->kind, row->name);
    }
  }
  Rect r;
  u32 cellRow = l->col ? l->row + 1 : l->row;
  Place(l, true, &r);
  AddAddCell(l->page, cellRow, &r);
}

// the Add row's names: a kind's known names not already held
static void PushName(char ***names, u32 kind, char *name)
{
  u32 h = InternString(name, StrLen(name));
  if (ProfRowTier(kind, h) > 0) return;
  for (u32 i = 0; i < VecCount(*names); i++) {
    if ((*names)[i] == GetString(h)) return;
  }
  VecPush(*names, GetString(h));
}

static void KnownNames(u32 kind, char ***names)
{
  if (kind == PROF_SKILL || kind == PROF_SAVE) return;
  if (kind == PROF_WEAPON) {
    PushName(names, kind, "Simple Weapons");
    PushName(names, kind, "Martial Weapons");
    PushName(names, kind, "Improvised Weapons");
  }
  if (kind == PROF_ARMOR) {
    static char *armor[] = {"Light Armor", "Medium Armor", "Heavy Armor", "Shields"};
    for (u32 i = 0; i < ArrayCount(armor); i++) PushName(names, kind, armor[i]);
  }
  if (kind == PROF_LANGUAGE) {
    for (u32 i = 0; i < NUM_STD_LANGUAGES; i++) PushName(names, kind, stdLanguages[i]);
  }
  if (kind == PROF_CHECK) PushName(names, kind, "Initiative");
  for (u32 i = 0; i < NumCardsOfType('I'); i++) {
    Card *c = CardOfTypeAt('I', i);
    WeaponData w;
    bool weapon = WeaponDataOf(c, &w);
    if ((kind == PROF_WEAPON && weapon) || (kind == PROF_MASTERY && weapon && w.mastery)) {
      PushName(names, kind, GetString(c->id));
    }
    if (kind != PROF_TOOL || !ItemIsTool(c)) continue;
    u32 n = 0;
    i32 *variants = CardList(c, HashStr("variants"), &n);
    if (!n) PushName(names, kind, GetString(c->id));
    for (u32 k = 0; k < n; k++) PushName(names, kind, GetString((u32)variants[k]));
  }
}

// [A] on the Add row: the kind, then a menu of its names not held, or Other
// to type one; the pick becomes a row at tier 1 (a hand edit). Its name (and
// *kind), or 0.
static u32 RunAddProf(u32 *kind)
{
  MenuItem kinds[ArrayCount(listedKinds)] = {0};
  for (u32 i = 0; i < ArrayCount(listedKinds); i++) kinds[i].label = profKindLabels[listedKinds[i]];
  Menu kindMenu;
  InitMenuTitled(&kindMenu, "Add...", kinds, ArrayCount(listedKinds));
  i32 k = RunMenu(&kindMenu);
  if (k < 0) return 0;
  *kind = listedKinds[k];
  char **names = 0;
  KnownNames(*kind, &names);
  u32 n = VecCount(names);
  MenuItem *items = NewMenuItems(n + 1);
  for (u32 i = 0; i < n; i++) items[i].label = names[i];
  items[n].label = "Other...";
  Menu menu;
  InitMenuTitled(&menu, profKindLabels[*kind], items, n + 1);
  i32 pick = RunMenu(&menu);
  u32 name = 0;
  if (pick >= 0 && (u32)pick < n) {
    name = HashStr(names[pick]);
  } else if (pick == (i32)n) {
    char text[24] = {0};
    if (RunKeyboard(profKindLabels[*kind], text, sizeof text - 1) && text[0]) {
      name = InternString(text, StrLen(text));
    }
  }
  Free(items);
  FreeVec(names);
  if (name) SetProfTier(*kind, name, 1);
  return name;
}

// [A] on a row: Remove (a hand edit to tier 0, so it leaves the list)
static void RunProfMenu(u32 kind, u32 name)
{
  MenuItem items[1] = {{.label = "Remove"}};
  Menu menu;
  InitMenuTitled(&menu, GetString(name), items, 1);
  if (RunMenu(&menu) == 0) SetProfTier(kind, name, 0);
}

/*
The cells, built from the stats and the proficiency set: the held rows vary,
so a change to the set rebuilds them (on activation, or after an edit here).
*/
static void BuildCells(StatPage *page)
{
  i16 lineHeight = LineHeight();
  i16 W = SCREEN_W - SCROLL_BAR_WIDTH;
  i16 pairW = (W - 3*cellMargin)/2;
  Layout lay = {page, 0, 0, 0, pairW, (i16)(W - 2*cellMargin)};
  Layout *l = &lay;
  Rect r;

  Header(l, "Character");
  Place(l, true, &r);
  AddNameCell(page, l->row - 1, &r);
  Num(l, "Level", "Level", false);
  Num(l, "Prof Bonus", "PB", true);
  Num(l, "Gold", "Gold", false);
  Num(l, "Max attuned", "MaxAttuned", false);
  Text(l, "Class", "Class");
  Text(l, "Subclass", "Subclass");
  Text(l, "Species", "Species");
  Text(l, "Background", "Background");

  Header(l, "Health");
  Num(l, "HP", "HP", false);
  Num(l, "Max HP", "MaxHP", false);
  Num(l, "Temp HP", "TmpHP", false);
  Num(l, "Max HP bonus", "MaxHPBonus", false);
  Num(l, "HP / level", "MaxHPPerLevel", false);
  Selector(l, "Hit Die", 26, "HitDieType", dieOptions, (i16)ArrayCount(dieOptions));
  Place(l, true, &r);
  AddChargeCell(page, l->row - 1, &r, "Hit Dice", "NumHitDie", 0);
  i16 third = (i16)((l->fullW - 2*cellMargin)/3);
  SetRect(&r, cellMargin, l->y, cellMargin + third, l->y + lineHeight);
  AddCheckCell(page, l->row, &r, "Dying", "Dying");
  OffsetRect(&r, third + cellMargin, 0);
  AddChargeCell(page, l->row, &r, "Pass", "DeathPasses", 3);
  OffsetRect(&r, third + cellMargin, 0);
  AddChargeCell(page, l->row, &r, "Fail", "DeathFails", 3);
  l->y += lineHeight;
  l->row++;

  Header(l, "Defense");
  Num(l, "AC", "AC", false);
  Num(l, "Armor base", "ArmorBase", false);
  Num(l, "DEX cap", "ArmorDexCap", false);
  Num(l, "AC bonus", "ACBonus", true);
  Num(l, "AC floor", "ACFloor", false);
  Selector(l, "Armor type", (i16)(TextWidth("Medium") + 6), "ArmorType", armorOptions,
      (i16)ArrayCount(armorOptions));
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
  static char *saves[] = {"SaveSTR", "SaveDEX", "SaveCON", "SaveINT", "SaveWIS", "SaveCHA"};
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
    AddNumCell(page, l->row, &r, abl[i].label, abl[i].score, false);
    EditNumView *score = &((EditStatView*)page->cells[VecCount(page->cells) - 1].view)->numView;
    score->getEditValue = AbilityBaseGet;  // shows the score, edits your own
    score->setValue = AbilityBaseSet;
    SetRect(&r, left + pairW - 42, l->y, left + pairW - 22, l->y + lineHeight);
    AddNumCell(page, l->row, &r, "", abl[i].mod, true);
    SetRect(&r, left + pairW - 14, l->y, left + pairW, l->y + lineHeight);
    ProfSel(page, l->row, &r, PROF_SAVE, abl[i].label, saves[i]);
    if (col == 1) { l->y += lineHeight; l->row++; }
  }
  // a floor only while something sets one (an item's "your Strength is 21")
  static char *floorLabels[] = {"STR floor", "DEX floor", "CON floor", "INT floor", "WIS floor", "CHA floor"};
  for (u32 i = 0; i < 6; i++) {
    if (StatValue(abilityFloors[i]) > 0) Num(l, floorLabels[i], abilityFloors[i], false);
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
    AddNumCell(page, l->row, &r, skl[i].label, skl[i].stat, true);
    SetRect(&r, left + pairW - 14, l->y, left + pairW, l->y + lineHeight);
    ProfSel(page, l->row, &r, PROF_SKILL, Skills[i].label, skl[i].stat);
    if (col == 1) { l->y += lineHeight; l->row++; }
  }
  Num(l, "Pasv Percep", "PasvPercep", false);
  Num(l, "Initiative", "Initiative", true);

  Header(l, "Combat");
  Num(l, "Melee Atk", "MeleeAttackMod", true);
  Num(l, "Range Atk", "RangeAttackMod", true);
  Num(l, "Finesse mod", "FinesseMod", true);
  Num(l, "Finesse Atk", "FinesseAttackMod", true);
  Num(l, "Grapple DC", "GrappleDC", false);
  Num(l, "Shove DC", "ShoveDC", false);
  Num(l, "Attacks", "Attacks", false);
  Num(l, "Save bonus", "SaveBonus", true);
  Check(l, "Action used", "ActionUsed");
  Check(l, "Bonus Act used", "BonusActionUsed");
  Check(l, "Reaction used", "ReactionUsed");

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
    AddNumCell(page, l->row, &r, slotLabels[i], slotUsed[i], false);
    SetRect(&r, left + pairW - 28, l->y, left + pairW, l->y + lineHeight);
    AddNumCell(page, l->row, &r, "/", slotMax[i], false);
    if (col == 1) { l->y += lineHeight; l->row++; }
  }
  l->y += lineHeight; l->row++;  // the odd ninth level half-fills the last row

  ProfList(l);
  EndRow(l);

  SetRect(&page->grid.asView.bounds, 0, 0, W, l->y);
  page->scroll.contentHeight = l->y + 4;  // a little bottom padding past the last row
  i16 viewH = page->scroll.asView.bounds.bottom - page->scroll.asView.bounds.top;
  i16 maxOffset = page->scroll.contentHeight > viewH ? page->scroll.contentHeight - viewH : 0;
  if (page->scroll.offset > maxOffset) page->scroll.offset = maxOffset;
  if (page->selected >= VecCount(page->cells)) page->selected = VecCount(page->cells) - 1;
  page->profsSeen = ProfsVersion();
  page->floorsSeen = FloorsMask();
}

static void Observe(StatPage *page, bool on)
{
  for (u32 i = 0; i < VecCount(page->cells); i++) {
    StatCell *cell = &page->cells[i];
    char *names[] = {cell->statName, cell->statName2};
    for (u32 k = 0; k < 2; k++) {
      if (!names[k]) continue;
      if (on) ObserveStat(HashStr(names[k]), StatChanged, cell);
      else UnobserveStat(HashStr(names[k]), cell);
    }
  }
}

static void FreeCells(StatPage *page)
{
  for (u32 i = 0; i < VecCount(page->cells); i++) {
    Free(page->cells[i].owned);
    Free(page->cells[i].view);
  }
  for (u32 i = 0; i < VecCount(page->headers); i++) Free(page->headers[i]);
  FreeVec(page->cells);
  FreeVec(page->headers);
  page->cells = 0;
  page->headers = 0;
}

// the proficiency set changed since the cells were built: build them again
static void SyncCells(StatPage *page)
{
  if (page->profsSeen == ProfsVersion() && page->floorsSeen == FloorsMask()) return;
  if (page->observing) Observe(page, false);
  FreeCells(page);
  BuildCells(page);
  if (page->observing) Observe(page, true);
  RedrawPage();
}

void InitStatPage(StatPage *page)
{
  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  statPage = page;
  InitView(&page->asView, &bounds, StatPageDraw, StatPageInput, StatPageActivate, nil);
  page->asView.shown = StatPageShown;
  page->title = "Stats";
  page->cells = 0;
  page->headers = 0;
  page->selected = 0;
  page->observing = false;
  page->cursorSprite = NewSprite(&cursorDef);
  page->grid.page = page;
  Rect zero = {0, 0, 0, 0};
  InitView((View*)&page->grid, &zero, StatGridDraw, nil, nil, nil);
  Rect scrollBounds = {0, LineHeight() + 2, SCREEN_W, SCREEN_H};
  InitScrollView(&page->scroll, &scrollBounds, (View*)&page->grid, 0);
  BuildCells(page);
}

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

// Stats lay out in two columns, row-major: even indices in the left column,
// odd in the right. Row bounds are in the scroll view's content coordinates.

static StatPage *statPage = 0;  // the single instance, for observer callbacks

/*
Each row observes its stat while the page is shown: when the value changes —
directly, through a dependent recalculation, or from a hook's ^Set — the row
invalidates its on-screen rect so the next update repaints it, even under an
open dialog. Observation follows shown/hidden, not activation: a page under
a modal is still showing, so a modal's deactivation leaves observers
attached (see StatPageActivate).
*/
static void StatChanged(void *ctx)
{
  EditStatView *row = (EditStatView*)ctx;
  StatPage *page = statPage;
  if (!page) return;

  Rect r = row->asView.bounds;  // content coordinates
  Rect *sb = &page->scroll.asView.bounds;
  OffsetRect(&r, sb->left, sb->top - page->scroll.offset);
  if (r.bottom <= sb->top || r.top >= sb->bottom) return;
  r.top = Max(r.top, sb->top);
  r.bottom = Min(r.bottom, sb->bottom);
  InvalRect(&r);
}

static Rect *SelectedBounds(StatPage *page)
{
  return &((View*)page->stats[page->selected])->bounds;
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

static void StatGridDraw(View *view)
{
  StatGrid *grid = (StatGrid*)view;
  StatPage *page = grid->page;

  for (u32 i = 0; i < VecCount(page->stats); i++) {
    View *row = (View*)page->stats[i];
    if (RectVisible(&row->bounds)) DrawView(row);
  }
}

static void StatPageDraw(View *view)
{
  StatPage *page = (StatPage*)view;
  DrawPageShell(page->title);
  DrawView((View*)&page->scroll);
}

static bool StatPageInput(View *view, u16 input)
{
  StatPage *page = (StatPage*)view;
  u32 count = VecCount(page->stats);
  if (count == 0) return false;

  u32 sel = page->selected;

  // autokey stops at the ends; wrapping around takes a fresh press
  if (KeyFired(BTN_UP)) {
    if (sel >= 2) {
      MoveSelection(page, sel - 2);
    } else if (KeyPressed(BTN_UP)) {
      // wrap to the bottom of the same column
      u32 last = count - 1;
      if (last % 2 != sel % 2) last--;
      MoveSelection(page, last);
    }
  }
  if (KeyFired(BTN_DOWN)) {
    if (sel + 2 < count) {
      MoveSelection(page, sel + 2);
    } else if (KeyPressed(BTN_DOWN)) {
      MoveSelection(page, sel % 2);
    }
  }
  if (KeyPressed(BTN_LEFT) || KeyPressed(BTN_RIGHT)) {
    // both directions toggle between the two columns; no repeat, since
    // holding would just ping-pong
    if (sel % 2) {
      MoveSelection(page, sel - 1);
    } else if (sel + 1 < count) {
      MoveSelection(page, sel + 1);
    }
  }
  if (KeyPressed(BTN_A)) {
    // the modal edit runs outside the scroll draw context, so give the num
    // view screen bounds for the duration
    EditNumView *num = &page->stats[page->selected]->numView;
    Rect *sb = &page->scroll.asView.bounds;
    Rect saved = num->asView.bounds;
    OffsetRect(&num->asView.bounds, sb->left, sb->top - page->scroll.offset);
    Run((View*)num);
    // Run's pop repaint ran while the editor still had screen bounds, so it
    // drew the num view double-translated; repaint its area now that the
    // content bounds are back (commits also repaint via the stat observers)
    Rect hole = num->asView.bounds;
    num->asView.bounds = saved;
    InvalRect(&hole);
  }
  return false;
}

static bool observed = false;

static void ObserveRows(StatPage *page, bool on)
{
  for (u32 i = 0; i < VecCount(page->stats); i++) {
    u32 id = HashStr(page->stats[i]->statName);
    if (on) ObserveStat(id, StatChanged, page->stats[i]);
    else UnobserveStat(id, page->stats[i]);
  }
}

static void StatPageActivate(View *view, bool active)
{
  StatPage *page = (StatPage*)view;

  bool shown = PageIsCurrent(view);
  if (shown && !observed) { ObserveRows(page, true); observed = true; }
  if (!shown && observed) { ObserveRows(page, false); observed = false; }

  if (active && VecCount(page->stats) > 0) {
    PlaceCursor(page);
    ShowSprite(page->cursorSprite);
  } else {
    HideSprite(page->cursorSprite);
  }
}

void InitStatPage(StatPage *page)
{
  i16 lineHeight = LineHeight();
  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  statPage = page;
  InitView(&page->asView, &bounds, StatPageDraw, StatPageInput, StatPageActivate, nil);
  page->title = "Stats";
  page->stats = 0;
  page->selected = 0;
  page->cursorSprite = NewSprite(&cursorDef);
  page->grid.page = page;

  // two entries per line = one on-screen row (layout is row-major)
  // adj: edit mode shows the signed adjustment instead of the total value.
  // stats with a constant base (the number is the state) edit as totals;
  // derived stats edit as adjustments on top of their calculated value.
  struct {char *label; char *stat; bool adj;} stats[] = {
    {"HP", "HP", false},              {"Max HP", "MaxHP", true},
    {"Temp HP", "TmpHP", false},      {"AC", "AC", true},
    {"Level", "Level", false},        {"Prof Bonus", "PB", true},
    {"Speed", "Speed", false},        {"Initiative", "Initiative", true},
    {"Hit Dice", "NumHitDie", true},  {"Hit Die", "HitDieType", false},
    {"STR", "STR", false},            {"DEX", "DEX", false},
    {"CON", "CON", false},            {"INT", "INT", false},
    {"WIS", "WIS", false},            {"CHA", "CHA", false},
    {"Melee Atk", "MeleeAttackMod", true},  {"Range Atk", "RangeAttackMod", true},
    {"Spell Atk", "SpellAttackMod", true},  {"Save DC", "SpellSaveDC", true},
    {"Pasv Percep", "PasvPercep", true},    {"Armor Mod", "ArmorMod", false},
    {"Cantrip Bonus", "CantripBonus", true},
    {"Cantrips", "PreparedCantrips", true}, {"Spells", "PreparedSpells", true},
    {"L1 Slots", "L1Slots", true},    {"L1 Used", "L1SlotsUsed", false},
    {"L2 Slots", "L2Slots", true},    {"L2 Used", "L2SlotsUsed", false},
    {"L3 Slots", "L3Slots", true},    {"L3 Used", "L3SlotsUsed", false},
    {"Acrobatics", "Acrobatics", true},     {"Animal Hdl", "AnimalHandling", true},
    {"Arcana", "Arcana", true},       {"Athletics", "Athletics", true},
    {"Deception", "Deception", true}, {"History", "History", true},
    {"Insight", "Insight", true},     {"Intimidation", "Intimidation", true},
    {"Investigation", "Investigation", true}, {"Medicine", "Medicine", true},
    {"Nature", "Nature", true},       {"Perception", "Perception", true},
    {"Performance", "Performance", true},   {"Persuasion", "Persuasion", true},
    {"Religion", "Religion", true},   {"Sleight", "SleightOfHand", true},
    {"Stealth", "Stealth", true},     {"Survival", "Survival", true},
  };

  // equal padding at the left edge, between the columns, and at the right
  // edge before the scroll bar — the side margins also hold the selection
  // cursor and the edit arrows
  i16 colWidth = (SCREEN_W - SCROLL_BAR_WIDTH - 3*cellMargin)/2;
  for (u32 i = 0; i < ArrayCount(stats); i++) {
    i16 col = i % 2;
    i16 row = i / 2;
    i16 left = cellMargin + col*(colWidth + cellMargin);
    SetRect(&bounds, left, row*lineHeight, left + colWidth, (row + 1)*lineHeight);
    VecPush(page->stats, NewEditStatView(stats[i].label, stats[i].stat, stats[i].adj, &bounds));
  }

  i16 numRows = (VecCount(page->stats) + 1)/2;
  Rect gridBounds = {0, 0, SCREEN_W - SCROLL_BAR_WIDTH, numRows*lineHeight};
  InitView((View*)&page->grid, &gridBounds, StatGridDraw, nil, nil, nil);

  Rect scrollBounds = {0, lineHeight + 2, SCREEN_W, SCREEN_H};
  InitScrollView(&page->scroll, &scrollBounds, (View*)&page->grid,
      numRows*lineHeight + 4);  // a little bottom padding past the last row
}

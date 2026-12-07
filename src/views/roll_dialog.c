#include "kit.h"
#include "card.h"
#include "feature.h"
#include "effect.h"
#include "item.h"
#include <stddef.h>
#include "instance.h"
#include "roll.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"

#define cursorTile  512
#define dieBaseTile 576  // first OBJ tile past the resident static sheet
#define dieFrames   4
#define dieTiles    64   // 64x64 object = 8x8 tiles per frame
#define animTicks   60   // roll animation duration in ticks

#define dieSize     48   // die art is 48x48 within the 64x64 object
#define winWidth    SCREEN_W  // the dialog takes the screen

#define colType     0   // a damage roll's only
#define colCount    1
#define colDie      2
#define colMod      3
#define colRemove   4   // the X that removes a group, shown inside the box

#define fieldPitch  (LineHeight() + 2)
#define checkPitch  (LineHeight() + 2)
#define labelGap    5   // between a checkbox and its label

static const i16 dieTypes[] = {4, 6, 8, 10, 12, 20, 100};
static const char *dieRes[] = {
  "d4.gif", "d6.gif", "d8.gif", "d10.gif", "d12.gif", "d20.gif", "d10.gif",
};

/*
The roll dialog (model.md "The dialog"): a view over the open roll. While
some die is unrolled the groups and flags are editable and the primary
button is Roll; once every die has a value they lock and the primaries are
the verdicts (Pass/Fail, Hit/Miss, or OK), the suggestion pre-selected.
Offers from roll.actions sit beside them and are collected again after
every change. Each run allocates its own view, so a roll an offer opens
stacks on top and returns here intact.
*/

typedef struct RollView RollView;

typedef struct {
  RollView *d;
  u32 group;  // index into the roll's groups
} FieldBind;

struct RollView {
  View asView;
  Roll *roll;
  bool close;
  i16 sel;
  bool pressed;    // a button is held down
  bool inlineEdit; // a field control is running: not a covering modal
  bool animating;
  u32 animEnd;
  // layout
  i16 rowsTop, checksTop, dieY, natTop, resultsTop, buttonTop, colCenter;
  i16 infoTop, infoLines;
  i16 dieLoaded;
  // the group fields, one set per group, rebuilt with the layout
  u32 numFields;
  EditNumView *counts;
  SelectView *dies;
  EditNumView *mods;
  FieldBind *binds;
  View groupsList;
  ScrollView groupsScroll;
  Rect groupsBox;
  bool inGroups;
  i16 gRow, gCol;
  i16 colW[4];  // the fields' columns, fit to the rows
};

static SpriteDef cursorDef = { SpriteSize8x8, 0, 0, 1, {cursorTile} };
static SpriteDef dieDef = {
  SpriteSize64x64, 1, 5, dieFrames,
  {dieBaseTile, dieBaseTile + dieTiles, dieBaseTile + 2*dieTiles, dieBaseTile + 3*dieTiles},
};
static u32 cursor;
static u32 dieSprite;
static bool spritesMade = false;

static RollView *ViewOfList(View *list)
{
  return (RollView*)((u8*)list - offsetof(RollView, groupsList));
}

static u32 NumGroups(RollView *d) { return VecCount(d->roll->groups); }
static RollGroup *Group(RollView *d, u32 i) { return &d->roll->groups[i]; }
static bool Locked(RollView *d) { return AllRolled(d->roll) && VecCount(d->roll->dice); }
static bool AnyRolled(RollView *d)
{
  for (u32 i = 0; i < VecCount(d->roll->dice); i++) {
    if (d->roll->dice[i].value) return true;
  }
  return false;
}

static bool HasAddRow(RollView *d) { return !Locked(d) && NumGroups(d) < 8; }
static i16 GridRows(RollView *d) { return (i16)NumGroups(d) + (HasAddRow(d) ? 1 : 0); }

// the flag checkboxes: Adv and Disadv on a test, Crit on damage
static bool IsDamage(RollView *d) { return d->roll->kind == HashStr("Damage"); }
static i16 NumChecks(RollView *d) { return d->roll->test ? 2 : IsDamage(d) ? 1 : 0; }
static u32 CheckBit(RollView *d, i16 check)
{
  if (!d->roll->test) return ROLL_CRIT;
  return check == 0 ? ROLL_ADV : ROLL_DISADV;
}

static i16 DieIndex(i32 size)
{
  for (u32 i = 0; i < ArrayCount(dieTypes); i++) {
    if (dieTypes[i] == size) return (i16)i;
  }
  return 5;
}

// buttons ----------------------------------------------------------------

static u32 NumOffers(RollView *d) { return VecCount(d->roll->offers); }
static bool Verdicts(RollView *d) { return Locked(d) && d->roll->judge != JUDGE_NONE; }

static char *VerdictLabel(RollView *d, bool pass)
{
  if (d->roll->judge == JUDGE_HIT) return pass ? "Hit" : "Miss";
  return pass ? "Pass" : "Fail";
}

static char *PrimaryLabel(RollView *d) { return Locked(d) ? "OK" : "Roll"; }

static i16 ButtonFit(char *label) { return Max(44, (i16)TextWidth(label) + 14); }

// offers that don't fit beside the primaries collapse into one "Use
// Feature" button opening them as a menu
static bool OffersCollapsed(RollView *d)
{
  if (NumOffers(d) == 0) return false;
  i16 avail = (d->asView.bounds.right - 10) - (d->asView.bounds.left + 8);
  i16 total = 0;
  for (u32 i = 0; i < NumOffers(d); i++) {
    total += ButtonFit(GetString(d->roll->offers[i].label)) + 8;
  }
  if (Verdicts(d)) total += ButtonFit(VerdictLabel(d, false)) + 8 + ButtonFit(VerdictLabel(d, true));
  else total += ButtonFit(PrimaryLabel(d));
  return total > avail;
}

static i16 OfferButtons(RollView *d) { return OffersCollapsed(d) ? 1 : (i16)NumOffers(d); }
static i16 NumButtons(RollView *d) { return OfferButtons(d) + (Verdicts(d) ? 2 : 1); }

static char *ButtonLabel(RollView *d, i16 button)
{
  if (button < OfferButtons(d)) {
    return OffersCollapsed(d) ? "Use Feature" : GetString(d->roll->offers[button].label);
  }
  if (Verdicts(d)) return VerdictLabel(d, button != OfferButtons(d));
  return PrimaryLabel(d);
}

static bool ButtonEnabled(RollView *d, i16 button)
{
  if (button >= OfferButtons(d) || OffersCollapsed(d)) return true;
  return d->roll->offers[button].enabled;
}

// selection indices, in navigation order; index 0 is the groups box
#define selGroups 0
static i16 SelChecks(RollView *d) { return 1; }
static i16 SelResults(RollView *d) { return 1 + NumChecks(d); }
static bool HasResults(RollView *d) { return AnyRolled(d); }
static i16 SelButtons(RollView *d) { return SelResults(d) + (HasResults(d) ? 1 : 0); }
static bool OnChecks(RollView *d) { return d->sel >= SelChecks(d) && d->sel < SelResults(d); }
static bool OnResults(RollView *d) { return HasResults(d) && d->sel == SelResults(d); }
static bool OnButtons(RollView *d) { return d->sel >= SelButtons(d); }

static void PlaceCursor(RollView *d);
static void LayoutDialog(RollView *d);
static void BuildGroups(RollView *d);

// layout ----------------------------------------------------------------

#define removeW 9
#define fieldGap 8  // the cursor's room before a field

static i16 CheckSize(void) { return LineHeight() - 2; }

// a field's text, 2px in from either edge
static i16 FieldW(char *text) { return (i16)TextWidth(text) + 4; }

static void FieldText(RollGroup *g, i16 col, char *out)
{
  if (col == colDie) *out++ = 'd';
  else if (col == colMod && g->num != 0 && g->mod >= 0) *out++ = '+';
  *NumToString(col == colCount ? g->num : col == colDie ? g->die : g->mod, out) = 0;
}

// the widest each field can get while it's edited (the type is picked from
// a menu)
static char *const widest[] = {"", "-00", "d100", "-00"};

// a damage roll's rows lead with their type, abbreviated
static char *const typeAbbrs[NUM_DAMAGE_TYPES] = {
  "None", "Acid", "Bludg", "Cold", "Fire", "Force", "Lghtn", "Necro",
  "Pierc", "Poisn", "Psych", "Radnt", "Slash", "Thund",
};

static u32 TypeIndex(u32 type)
{
  for (u32 i = 1; i < NUM_DAMAGE_TYPES; i++) {
    if (HashStr(damageTypes[i]) == type) return i;
  }
  return 0;
}

// groups can be removed while some die is unrolled and another group stays
static bool Removable(RollView *d) { return !Locked(d) && NumGroups(d) > 1; }

static i16 RowWidth(RollView *d)
{
  i16 w = 4 + (d->inGroups && Removable(d) ? fieldGap + removeW : 0) + 4;
  for (i16 col = colType; col <= colMod; col++) w += d->colW[col] ? fieldGap + d->colW[col] : 0;
  return w;
}

// the box fits the rows, ">N>dXX>+Y" at the least (and the X while the rows
// are entered), and grows leftward as they widen, up to the die
static i16 BoxLeft(RollView *d)
{
  i16 least = d->colCenter + dieSize/2 + 4;
  return (i16)Max(least, d->groupsBox.right - RowWidth(d) - 2 - SCROLL_BAR_WIDTH);
}

// the columns fit what the rows hold now
static void SizeColumns(RollView *d)
{
  static char *const narrowest[] = {"", "0", "d00", "+0"};
  char text[8];
  d->colW[colType] = 0;
  for (u32 i = 0; IsDamage(d) && i < NumGroups(d); i++) {
    d->colW[colType] = (i16)Max(d->colW[colType], FieldW(typeAbbrs[TypeIndex(Group(d, i)->type)]));
  }
  for (i16 col = colCount; col <= colMod; col++) {
    d->colW[col] = FieldW(narrowest[col]);
    for (u32 i = 0; i < NumGroups(d); i++) {
      if (col != colMod && Group(d, i)->num == 0) continue;
      FieldText(Group(d, i), col, text);
      d->colW[col] = (i16)Max(d->colW[col], FieldW(text));
    }
  }
}

static void AddRowRect(RollView *d, Rect *out)
{
  i16 w = (i16)TextWidth("Add Dice");
  i16 x = (d->groupsList.bounds.right - w)/2;
  i16 top = (i16)NumGroups(d)*fieldPitch + 1;
  SetRect(out, x, top, x + w, top + LineHeight());
}

// content coordinates within the groups scroll child: the fields packed from
// the left, and the X at the right edge
static void FieldRect(RollView *d, i16 group, i16 col, Rect *out)
{
  i16 top = group*fieldPitch + 1;
  i16 x = 4 + fieldGap;
  for (i16 c = colType; c < col && c < colRemove; c++) x += d->colW[c] ? fieldGap + d->colW[c] : 0;
  i16 w = col == colRemove ? removeW : d->colW[col];
  if (col == colRemove) x = d->groupsList.bounds.right - 4 - removeW;
  SetRect(out, x, top, x + w, top + LineHeight());
}

// a flat row has only its value, and the type and X when there are those
static bool ColShown(RollView *d, i16 row, i16 col)
{
  if (col == colType) return IsDamage(d);
  if (col == colRemove) return Removable(d);
  return col == colMod || Group(d, (u32)row)->num != 0;
}

static void CheckRect(RollView *d, i16 check, Rect *out)
{
  i16 top = d->checksTop;
  i16 left = d->groupsBox.left + 17;
  if (d->roll->test) {
    i16 pairW = CheckSize() + labelGap + (i16)TextWidth("Adv") + 14;
    i16 rowW = pairW + CheckSize() + labelGap + (i16)TextWidth("Disadv");
    left = (i16)Min(left, d->asView.bounds.right - 10 - rowW);
    left += check*pairW;
    SetRect(out, left, top, left + pairW - 6, top + LineHeight());
  } else {
    SetRect(out, left, top, d->asView.bounds.right - 9, top + LineHeight());
  }
}

static void ResultsRect(RollView *d, Rect *out)
{
  Rect *b = &d->asView.bounds;
  SetRect(out, b->left + 8, d->resultsTop, b->right - 8, d->resultsTop + LineHeight() + 4);
}

static i16 ButtonWidth(RollView *d, i16 button) { return ButtonFit(ButtonLabel(d, button)); }

static void ButtonRect(RollView *d, i16 button, Rect *out)
{
  i16 right = d->asView.bounds.right - 10;
  for (i16 i = NumButtons(d) - 1; i > button; i--) right -= ButtonWidth(d, i) + 8;
  SetRect(out, right - ButtonWidth(d, button), d->buttonTop, right, d->buttonTop + 18);
}

// drawing ---------------------------------------------------------------

static void LoadDie(RollView *d)
{
  i16 idx = NumGroups(d) ? DieIndex(Group(d, 0)->die) : 5;
  if (idx == d->dieLoaded) return;
  SetSpriteTiles(dieSprite, (char*)dieRes[idx]);
  d->dieLoaded = idx;
}

// a flat group is just its value; [Select] on a row names the card it came from
static void GroupsListDraw(View *view)
{
  RollView *d = ViewOfList(view);
  FontInfo info;
  GetFontInfo(&info);
  SetBackground(WIN_BG);
  for (u32 i = 0; i < d->numFields; i++) {
    if (!RectVisible(&d->counts[i].asView.bounds)) continue;
    if (Group(d, i)->num != 0) {
      DrawView((View*)&d->counts[i]);
      DrawView((View*)&d->dies[i]);
    }
    DrawView((View*)&d->mods[i]);
    if (IsDamage(d)) {
      Rect t;
      FieldRect(d, (i16)i, colType, &t);
      SetColor(BLACK);
      MoveTo(t.left + 2, t.top + info.ascent);
      Print(typeAbbrs[TypeIndex(Group(d, i)->type)]);
    }
    if (d->inGroups && Removable(d)) {
      Rect x;
      FieldRect(d, (i16)i, colRemove, &x);
      i16 top = x.top + (LineHeight() - removeW)/2 + 1;
      SetColor(BLACK);
      MoveTo(x.left + 1, top + 1); LineTo(x.right - 2, top + removeW - 2);
      MoveTo(x.right - 2, top + 1); LineTo(x.left + 1, top + removeW - 2);
    }
  }
  if (HasAddRow(d)) {
    Rect r;
    AddRowRect(d, &r);
    if (RectVisible(&r)) {
      SetColor(BLACK);
      MoveTo(r.left, r.top + info.ascent);
      Print("Add Dice");
    }
  }
}

static void DrawFields(RollView *d)
{
  SetColor(BLACK);
  FrameRect(&d->groupsBox);
  DrawView((View*)&d->groupsScroll);
}

static void DrawChecks(RollView *d)
{
  FontInfo info;
  GetFontInfo(&info);
  i16 sz = CheckSize();
  SetBackground(WIN_BG);
  for (i16 i = 0; i < NumChecks(d); i++) {
    Rect row;
    CheckRect(d, i, &row);
    EraseRect(&row);
    char *label = d->roll->test ? (i == 0 ? "Adv" : "Disadv") : "Crit";
    bool on = (d->roll->flags & CheckBit(d, i)) != 0;
    i16 boxTop = row.top + 2 + (info.ascent - sz)/2;
    Rect box;
    SetRect(&box, row.left + 3, boxTop, row.left + 3 + sz, boxTop + sz);
    SetColor(Locked(d) ? DK_GRAY : BLACK);
    FrameRect(&box);
    if (on) {
      MoveTo(box.left + 1, box.top + 1); LineTo(box.right - 2, box.bottom - 2);
      MoveTo(box.right - 2, box.top + 1); LineTo(box.left + 1, box.bottom - 2);
    }
    MoveTo(box.right + labelGap, row.top + 1 + info.ascent);
    Print(label);
  }
}

/*
The results row: each die in order ("-" while unrolled), the kept test die
boxed and the dropped one struck through, "..." when they don't all fit,
and the total at the far right once every die is rolled.
*/
static void DrawResults(RollView *d)
{
  FontInfo info;
  GetFontInfo(&info);
  Rect area;
  ResultsRect(d, &area);
  SetBackground(WIN_BG);
  EraseRect(&area);
  SetColor(BLACK);
  if (!HasResults(d)) return;

  Roll *roll = d->roll;
  i16 baseline = area.top + 2 + info.ascent;
  i16 totalX = area.right - 4;
  if (Locked(d)) {
    i32 suggest;
    char totalBuf[16] = "= ";
    *NumToString(RollTotal(roll, &suggest), totalBuf + 2) = 0;
    totalX -= (i16)TextWidth(totalBuf);
    MoveTo(totalX, baseline);
    Print(totalBuf);
  }

  i32 kept = KeptTestDie(roll);
  bool pair = false;
  for (u32 i = 0; i < VecCount(roll->dice); i++) {
    if (roll->dice[i].test && (i32)i != kept) pair = true;
  }
  i16 x = area.left + 12;  // gutter for the selection cursor
  i16 gap = 8;
  i16 dotsW = (i16)TextWidth("...");
  for (u32 i = 0; i < VecCount(roll->dice); i++) {
    RollDie *die = &roll->dice[i];
    RollGroup *g = GroupByUid(roll, die->group);
    char buf[12] = "-";
    if (die->value) *NumToString(g && g->num < 0 ? -die->value : die->value, buf) = 0;
    i16 w = (i16)TextWidth(buf);
    i16 limit = totalX - gap - (i + 1 < VecCount(roll->dice) ? dotsW + gap : 0);
    if (x + w > limit) {
      MoveTo(x, baseline);
      Print("...");
      break;
    }
    MoveTo(x, baseline);
    Print(buf);
    if (pair && die->value && (i32)i == kept) {
      Rect box;
      SetRect(&box, x - 2, area.top + 1, x + w + 2, area.bottom - 1);
      FrameRect(&box);
    } else if (die->test && die->value && (i32)i != kept) {
      i16 strike = area.top + 2 + info.ascent/2 + 1;
      MoveTo(x - 1, strike);
      LineTo(x + w, strike);
    }
    x += w + gap;
  }
}

static void ButtonStrip(RollView *d, Rect *out)
{
  SetRect(out, d->asView.bounds.left + 6, d->buttonTop - 4,
      d->asView.bounds.right - 6, d->buttonTop + 18 + 4);
}

static void DrawButtons(RollView *d)
{
  FontInfo info;
  GetFontInfo(&info);
  SetBackground(WIN_BG);
  Rect clear;
  ButtonStrip(d, &clear);
  EraseRect(&clear);
  for (i16 i = 0; i < NumButtons(d); i++) {
    char *label = ButtonLabel(d, i);
    bool sel = OnButtons(d) && d->sel - SelButtons(d) == i;
    bool pressed = sel && d->pressed;
    Rect r;
    ButtonRect(d, i, &r);
    DrawButtonFrame(&r, pressed);
    MoveTo((r.left + r.right)/2 - (i16)TextWidth(label)/2,
        (r.top + r.bottom)/2 - LineHeight()/2 + info.ascent);
    if (pressed) Move(0, -1);
    SetColor(ButtonEnabled(d, i) ? WHITE : LT_GRAY);
    Print(label);
    if (sel) DrawButtonSelect(&r, true, WIN_BG);
  }
}

// a boxed "NAT 20"/"NAT 1" under the die, for a test's kept d20
static void DrawNat(RollView *d)
{
  FontInfo info;
  GetFontInfo(&info);
  i16 lh = LineHeight();
  i16 boxW = (i16)TextWidth("NAT 20") + 10;
  Rect area;
  SetRect(&area, d->colCenter - boxW/2, d->natTop, d->colCenter + boxW/2, d->natTop + lh + 4);
  SetBackground(WIN_BG);
  EraseRect(&area);
  i32 kept = KeptTestDie(d->roll);
  i32 nat = kept >= 0 ? d->roll->dice[kept].value : 0;
  if (nat != 20 && nat != 1) return;
  char *text = nat == 20 ? "NAT 20" : "NAT 1";
  SetColor(BLACK);
  FrameRect(&area);
  MoveTo((area.left + area.right)/2 - (i16)TextWidth(text)/2, area.top + 2 + info.ascent);
  Print(text);
}

// the info line under the title, wrapped greedily
#define infoWidth (winWidth - 20)

static char *InfoLineEnd(char *line, i16 width)
{
  i16 spaceW = (i16)TextWidth(" ");
  i16 x = 0;
  char *cur = line;
  char *lastEnd = line;
  while (*cur) {
    while (*cur == ' ') { x += spaceW; cur++; }
    if (!*cur) break;
    char word[40];
    i16 len = 0;
    while (*cur && *cur != ' ' && len < 39) word[len++] = *cur++;
    word[len] = 0;
    i16 w = (i16)TextWidth(word);
    if (x + w > width && lastEnd != line) return lastEnd;
    x += w;
    lastEnd = cur;
  }
  return cur;
}

static i16 CountInfoLines(char *info)
{
  i16 lines = 0;
  for (char *p = info; *p; ) {
    p = InfoLineEnd(p, infoWidth);
    while (*p == ' ') p++;
    lines++;
  }
  return lines;
}

static void DrawInfo(RollView *d)
{
  if (!d->roll->info) return;
  FontInfo fontInfo;
  GetFontInfo(&fontInfo);
  i16 lh = LineHeight();
  i16 left = d->asView.bounds.left + 10;
  i16 y = d->infoTop;
  SetColor(BLACK);
  // the lines the window has room for; a last line with more after it ends
  // in "..."
  char *p = d->roll->info;
  for (i16 n = 1; *p && n <= d->infoLines; n++, y += lh) {
    bool last = n == d->infoLines;
    char *end = InfoLineEnd(p, infoWidth);
    char *rest = end;
    while (*rest == ' ') rest++;
    bool cut = last && *rest;
    if (cut) end = InfoLineEnd(p, infoWidth - (i16)TextWidth("..."));
    MoveTo(left, y + fontInfo.ascent);
    for (; p < end; p++) DrawChar(*p);
    if (cut) for (char *e = "..."; *e; e++) DrawChar(*e);
    while (*p == ' ') p++;
  }
}

static void RollViewDraw(View *view)
{
  RollView *d = (RollView*)view;
  DrawWindow(&view->bounds);
  DrawDialogTitle(&view->bounds, d->roll->title ? d->roll->title : "Roll");
  DrawInfo(d);
  DrawFields(d);
  DrawChecks(d);
  DrawNat(d);
  DrawResults(d);
  DrawButtons(d);
}

// the die picker and the results viewer ---------------------------------

#define gridCols     5
#define gridCellW    28
#define gridMaxRows  5
#define gridPitch (LineHeight() + 6)

typedef struct {
  View asView;
  Roll *roll;
  bool picking;   // picker mode: choose a rolled die
  bool *ok;       // picker mode: which dice may be chosen (the rest dimmed)
  i16 sel;
  i16 choice;     // picked die, -1 on cancel
  i16 offset;     // first visible row
  i16 rows, visRows;
} DieGrid;

static i16 GridCount(DieGrid *g) { return (i16)VecCount(g->roll->dice); }
static i32 GridValue(DieGrid *g, i16 i) { return g->roll->dice[i].value; }
static bool GridPickable(DieGrid *g, i16 i) { return g->ok[i]; }

static void GridDraw(View *view)
{
  DieGrid *g = (DieGrid*)view;
  FontInfo info;
  GetFontInfo(&info);
  DrawWindow(&view->bounds);
  DrawDialogTitle(&view->bounds, g->picking ? "Pick a die" : "Results");
  i16 top = view->bounds.top + 3 + DialogTitleHeight() + 6;
  i16 left = view->bounds.left + 10;
  SetColor(BLACK);
  for (i16 row = 0; row < g->visRows; row++) {
    for (i16 col = 0; col < gridCols; col++) {
      i16 i = (g->offset + row)*gridCols + col;
      if (i >= GridCount(g)) break;
      if (g->picking && GridValue(g, i) == 0) continue;  // unrolled: blank
      char buf[12] = "-";
      if (GridValue(g, i)) *NumToString(GridValue(g, i), buf) = 0;
      i16 w = (i16)TextWidth(buf);
      i16 cx = left + col*gridCellW + gridCellW/2;
      i16 y = top + row*gridPitch;
      MoveTo(cx - w/2, y + info.ascent);
      if (g->picking && !GridPickable(g, i)) SetColor(GRAY);
      Print(buf);
      SetColor(BLACK);
      if (g->picking && i == g->sel) {
        Rect box;
        SetRect(&box, cx - w/2 - 2, y - 1, cx + w/2 + 2, y + LineHeight() + 1);
        FrameRect(&box);
      }
    }
  }
}

static i16 GridStep(DieGrid *g, i16 from, i16 delta)
{
  i16 sel = from + delta;
  while (sel >= 0 && sel < GridCount(g) && !GridPickable(g, sel)) sel += delta;
  return (sel >= 0 && sel < GridCount(g)) ? sel : from;
}

static bool GridInput(View *view, u16 input)
{
  DieGrid *g = (DieGrid*)view;
  if (g->picking) {
    i16 sel = g->sel;
    if (KeyFired(BTN_LEFT)) sel = GridStep(g, sel, -1);
    if (KeyFired(BTN_RIGHT)) sel = GridStep(g, sel, 1);
    if (KeyFired(BTN_UP)) sel = GridStep(g, sel, -gridCols);
    if (KeyFired(BTN_DOWN)) sel = GridStep(g, sel, gridCols);
    if (sel != g->sel) {
      g->sel = sel;
      i16 row = sel / gridCols;
      if (row < g->offset) g->offset = row;
      if (row >= g->offset + g->visRows) g->offset = row - g->visRows + 1;
      GridDraw(view);
    }
    if (KeyPressed(BTN_A)) { g->choice = g->sel; return true; }
    if (KeyPressed(BTN_B)) { g->choice = -1; return true; }
    return false;
  }
  if (KeyFired(BTN_UP) && g->offset > 0) { g->offset--; GridDraw(view); }
  if (KeyFired(BTN_DOWN) && g->offset < g->rows - g->visRows) { g->offset++; GridDraw(view); }
  return KeyPressed(BTN_B) || KeyPressed(BTN_A);
}

static i16 RunGrid(Roll *roll, bool *ok)
{
  DieGrid g = {0};
  Rect z = {0, 0, 0, 0};
  InitView((View*)&g, &z, GridDraw, GridInput, nil, nil);
  g.roll = roll;
  g.picking = ok != nil;
  g.ok = ok;
  while (g.picking && g.sel < GridCount(&g) - 1 && !GridPickable(&g, g.sel)) g.sel++;
  g.choice = -1;
  g.rows = (GridCount(&g) + gridCols - 1)/gridCols;
  g.visRows = Min(g.rows, gridMaxRows);
  i16 w = gridCols*gridCellW + 20 + SCROLL_BAR_WIDTH + 4;
  i16 h = 3 + DialogTitleHeight() + 6 + g.visRows*gridPitch + 8;
  Rect b;
  b.left = SCREEN_W/2 - w/2;
  b.right = b.left + w;
  b.top = SCREEN_H/2 - h/2;
  b.bottom = b.top + h;
  g.asView.bounds = b;
  Run((View*)&g);
  return g.choice;
}

// ^PickDie: one pickable die picks itself; none is -1
i32 RunDiePicker(Roll *roll, bool *ok)
{
  i32 avail = 0, last = -1;
  for (u32 i = 0; i < VecCount(roll->dice); i++) {
    if (ok[i]) { avail++; last = (i32)i; }
  }
  if (avail <= 1) return last;
  return RunGrid(roll, ok);
}

// input ----------------------------------------------------------------

static void PlaceCursor(RollView *d)
{
  if (OnButtons(d)) {
    HideSprite(cursor);
    return;
  }
  i16 x, y;
  if (OnResults(d)) {
    Rect area;
    ResultsRect(d, &area);
    x = area.left + 1;
    y = (area.top + area.bottom)/2 - 4;
  } else if (OnChecks(d)) {
    Rect row;
    CheckRect(d, d->sel - SelChecks(d), &row);
    x = row.left - 11;
    y = row.top + 1 + (LineHeight() - 8)/2;
  } else if (d->inGroups) {
    Rect r;
    if (d->gRow < (i16)NumGroups(d)) FieldRect(d, d->gRow, d->gCol, &r);
    else AddRowRect(d, &r);
    Rect *sb = &d->groupsScroll.asView.bounds;
    OffsetRect(&r, sb->left, sb->top - d->groupsScroll.offset);
    x = r.left - 9;
    y = (r.top + r.bottom)/2 - 4;
  } else {
    x = d->groupsBox.left - 11;
    y = (d->groupsBox.top + d->groupsBox.bottom)/2 - 4;
  }
  PlaceSprite(cursor, x, y);
  ShowSprite(cursor);
}

// the primary button, or the suggested verdict once every die is rolled
static void SelectDefault(RollView *d)
{
  d->sel = SelButtons(d) + OfferButtons(d);
  if (Verdicts(d)) {
    i32 suggest;
    RollTotal(d->roll, &suggest);
    if (suggest >= 1) d->sel++;
  }
}

// the groups box follows the groups (an edit, Add Dice, a removal, the lock
// once every die is rolled); only the box redraws
static void RedrawGroups(RollView *d)
{
  BuildGroups(d);
  InvalRect(&d->groupsBox);
  if (spritesMade) LoadDie(d);
}

// what follows the dice: the flags, the NAT badge, the results and the
// buttons (the offers are collected again)
static void RedrawState(RollView *d)
{
  CollectRollOffers(d->roll);
  if (d->sel > SelButtons(d) + NumButtons(d) - 1) SelectDefault(d);
  DrawChecks(d);
  DrawNat(d);
  DrawResults(d);
  DrawButtons(d);
  PlaceCursor(d);
}

static void MoveSel(RollView *d, i16 dir)
{
  i16 sel = d->sel;
  if (dir < 0) {
    if (OnButtons(d)) sel = HasResults(d) ? SelResults(d) : SelResults(d) - 1;
    else if (OnResults(d)) sel = SelResults(d) - 1;
    else if (OnChecks(d)) sel = selGroups;
    if (sel == SelChecks(d) && NumChecks(d) == 0) sel = selGroups;
  } else {
    if (sel == selGroups) sel = NumChecks(d) ? SelChecks(d) : SelResults(d);
    else if (OnChecks(d)) sel = SelResults(d);
    else if (OnResults(d)) sel = SelButtons(d) + OfferButtons(d);
    if (sel == SelResults(d) && !HasResults(d)) sel = SelButtons(d) + OfferButtons(d);
  }
  if (sel == d->sel) return;
  i16 oldBtn = OnButtons(d) ? d->sel - SelButtons(d) : -1;
  d->sel = sel;
  PlaceCursor(d);
  i16 newBtn = OnButtons(d) ? d->sel - SelButtons(d) : -1;
  Rect r;
  if (oldBtn >= 0 && oldBtn != newBtn) { ButtonRect(d, oldBtn, &r); DrawButtonSelect(&r, false, WIN_BG); }
  if (newBtn >= 0 && newBtn != oldBtn) { ButtonRect(d, newBtn, &r); DrawButtonSelect(&r, true, WIN_BG); }
}


// a row's type comes from a menu of the full names
static void RunTypeMenu(RollView *d)
{
  RollGroup *g = Group(d, (u32)d->gRow);
  MenuItem items[NUM_DAMAGE_TYPES] = {0};
  for (u32 i = 0; i < NUM_DAMAGE_TYPES; i++) items[i] = (MenuItem){.label = damageTypes[i]};
  Menu menu;
  InitMenuTitled(&menu, "Damage Type", items, NUM_DAMAGE_TYPES);
  menu.selected = TypeIndex(g->type);
  if (menu.selected >= menu.maxVisible) menu.offset = menu.selected + 1 - menu.maxVisible;
  i32 choice = RunMenu(&menu);
  if (choice >= 0) g->type = choice ? HashStr(damageTypes[choice]) : 0;
  ReconcileDice(d->roll);
  RedrawGroups(d);
  RedrawState(d);
  UpdateScreen();
}

static void RunFieldControl(RollView *d)
{
  if (d->gCol == colType) {
    RunTypeMenu(d);
    return;
  }
  View *field = d->gCol == colCount ? (View*)&d->counts[d->gRow]
      : d->gCol == colDie ? (View*)&d->dies[d->gRow]
      : (View*)&d->mods[d->gRow];
  Rect *sb = &d->groupsScroll.asView.bounds;
  Rect saved = field->bounds;
  OffsetRect(&field->bounds, sb->left, sb->top - d->groupsScroll.offset);
  // room to grow into while editing, from the gap before it
  field->bounds.left = (i16)Min(field->bounds.left, field->bounds.right - FieldW(widest[d->gCol]));
  d->inlineEdit = true;
  Run(field);
  d->inlineEdit = false;
  field->bounds = saved;
  ReconcileDice(d->roll);
  RedrawGroups(d);
  RedrawState(d);
  UpdateScreen();
}

static void ShowSource(u32 cardId)
{
  Card *def = nil;
  u8 kinds[] = "SFEI";
  for (u32 k = 0; !def && k < 4; k++) def = FindCard(kinds[k], cardId);
  if (!def) return;
  switch (def->type) {
  case 'S': RunSpellDetail(def); break;
  case 'F': RunFeatureDefDetail(def); break;
  case 'E': RunEffectDefDetail(def); break;
  case 'I': RunItemDefDetail(def); break;
  }
}

// "Set by: Dodging, Bless": the cards that set the flag, whatever the
// player has ticked since (information only)
static void ShowFlagSources(RollView *d, u32 bit)
{
  char buf[96];
  char *end = buf + sizeof buf - 1;
  char *c = StrAppend(buf, end, "Set by: ");
  u32 n = 0;
  for (u32 i = 0; i < VecCount(d->roll->flagBits); i++) {
    if (d->roll->flagBits[i] != bit) continue;
    if (n++) c = StrAppend(c, end, ", ");
    c = StrAppend(c, end, GetString(d->roll->flagCards[i]));
  }
  if (!n) c = StrAppend(buf, end, "No card set it");
  *c = 0;
  Alert(buf);
  PlaceCursor(d);
}

static void RemoveGroup(RollView *d)
{
  VecDelete(d->roll->groups, (u32)d->gRow);
  if (d->gRow >= (i16)NumGroups(d)) d->gRow = (i16)NumGroups(d) - 1;
  if (!Removable(d)) d->gCol = colMod;
  ReconcileDice(d->roll);
  RedrawGroups(d);
  RedrawState(d);
}

static void GroupsInput(RollView *d)
{
  bool moved = false;
  bool onFields = d->gRow < (i16)NumGroups(d);
  if (KeyFired(BTN_UP) && d->gRow > 0) { d->gRow--; moved = true; }
  if (KeyFired(BTN_DOWN) && d->gRow < GridRows(d) - 1) { d->gRow++; moved = true; }
  i16 step = onFields && KeyPressed(BTN_LEFT) ? -1 : onFields && KeyPressed(BTN_RIGHT) ? 1 : 0;
  for (i16 col = d->gCol + step; step && col >= colType && col <= colRemove; col += step) {
    if (ColShown(d, d->gRow, col)) { d->gCol = col; moved = true; break; }
  }
  if (onFields && !ColShown(d, d->gRow, d->gCol)) d->gCol = colMod;
  if (moved) {
    Rect row;
    SetRect(&row, 0, d->gRow*fieldPitch, d->groupsList.bounds.right, (d->gRow + 1)*fieldPitch);
    ScrollToVisible(&d->groupsScroll, &row);
    PlaceCursor(d);
  }
  if (KeyPressed(BTN_A) && !Locked(d)) {
    if (d->gRow >= (i16)NumGroups(d)) {
      RollGroup g = {1, 6, 0, d->roll->nextUid++, Group(d, NumGroups(d) - 1)->type, 0, 0};
      VecPush(d->roll->groups, g);
      ReconcileDice(d->roll);
      RedrawGroups(d);
      RedrawState(d);
    } else if (d->gCol == colRemove) {
      RemoveGroup(d);
    } else {
      RunFieldControl(d);
    }
  }
  // [Select] on a row: the card it came from ("where did this d4 come from?")
  if (KeyPressed(BTN_SELECT) && onFields && Group(d, d->gRow)->sourceCard) {
    ShowSource(Group(d, d->gRow)->sourceCard);
    PlaceCursor(d);
  }
  if (KeyPressed(BTN_B)) {
    d->inGroups = false;
    if (d->gCol == colRemove) d->gCol = colMod;
    RedrawGroups(d);  // the X marks go
    RedrawState(d);
    PlaceCursor(d);
  }
}

// an offer picked: run it as its owner, then follow whatever it did
static void PickOffer(RollView *d, i16 btn)
{
  Roll *roll = d->roll;
  i32 choice = btn;
  if (OffersCollapsed(d)) {
    MenuItem *items = NewMenuItems(NumOffers(d));
    for (u32 i = 0; i < NumOffers(d); i++) {
      items[i] = (MenuItem){0};
      items[i].label = GetString(roll->offers[i].label);
      items[i].detail = roll->offers[i].detail ? GetString(roll->offers[i].detail) : nil;
      items[i].disabled = !roll->offers[i].enabled;
    }
    Menu menu;
    InitMenu(&menu, items, NumOffers(d));
    choice = RunMenu(&menu);
    Free(items);
    if (choice < 0) return;
  }
  if (!roll->offers[choice].enabled) return;
  RollOffer offer = roll->offers[choice];  // the action may collect again
  RunRollOffer(roll, &offer);
  if (roll->ended) { d->close = true; return; }
  RedrawGroups(d);
  CollectRollOffers(roll);
  SelectDefault(d);
  RedrawState(d);
}

static void PickVerdict(RollView *d, i16 btn)
{
  Roll *roll = d->roll;
  bool pass = btn != OfferButtons(d);
  i32 suggest;
  RollTotal(roll, &suggest);
  roll->verdict = !pass ? 0 : roll->judge == JUDGE_HIT && suggest == 2 ? 2 : 1;
  roll->ended = true;
  d->close = true;
}

static bool RollViewInput(View *view, u16 input)
{
  RollView *d = (RollView*)view;
  if (d->animating) {
    AdvanceSprite(dieSprite);
    if (TickCount() >= d->animEnd) {
      d->animating = false;
      d->pressed = false;
      SetSpriteFrame(dieSprite, 0);
      RollDiceNow(d->roll);
      if (d->roll->ended) { d->close = true; return true; }  // roll.after's ^EndRoll
      RedrawGroups(d);  // locked now: no Add Dice row
      CollectRollOffers(d->roll);
      SelectDefault(d);
      RedrawState(d);
    }
    return false;
  }
  if (d->inGroups) {
    GroupsInput(d);
    return d->close;
  }

  if (KeyPressed(BTN_LEFT)) {
    if (OnChecks(d) && d->sel > SelChecks(d)) { d->sel--; PlaceCursor(d); }
    else if (OnButtons(d) && d->sel > SelButtons(d)) {
      Rect r;
      ButtonRect(d, d->sel - SelButtons(d), &r);
      DrawButtonSelect(&r, false, WIN_BG);
      d->sel--;
      ButtonRect(d, d->sel - SelButtons(d), &r);
      DrawButtonSelect(&r, true, WIN_BG);
    }
  }
  if (KeyPressed(BTN_RIGHT)) {
    if (OnChecks(d) && d->sel < SelResults(d) - 1) { d->sel++; PlaceCursor(d); }
    else if (OnButtons(d) && d->sel < SelButtons(d) + NumButtons(d) - 1) {
      Rect r;
      ButtonRect(d, d->sel - SelButtons(d), &r);
      DrawButtonSelect(&r, false, WIN_BG);
      d->sel++;
      ButtonRect(d, d->sel - SelButtons(d), &r);
      DrawButtonSelect(&r, true, WIN_BG);
    }
  }
  if (KeyPressed(BTN_UP)) MoveSel(d, -1);
  if (KeyPressed(BTN_DOWN)) MoveSel(d, 1);

  // [Select] on a flag: who set it
  if (KeyPressed(BTN_SELECT) && OnChecks(d)) ShowFlagSources(d, CheckBit(d, d->sel - SelChecks(d)));

  // [Select] on an offer button: the offering card
  if (KeyPressed(BTN_SELECT) && OnButtons(d)) {
    i16 btn = d->sel - SelButtons(d);
    if (btn < OfferButtons(d) && !OffersCollapsed(d)) ShowCardDetail(d->roll->offers[btn].owner);
  }

  if (OnButtons(d)) {
    i16 btn = d->sel - SelButtons(d);
    if (KeyPressed(BTN_A)) { d->pressed = true; DrawButtons(d); }
    if (KeyReleased(BTN_A) && d->pressed) {
      d->pressed = false;
      DrawButtons(d);
      if (btn < OfferButtons(d)) {
        PickOffer(d, btn);
      } else if (!Locked(d)) {
        d->animating = true;
        d->animEnd = TickCount() + animTicks;
      } else if (Verdicts(d)) {
        PickVerdict(d, btn);
      } else {
        d->roll->ended = true;  // OK
        d->close = true;
      }
    }
  } else if (KeyPressed(BTN_A)) {
    if (OnResults(d)) {
      RunGrid(d->roll, nil);
    } else if (OnChecks(d)) {
      if (!Locked(d)) {
        d->roll->flags ^= CheckBit(d, d->sel - SelChecks(d));
        ReconcileDice(d->roll);
        RedrawState(d);
      }
    } else {
      d->inGroups = true;
      RedrawGroups(d);  // the X marks show
      Rect row;
      SetRect(&row, 0, d->gRow*fieldPitch, d->groupsList.bounds.right, (d->gRow + 1)*fieldPitch);
      ScrollToVisible(&d->groupsScroll, &row);
      PlaceCursor(d);
    }
  }

  // [B] leaves: once every die of an unjudged roll is rolled that's its OK;
  // otherwise the roll is dismissed
  if (KeyPressed(BTN_B)) {
    if (Locked(d) && d->roll->judge == JUDGE_NONE) d->roll->ended = true;
    else d->roll->dismissed = true;
    d->close = true;
  }
  return d->close;
}

static void RollViewActivate(View *view, bool active)
{
  RollView *d = (RollView*)view;
  if (!active) {
    if (spritesMade) {
      HideSprite(cursor);
      if (!d->inlineEdit) HideSprite(dieSprite);
    }
    return;
  }
  if (!spritesMade) {
    cursor = NewSprite(&cursorDef);
    dieSprite = NewSprite(&dieDef);
    spritesMade = true;
  }
  d->dieLoaded = -1;  // a nested roll may have loaded another die's art
  LoadDie(d);
  PlaceSprite(dieSprite, d->colCenter - dieSize/2, d->dieY);
  ShowSprite(dieSprite);
  PlaceCursor(d);
}

// the field controls bind to the roll's groups through their FieldBind
static RollGroup *BoundGroup(void *data)
{
  FieldBind *b = data;
  return &b->d->roll->groups[b->group];
}
static i32 CountGet(View *v) { return BoundGroup(((EditNumView*)v)->data)->num; }
static i32 ModGet(View *v)   { return BoundGroup(((EditNumView*)v)->data)->mod; }
static i32 DieGet(View *v)   { return DieIndex(BoundGroup(((SelectView*)v)->data)->die); }
static void CountSet(View *v, i32 val)
{
  RollGroup *g = BoundGroup(((EditNumView*)v)->data);
  i16 mag = (i16)Min(40, Abs(val));
  g->num = val < 0 ? -mag : mag;
}
static void ModSet(View *v, i32 val) { BoundGroup(((EditNumView*)v)->data)->mod = (i16)Max(-99, Min(99, val)); }
static void DieSet(View *v, i32 val) { BoundGroup(((SelectView*)v)->data)->die = dieTypes[val]; }

static const SelectOption dieOptions[] = {
  {"d4", 0}, {"d6", 1}, {"d8", 2}, {"d10", 3}, {"d12", 4}, {"d20", 5}, {"d100", 6},
};

static void FreeFields(RollView *d)
{
  if (d->counts) { Free(d->counts); Free(d->dies); Free(d->mods); Free(d->binds); }
  d->counts = nil;
  d->numFields = 0;
}

static void BuildFields(RollView *d)
{
  FreeFields(d);
  u32 n = NumGroups(d);
  d->numFields = n;
  if (!n) return;
  d->counts = Alloc(n * sizeof(EditNumView));
  d->dies = Alloc(n * sizeof(SelectView));
  d->mods = Alloc(n * sizeof(EditNumView));
  d->binds = Alloc(n * sizeof(FieldBind));
  Rect z = {0, 0, 0, 0};
  for (u32 i = 0; i < n; i++) {
    d->binds[i] = (FieldBind){d, i};
    InitEditNumView(&d->counts[i], &z);
    d->counts[i].getDisplayValue = d->counts[i].getEditValue = CountGet;
    d->counts[i].setValue = CountSet;
    d->counts[i].data = &d->binds[i];
    InitSelectView(&d->dies[i], &z, dieOptions, (i16)ArrayCount(dieOptions));
    d->dies[i].getValue = DieGet;
    d->dies[i].setValue = DieSet;
    d->dies[i].data = &d->binds[i];
    InitEditNumView(&d->mods[i], &z);
    d->mods[i].getDisplayValue = d->mods[i].getEditValue = ModGet;
    d->mods[i].setValue = ModSet;
    d->mods[i].data = &d->binds[i];
    // a flat group's value reads plain ("0"), not as a "+0" rider
    d->mods[i].showSign = d->mods[i].signedDisplay = Group(d, i)->num != 0;
  }
}

// the window's geometry: fixed for the whole roll
static void LayoutDialog(RollView *d)
{
  i16 lh = LineHeight();
  i16 oInfoTop = 3 + DialogTitleHeight() + 3;
  // the buttons and results sit at the bottom; the rows take what's between
  i16 oButtonTop = SCREEN_H - 8 - 18;
  i16 oResultsTop = oButtonTop - 3 - (lh + 4);
  // the info line takes the lines the die column leaves room for (one on a
  // test roll, whose natural roll sits under the die)
  d->infoLines = d->roll->info ? CountInfoLines(d->roll->info) : 0;
  i16 oTop, oDieY, oNatTop, oLeftBottom;
  for (;;) {
    oTop = 3 + DialogTitleHeight() + 4 + d->infoLines*lh + (d->infoLines ? 2 : 0);
    oDieY = oTop;
    oNatTop = oDieY + dieSize + 3;
    oLeftBottom = oNatTop + (d->roll->test ? lh + 3 : 0);
    if (oLeftBottom <= oResultsTop - 3 || d->infoLines <= 1) break;
    d->infoLines--;
  }
  i16 oRowsTop = oTop + 4;
  i16 rows = (oResultsTop - 3 - checkPitch - 6 - oRowsTop)/fieldPitch;
  i16 oChecksTop = oRowsTop + rows*fieldPitch + 2 + 4;
  Assert(oLeftBottom <= oResultsTop - 3);

  Rect b = {0, 0, SCREEN_W, SCREEN_H};
  d->asView.bounds = b;
  d->infoTop = b.top + oInfoTop;
  d->dieY = b.top + oDieY;
  d->natTop = b.top + oNatTop;
  d->rowsTop = b.top + oRowsTop;
  d->checksTop = b.top + oChecksTop;
  d->resultsTop = b.top + oResultsTop;
  d->buttonTop = b.top + oButtonTop;

  // the die centers in the room the box leaves it at first
  d->groupsBox.top = d->rowsTop - 1;
  d->groupsBox.right = b.right - 8;
  d->groupsBox.bottom = d->rowsTop + rows*fieldPitch + 1;
  d->colCenter = b.left + 10 + dieSize/2;
  SizeColumns(d);
  d->groupsBox.left = BoxLeft(d);
  d->colCenter = (b.left + 10 + d->groupsBox.left)/2;
  Rect scrollBounds = d->groupsBox;
  InsetRect(&scrollBounds, 1, 1);
  InitScrollView(&d->groupsScroll, &scrollBounds, &d->groupsList, 0);
  d->pressed = false;
  d->inlineEdit = false;
}

// the group rows: their fields, the box around them (it and the checks
// under it redraw when it moves), and the scroll content's height
static void BuildGroups(RollView *d)
{
  BuildFields(d);
  SizeColumns(d);
  Rect *sb = &d->groupsScroll.asView.bounds;
  i16 left = BoxLeft(d);
  if (left != d->groupsBox.left) {
    Rect moved = {(i16)Min(left, d->groupsBox.left), d->groupsBox.top,
                  d->groupsBox.right, d->checksTop + LineHeight()};
    InvalRect(&moved);
    d->groupsBox.left = left;
    sb->left = left + 1;
  }
  i16 contentW = sb->right - sb->left - SCROLL_BAR_WIDTH;
  Rect listBounds = {0, 0, contentW, (i16)(GridRows(d)*fieldPitch + 2)};
  d->groupsList.bounds = listBounds;
  d->groupsScroll.contentHeight = listBounds.bottom;
  ScrollTo(&d->groupsScroll, d->groupsScroll.offset);
  for (u32 i = 0; i < d->numFields; i++) {
    FieldRect(d, (i16)i, colCount, &d->counts[i].asView.bounds);
    FieldRect(d, (i16)i, colDie, &d->dies[i].asView.bounds);
    FieldRect(d, (i16)i, colMod, &d->mods[i].asView.bounds);
  }
  if (d->gRow >= GridRows(d)) d->gRow = GridRows(d) - 1;
}

void RunRollDialog(Roll *roll)
{
  RollView *d = Alloc(sizeof(RollView));
  *d = (RollView){0};
  d->gCol = colCount;
  d->roll = roll;
  d->dieLoaded = -1;
  Rect z = {0, 0, 0, 0};
  InitView((View*)d, &z, RollViewDraw, RollViewInput, RollViewActivate, nil);
  InitView(&d->groupsList, &z, GroupsListDraw, nil, nil, nil);
  CollectRollOffers(roll);
  LayoutDialog(d);
  BuildGroups(d);
  SelectDefault(d);
  Run((View*)d);
  if (spritesMade) { HideSprite(dieSprite); HideSprite(cursor); }
  FreeFields(d);
  Free(d);
}

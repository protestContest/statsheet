#include "kit.h"
#include "sprite.h"
#include "spells.h"
#include "stats.h"
#include "ui.h"
#include "views.h"

#define cursorTile  512
#define sideMargin  10

#define rowHeight (LineHeight() + 2)

/*
The spellbook: a reference list of every defined spell, sorted by level.
Selecting one opens the spell detail — the record's fields as a header, the
description as wrapped text, scrolled with up/down.
*/

static SpellbookPage *spellbook = 0;  // the single instance

static i16 ContentTop(void) { return LineHeight() + 2; }

static u32 VisibleCount(void) { return VecCount(spellbook->visible); }

static Spell *VisibleSpell(u32 n)
{
  return GetSpellAt(spellbook->visible[n]);
}

// rebuilds the listed spells for the filter, resizing the scroll content
static void RebuildVisible(SpellbookPage *page)
{
  FreeVec(page->visible);
  page->visible = 0;
  for (u32 i = 0; i < NumSpells(); i++) {
    if (!SpellKnown(GetSpellAt(i)->id)) continue;  // the page is the book
    if (page->filterPrepared && !SpellPrepared(GetSpellAt(i)->id)) continue;
    VecPush(page->visible, i);
  }

  u32 count = VecCount(page->visible);
  if (page->selected >= count) page->selected = count ? count - 1 : 0;

  i16 contentH = (i16)count*rowHeight + 4;  // a little bottom padding
  i16 viewH = page->scroll.asView.bounds.bottom - page->scroll.asView.bounds.top;
  page->list.bounds.bottom = contentH;
  page->scroll.contentHeight = contentH;
  if (page->scroll.offset > contentH - viewH) page->scroll.offset = 0;
}

// list ------------------------------------------------------------------

// compact column values for the list; long forms show in the detail
static char *AbbrevTime(char *time)
{
  if (StrEq(time, "Action")) return "Act";
  if (StrEq(time, "Bonus Action")) return "Bonus";
  if (time[0] == 'R') return "React";  // "Reaction, which you take when..."
  if (time[0] == '1' && time[1] == ' ') return "1 min";
  if (time[0] == '1' && time[1] == '0') return "10 min";
  return time;
}

static char *AbbrevRange(char *range, char *buf)
{
  if (IsDigit(range[0])) {
    char *cur = buf;
    char *r = range;
    while (IsDigit(*r)) *cur++ = *r++;
    r++;  // the space; then "feet" or "mile"
    *cur++ = *r == 'm' ? 'm' : 'f';
    *cur++ = *r == 'm' ? 'i' : 't';
    *cur = 0;
    return buf;
  }
  if (StrEq(range, "Unlimited")) return "Unl";
  return range;  // Self, Touch
}

// "Concentration, up to 10 minutes" -> "10min"; C shows in the attrs
static char *AbbrevDuration(char *dur, char *buf)
{
  if (dur[0] == 'C') dur += 21;  // "Concentration, up to "
  if (StrEq(dur, "Instantaneous")) return "Inst";
  if (StrEq(dur, "Until dispelled")) return "Disp";
  if (IsDigit(dur[0])) {
    char *cur = buf;
    while (IsDigit(*dur)) *cur++ = *dur++;
    dur++;  // the space; then minute(s)/hour(s)/round(s)
    if (*dur == 'm') { *cur++ = 'm'; *cur++ = 'i'; *cur++ = 'n'; }
    else if (*dur == 'h') { *cur++ = 'h'; }
    else { *cur++ = 'r'; *cur++ = 'd'; }
    *cur = 0;
    return buf;
  }
  return dur;
}

static void TruncateTo(char *text, char *buf, u32 bufLen, i16 width)
{
  u32 len = 0;
  while (text[len] && len < bufLen - 1) {
    buf[len] = text[len];
    len++;
  }
  buf[len] = 0;
  while (len > 0 && (i16)TextWidth(buf) > width) {
    buf[--len] = 0;
  }
}

static void SpellListDraw(View *view)
{
  FontInfo info;
  GetFontInfo(&info);

  // right-aligned columns, packed from the right edge
  i16 colGap = 6;
  i16 starW = (i16)TextWidth("*");
  i16 attrsW = (i16)TextWidth("CR");
  i16 rangeW = (i16)TextWidth("120ft");
  i16 timeW = (i16)TextWidth("10 min");
  i16 levelW = (i16)TextWidth("2");

  for (u32 i = 0; i < VisibleCount(); i++) {
    Spell *spell = VisibleSpell(i);
    Rect row;
    SetRect(&row, sideMargin, i*rowHeight,
        SCREEN_W - SCROLL_BAR_WIDTH - sideMargin, (i + 1)*rowHeight);
    if (!RectVisible(&row)) continue;

    i16 baseline = row.top + 1 + info.ascent;
    i16 attrsX = row.right - attrsW;
    i16 rangeX = attrsX - colGap - rangeW;
    i16 timeX = rangeX - colGap - timeW;
    i16 levelX = timeX - colGap - levelW;

    SetColor(BLACK);

    i16 nameX = row.left + starW + 3;
    if (SpellPrepared(spell->id)) {
      MoveTo(row.left, baseline);
      Print(SpellLocked(spell->id) ? "+" : "*");  // + = feature-claimed
    }

    char buf[40];
    TruncateTo(GetString(spell->id), buf, sizeof(buf), levelX - colGap - nameX);
    MoveTo(nameX, baseline);
    Print(buf);

    if (spell->level == 0) {
      buf[0] = '-'; buf[1] = 0;
    } else {
      *NumToString(spell->level, buf) = 0;
    }
    MoveTo(levelX + levelW - (i16)TextWidth(buf), baseline);
    Print(buf);

    char *time = AbbrevTime(GetString(spell->time));
    MoveTo(timeX + timeW - (i16)TextWidth(time), baseline);
    Print(time);

    char *range = AbbrevRange(GetString(spell->range), buf);
    MoveTo(rangeX + rangeW - (i16)TextWidth(range), baseline);
    Print(range);

    char *cur = buf;
    if (spell->attrs & SPELL_CONC) *cur++ = 'C';
    if (spell->attrs & SPELL_RITUAL) *cur++ = 'R';
    *cur = 0;
    MoveTo(attrsX + attrsW - (i16)TextWidth(buf), baseline);
    Print(buf);
  }
}

static Rect SelectedRow(SpellbookPage *page)
{
  Rect row;
  SetRect(&row, sideMargin, page->selected*rowHeight,
      SCREEN_W - SCROLL_BAR_WIDTH - sideMargin, (page->selected + 1)*rowHeight);
  return row;
}

static void PlaceCursor(SpellbookPage *page)
{
  Rect r = SelectedRow(page);
  Rect *sb = &page->scroll.asView.bounds;
  OffsetRect(&r, sb->left, sb->top - page->scroll.offset);
  PlaceSprite(page->cursorSprite, r.left - 10, (r.top + r.bottom)/2 - 4);
}

// detail ----------------------------------------------------------------

typedef struct {
  View asView;
  Spell *spell;
  char *desc;      // decompressed description, freed on close
  View content;    // header rows + description, inside the scroll view
  TextView text;
  ScrollView scroll;
} SpellDetail;

static SpellDetail detail;
static bool detailInited = false;

#define detailPad    6

// Cast from the detail collects offers like any other entry point — an
// unprepared ritual spell offers just "Ritual".
static void CastFromDetail(Spell *spell)
{
  if (RunCastOffers(spell) < 0) Alert("Not castable");
}

/*
Preparing past the maximum (the PreparedSpells / PreparedCantrips stats)
offers a swap: choose a prepared spell of the same kind to unprepare.
Feature-claimed spells aren't swappable — they were never in the user list.
*/
void PrepareWithSwap(Spell *spell)
{
  bool cantrip = spell->level == 0;
  u32 max = StatValue(cantrip ? "PreparedCantrips" : "PreparedSpells");
  if (NumPreparedOfKind(cantrip) < max) {
    PrepareSpell(spell->id);
    return;
  }

  Spell *swappable[32];
  MenuItem items[32];
  u32 count = 0;
  for (u32 i = 0; i < NumSpells() && count < 32; i++) {
    Spell *other = GetSpellAt(i);
    if (!SpellPrepared(other->id) || SpellLocked(other->id)) continue;
    if ((other->level == 0) != cantrip) continue;
    swappable[count] = other;
    items[count].label = GetString(other->id);
    items[count].handler = nil;
    items[count].detail = nil;
    items[count].disabled = false;
    count++;
  }

  Menu menu;
  InitMenu(&menu, items, count);
  i32 choice = RunMenu(&menu);
  if (choice >= 0) {
    UnprepareSpell(swappable[choice]->id);
    PrepareSpell(spell->id);
  }
}

static void RunSpellActions(Spell *spell)
{
  MenuItem items[2] = {0};
  items[0].label = "Cast";
  items[1].label = SpellPrepared(spell->id) ? "Unprepare" : "Prepare";
  items[1].disabled = SpellLocked(spell->id);

  Menu menu;
  InitMenu(&menu, items, 2);
  i32 choice = RunMenu(&menu);

  if (choice == 0) {
    CastFromDetail(spell);
  } else if (choice == 1) {
    if (SpellPrepared(spell->id)) UnprepareSpell(spell->id);
    else PrepareWithSwap(spell);
  }
}

// the scrolling content: metadata header, a rule, then the description
static void DetailContentDraw(View *view)
{
  SpellDetail *d = &detail;
  Spell *spell = d->spell;
  FontInfo info;
  GetFontInfo(&info);
  i16 lh = LineHeight();
  i16 left = view->bounds.left + detailPad;
  i16 y = view->bounds.top + detailPad;

  // "L2 Divination" / "Cantrip Divination" — Print advances the pen
  SetColor(BLACK);
  MoveTo(left, y + info.ascent);
  if (spell->level > 0) {
    char num[4];
    *NumToString(spell->level, num) = 0;
    Print("L");
    Print(num);
    Print(" ");
  } else {
    Print("Cantrip ");
  }
  Print(GetString(spell->school));
  y += lh;

  // "Reaction  60ft  1min  VS"
  char buf[16];
  char *time = GetString(spell->time);
  MoveTo(left, y + info.ascent);
  if (time[0] == 'R') Print("Reaction");  // strip the trigger clause
  else Print(time);
  Print("  ");
  Print(AbbrevRange(GetString(spell->range), buf));
  Print("  ");
  Print(AbbrevDuration(GetString(spell->duration), buf));
  Print("  ");
  if (spell->attrs & SPELL_V) Print("V");
  if (spell->attrs & SPELL_S) Print("S");
  if (spell->attrs & SPELL_CONC) Print("C");
  if (spell->attrs & SPELL_RITUAL) Print("R");
  y += lh + 3;

  SetColor(DK_GRAY);
  MoveTo(view->bounds.left, y);
  LineTo(view->bounds.right, y);

  DrawView((View*)&d->text);
}

static void DetailDraw(View *view)
{
  SpellDetail *d = (SpellDetail*)view;

  DrawWindow(&view->bounds);
  DrawDialogTitle(&view->bounds, GetString(d->spell->id));
  DrawView((View*)&d->scroll);
}

static bool DetailInput(View *view, u16 input)
{
  SpellDetail *d = (SpellDetail*)view;
  i16 viewH = d->scroll.asView.bounds.bottom - d->scroll.asView.bounds.top;

  if (KeyFired(BTN_UP)) ScrollBy(&d->scroll, -LineHeight());
  if (KeyFired(BTN_DOWN)) ScrollBy(&d->scroll, LineHeight());
  if (KeyFired(BTN_LEFT)) ScrollBy(&d->scroll, -viewH);
  if (KeyFired(BTN_RIGHT)) ScrollBy(&d->scroll, viewH);

  if (KeyPressed(BTN_START)) RunSpellActions(d->spell);

  if (KeyPressed(BTN_B)) return true;
  return false;
}

void RunSpellDetail(Spell *spell)
{
  if (!detailInited) {
    Rect z = {0, 0, 0, 0};
    InitView((View*)&detail, &z, DetailDraw, DetailInput, nil, nil);
    detailInited = true;
  }

  i16 lh = LineHeight();
  Rect b;
  SetRect(&b, 4, 4, SCREEN_W - 4, SCREEN_H - 4);
  detail.asView.bounds = b;
  detail.spell = spell;

  detail.desc = GetDescription(spell->descId);

  /*
  The scroll view runs from under the title bar to the bottom, flush against
  the window's 3px border; the header scrolls with the text. Padding is
  internal: the content view's children are inset in content coordinates.
  */
  Rect scrollBounds;
  SetRect(&scrollBounds, b.left + 3, b.top + 3 + DialogTitleHeight(),
      b.right - 3, b.bottom - 3);

  i16 contentW = scrollBounds.right - SCROLL_BAR_WIDTH - scrollBounds.left;
  i16 headerH = detailPad + 2*lh + 3 + 4;
  i16 textW = contentW - 2*detailPad;

  Rect textBounds;
  SetRect(&textBounds, detailPad, headerH, detailPad + textW, headerH);
  InitTextView(&detail.text, &textBounds, detail.desc);

  i16 contentH = headerH + TextViewHeight(&detail.text) + detailPad;
  Rect contentBounds;
  SetRect(&contentBounds, 0, 0, contentW, contentH);
  InitView(&detail.content, &contentBounds, DetailContentDraw, nil, nil, nil);
  InitScrollView(&detail.scroll, &scrollBounds, &detail.content, contentH);

  Run((View*)&detail);

  FreeTextView(&detail.text);
  Free(detail.desc);
  detail.desc = nil;
}

// page ------------------------------------------------------------------

static void SpellbookPageDraw(View *view)
{
  SpellbookPage *page = (SpellbookPage*)view;
  DrawPageShell("Spellbook");
  DrawView((View*)&page->scroll);
}

static void MoveSelection(SpellbookPage *page, u32 selected)
{
  page->selected = selected;
  Rect r = SelectedRow(page);
  r.top -= 4;     // inflate by the content padding: keep a sliver of the
  r.bottom += 4;  // neighboring row in view past the selection
  ScrollToVisible(&page->scroll, &r);
  PlaceCursor(page);
}

static bool SpellbookPageInput(View *view, u16 input)
{
  SpellbookPage *page = (SpellbookPage*)view;

  // [Select] toggles the prepared-only filter
  if (KeyPressed(BTN_SELECT)) {
    page->filterPrepared = !page->filterPrepared;
    page->selected = 0;
    page->scroll.offset = 0;
    RebuildVisible(page);
    RedrawPage();
    PlaceCursor(page);
    return false;
  }

  u32 count = VisibleCount();
  if (count == 0) return false;

  Rect *sb = &page->scroll.asView.bounds;
  u32 pageRows = (sb->bottom - sb->top)/rowHeight;

  // autokey stops at the ends; wrapping around takes a fresh press
  if (KeyFired(BTN_UP)) {
    if (page->selected > 0) MoveSelection(page, page->selected - 1);
    else if (KeyPressed(BTN_UP)) MoveSelection(page, count - 1);
  }
  if (KeyFired(BTN_DOWN)) {
    if (page->selected < count - 1) MoveSelection(page, page->selected + 1);
    else if (KeyPressed(BTN_DOWN)) MoveSelection(page, 0);
  }
  // left/right move by a full page of rows
  if (KeyFired(BTN_LEFT) && page->selected > 0) {
    MoveSelection(page, page->selected > pageRows ? page->selected - pageRows : 0);
  }
  if (KeyFired(BTN_RIGHT) && page->selected < count - 1) {
    MoveSelection(page, Min(page->selected + pageRows, count - 1));
  }
  if (KeyPressed(BTN_A)) {
    u32 version = PreparedVersion();
    RunSpellDetail(VisibleSpell(page->selected));
    if (version != PreparedVersion()) {
      // the stars changed, or the filtered list itself
      RebuildVisible(page);
      RedrawPage();
      PlaceCursor(page);
    }
  }
  return false;
}

// the page's action menu extra: adds any unknown spell to the book —
// manual entry until spells arrive by card scan. The page reactivates
// behind the menu and rebuilds off KnownVersion.
static void LearnSpellAction(void)
{
  static char *levelStrs[] = {"-", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
  Spell **spells = 0;   // vec
  MenuItem *items = 0;  // vec
  for (u32 i = 0; i < NumSpells(); i++) {
    Spell *spell = GetSpellAt(i);
    if (SpellKnown(spell->id)) continue;
    VecPush(spells, spell);
    MenuItem item = {0};
    item.label = GetString(spell->id);
    item.detail = levelStrs[spell->level];
    VecPush(items, item);
  }

  if (VecCount(items) == 0) {
    Alert("All spells known");
  } else {
    Menu menu;
    InitMenu(&menu, items, VecCount(items));
    i32 choice = RunMenu(&menu);
    if (choice >= 0) LearnSpell(spells[choice]->id);
  }
  FreeVec(spells);
  FreeVec(items);
}

static void SpellbookPageActivate(View *view, bool active)
{
  SpellbookPage *page = (SpellbookPage*)view;
  if (active && page->knownSeen != KnownVersion()) {
    // a spell was learned while the page was away (a card scan)
    page->knownSeen = KnownVersion();
    RebuildVisible(page);
    RedrawPage();
  }
  if (active && NumSpells() > 0) {
    PlaceCursor(page);
    ShowSprite(page->cursorSprite);
  } else {
    HideSprite(page->cursorSprite);
  }
}

static SpriteDef cursorDef = { SpriteSize8x8, 0, 0, 1, {cursorTile} };

void InitSpellbookPage(SpellbookPage *page)
{
  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  spellbook = page;
  InitView(&page->asView, &bounds, SpellbookPageDraw, SpellbookPageInput,
      SpellbookPageActivate, nil);
  page->selected = 0;
  page->cursorSprite = NewSprite(&cursorDef);
  SetPageAction(&page->asView, "Learn Spell", LearnSpellAction);
  page->filterPrepared = false;
  page->knownSeen = KnownVersion();
  page->visible = 0;
  page->list.bounds.left = 0;
  page->list.bounds.top = 0;
  page->list.bounds.right = SCREEN_W;
  page->list.bounds.bottom = NumSpells()*rowHeight;
  InitView(&page->list, &page->list.bounds, SpellListDraw, nil, nil, nil);

  Rect scrollBounds = {0, 0, SCREEN_W, SCREEN_H};
  scrollBounds.top = ContentTop();
  InitScrollView(&page->scroll, &scrollBounds, &page->list,
      NumSpells()*rowHeight);
  RebuildVisible(page);
}

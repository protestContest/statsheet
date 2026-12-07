#include "cast.h"
#include "instance.h"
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
The spellbook page (design.md "The Spellbook"): every known spell plus
every feature-claimed one (the prepared union carries the claims), so
everything the character can cast is listed even when it isn't in the
book. Ready spells draw black, unprepared ones gray. Selecting one opens
the spell detail — the record's fields as a header, the description as
wrapped text, scrolled with up/down.
*/

static SpellbookPage *spellbook = 0;  // the single instance

static i16 ContentTop(void) { return LineHeight() + 2; }

/*
The slots header: every slot level the character has, as an "L1"-style
label beside that level's charges strip (the shared squares element;
spent fill from the left), laid out horizontally with a gap between
groups and wrapping to further rows as levels accumulate. The list
scrolls below it.
*/
#define slotGroupGap 10
#define slotLabelGap 4
#define slotHeaderPad 3  // below the last row: 2px, then the 1px rule
                          // flush against the list, which clips below it
#define slotTileW    8   // a numeral tile is 8x8, drawn in place of "L1" text
#define digitTile(d) (SHEET_TILE_BASE + 3 + (d))  // tiles 4..12 draw digits 1..9

// lays the groups out (shared by measure and draw): calls put(level,
// x, y, total) per group, returns the header height (0 with no slots)
static i16 LayoutSlotGroups(void (*put)(i16 level, i16 x, i16 y, i32 total))
{
  i16 rowH = LineHeight();
  i16 right = SCREEN_W - SCROLL_BAR_WIDTH - sideMargin;
  i16 x = sideMargin;
  i16 y = ContentTop()+1;
  bool any = false;
  for (i16 level = 1; level <= MaxSlotLevel(); level++) {
    i32 total = SlotsTotal(level);
    if (total <= 0) continue;
    i16 w = slotTileW + slotLabelGap + ChargesWidth(total);
    if (any && x + w > right) {  // overflow: next row
      x = sideMargin;
      y += rowH;
    }
    if (put) put(level, x, y, total);
    x += w + slotGroupGap;
    any = true;
  }
  if (!any) return 0;
  return (i16)(y + rowH + slotHeaderPad - ContentTop());
}

static void DrawSlotGroup(i16 level, i16 x, i16 y, i32 total)
{
  // the level is a numeral tile (1..9) where the "L1" text used to be
  Rect r = {x, y+1, x+9, y+11};
  SetColor(BLACK);
  FrameRect(&r);
  InsetRect(&r, 1, 1);
  FrameRect(&r);
  MoveTo(x-1, y+2);
  LineTo(x-1, y+9);
  DrawTile(digitTile(level), x, y + (LineHeight() - slotTileW)/2);
  SetBackground(BG);  // DrawCharges erases its frame to the background
  DrawCharges(x + slotTileW,
      y + (LineHeight() - ChargeCellSize())/2, total, SlotsUsed(level));
}

static void DrawSlotHeader(void)
{
  i16 h = LayoutSlotGroups(DrawSlotGroup);
  if (h == 0) return;
  // the separator: a 1px full-width rule, the header's last pixel — the
  // scroll list starts (and clips) immediately below it
  i16 y = (i16)(ContentTop() + h - 1);
  Rect rule = {0, y, SCREEN_W, (i16)(y + 1)};
  FillRect(&rule, DK_GRAY);
}

static i16 SlotHeaderHeight(void)
{
  return LayoutSlotGroups(nil);
}

static u32 VisibleCount(void) { return VecCount(spellbook->visible); }

static Card *VisibleSpell(u32 n)
{
  return GetSpellAt(spellbook->visible[n]);
}

// [B] toggles the filter: every spell in the book (and the claims), or only
// the prepared ones
static bool preparedOnly;

// the unprepared spells the cards list with the prepared ones (spells.show,
// less spells.hide): their mark is hollow
static u32 *shownSpells;  // vec

static bool Listed(u32 *ids, u32 id)
{
  for (u32 i = 0; i < VecCount(ids); i++) if (ids[i] == id) return true;
  return false;
}

static Rect SelectedRow(SpellbookPage *page)
{
  Rect row;
  SetRect(&row, sideMargin, page->selected*rowHeight,
      SCREEN_W - SCROLL_BAR_WIDTH - sideMargin, (page->selected + 1)*rowHeight);
  return row;
}

// rebuilds the listed spells for the filter, resizing the scroll content;
// the selected spell stays selected (or, gone, the next one), and in view
static void RebuildVisible(SpellbookPage *page)
{
  u32 was = page->selected < VisibleCount() ? page->visible[page->selected] : 0;
  FreeVec(page->visible);
  page->visible = 0;
  // the book, plus the claims (a claimed spell is in the prepared union),
  // as sets: a lookup per spell of the whole list was most of a second
  HashMap known = EmptyHashMap, prepared = EmptyHashMap;
  for (u32 i = 0; i < NumKnown(); i++) HashMapSet(&known, KnownSpellAt(i), 1);
  u32 *ids = PreparedUnion();
  for (u32 i = 0; i < VecCount(ids); i++) HashMapSet(&prepared, ids[i], 1);
  u32 *show = HookSpells("spells.show"), *hide = HookSpells("spells.hide");
  VecTrunc(shownSpells, 0);
  for (u32 i = 0; i < VecCount(show); i++) {
    if (!HashMapContains(&prepared, show[i]) && !Listed(hide, show[i])) VecPush(shownSpells, show[i]);
  }
  FreeVec(show);
  for (u32 i = 0; i < NumSpells(); i++) {
    u32 id = GetSpellAt(i)->id;
    bool ready = (HashMapContains(&prepared, id) && !(preparedOnly && Listed(hide, id)))
        || Listed(shownSpells, id);
    if (!ready && (preparedOnly || !(HashMapContains(&known, id) || HashMapContains(&prepared, id)))) continue;
    VecPush(page->visible, i);
  }
  FreeVec(hide);
  DestroyHashMap(&known);
  DestroyHashMap(&prepared);
  page->knownSeen = KnownVersion();
  page->preparedSeen = PreparedVersion();

  u32 count = VecCount(page->visible);
  page->selected = 0;
  while (page->selected + 1 < count && page->visible[page->selected] < was) page->selected++;

  i16 contentH = (i16)count*rowHeight + 4;  // a little bottom padding
  page->list.bounds.bottom = contentH;
  page->scroll.contentHeight = contentH;
  Rect row = SelectedRow(page);
  InsetRect(&row, 0, -4);
  ScrollSettle(&page->scroll, &row);
}

// list ------------------------------------------------------------------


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
  i16 attrsW = (i16)TextWidth("CR");
  i16 rangeW = (i16)TextWidth("120 ft");  // ranges print as written
  i16 timeW = (i16)TextWidth("10 min");
  i16 levelW = (i16)TextWidth("2");

  for (u32 i = 0; i < VisibleCount(); i++) {
    Card *spell = VisibleSpell(i);
    Rect row;
    SetRect(&row, sideMargin, i*rowHeight,
        SCREEN_W - SCROLL_BAR_WIDTH - sideMargin, (i + 1)*rowHeight);
    if (!RectVisible(&row)) continue;

    i16 baseline = row.top + 1 + info.ascent;
    i16 attrsX = row.right - attrsW;
    i16 rangeX = attrsX - colGap - rangeW;
    i16 timeX = rangeX - colGap - timeW;
    i16 levelX = timeX - colGap - levelW;

    // every row draws black; READY (prepared, claimed, or a known cantrip
    // — the prepared union carries all three) marks with a small dot in
    // the left gutter, where the cursor's arrow covers it whole: its
    // three widest rows. One the cards list with them (spells.show: a
    // ritual you needn't prepare) has a hollow one
    SetColor(BLACK);
    Rect dot = { (i16)(row.left - 7), (i16)(baseline - 4),
                 (i16)(row.left - 4), (i16)(baseline - 1) };
    if (SpellPrepared(spell->id)) FillRect(&dot, BLACK);
    else if (Listed(shownSpells, spell->id)) FrameRect(&dot);

    i16 nameX = row.left;

    char buf[40];
    TruncateTo(GetString(spell->id), buf, sizeof(buf), levelX - colGap - nameX);
    MoveTo(nameX, baseline);
    Print(buf);

    if (SpellLevel(spell) == 0) {
      buf[0] = '-'; buf[1] = 0;
    } else {
      *NumToString(SpellLevel(spell), buf) = 0;
    }
    MoveTo(levelX + levelW - (i16)TextWidth(buf), baseline);
    Print(buf);

    char *time = GetString(SpellTime(spell));
    MoveTo(timeX + timeW - (i16)TextWidth(time), baseline);
    Print(time);

    char *range = GetString(SpellRange(spell));
    MoveTo(rangeX + rangeW - (i16)TextWidth(range), baseline);
    Print(range);

    char *cur = buf;
    if (SpellAttrs(spell) & SPELL_CONC) *cur++ = 'C';
    if (SpellAttrs(spell) & SPELL_RITUAL) *cur++ = 'R';
    *cur = 0;
    MoveTo(attrsX + attrsW - (i16)TextWidth(buf), baseline);
    Print(buf);
  }
}

static void PlaceCursor(SpellbookPage *page)
{
  if (!VisibleCount()) {
    HideSprite(page->cursorSprite);
    return;
  }
  Rect r = SelectedRow(page);
  Rect *sb = &page->scroll.asView.bounds;
  OffsetRect(&r, sb->left, sb->top - page->scroll.offset);
  PlaceSprite(page->cursorSprite, r.left - 10, (r.top + r.bottom)/2 - 3);
  ShowSprite(page->cursorSprite);
}

// detail ----------------------------------------------------------------

static void CastFromDetail(Card *spell)
{
  Cast(spell);
}

/*
Preparing past the maximum (the PreparedSpells stat; cantrips are known,
never prepared) offers a swap: choose a prepared spell to unprepare.
Feature-claimed spells aren't swappable — they were never in the user list.
*/
void PrepareWithSwap(Card *spell)
{
  Assert(SpellLevel(spell) > 0);  // cantrips never reach the prepare flow
  u32 max = StatValue("PreparedSpells");
  if (NumPreparedOfKind(false) < max) {
    PrepareSpell(spell->id);
    return;
  }

  Card **swappable = Alloc(NumSpells() * sizeof(Card*));
  MenuItem *items = NewMenuItems(NumSpells());
  u32 count = 0;
  for (u32 i = 0; i < NumSpells(); i++) {
    Card *other = GetSpellAt(i);
    if (!SpellPrepared(other->id) || SpellLocked(other->id)) continue;
    if (SpellLevel(other) == 0) continue;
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
  Free(items);
  Free(swappable);
}

// Forget corrects a mistake (model.md "Other spell flows"): it removes the
// learned instance, so the row that learned it shows one pick fewer
static void ForgetFromMenu(Card *spell)
{
  static char msg[48];
  char *end = msg + sizeof msg - 1;
  StrAppend(StrAppend(StrAppend(msg, end, "Forget "), end, GetString(spell->id)), end, "?");
  if (RunConfirm(msg, "Forget", "Keep")) ForgetSpell(spell->id);
}

static void RunSpellActions(Card *spell)
{
  MenuItem items[4] = {0};
  items[0].label = "Cast";
  items[1].label = SpellPrepared(spell->id) ? "Unprepare" : "Prepare";
  // a known cantrip is always ready (2024: known, not prepared), and a
  // claimed spell prepares regardless — neither toggles here
  items[1].disabled = SpellLocked(spell->id) || SpellLevel(spell) == 0;
  // the count it moves: prepared spells against the PreparedSpells stat
  static char prepared[16];
  char *c = NumToString((i32)NumPreparedOfKind(false), prepared);
  *c++ = '/';
  *NumToString(StatValue("PreparedSpells"), c) = 0;
  items[1].detail = prepared;
  items[2].label = "Forget";
  items[2].disabled = !SpellKnown(spell->id);
  // Edit corrects the learned spell's state (Augury's casts), as on the
  // other pages
  Instance *inst = InstanceById(SpellInstance(spell->id));
  bool editable = inst && (CardCode(spell, HashStr("onedit")) || HasPools(spell));
  if (editable) items[3].label = "Edit";

  Menu menu;
  InitMenu(&menu, items, editable ? 4 : 3);
  i32 choice = RunMenu(&menu);

  if (choice == 0) {
    CastFromDetail(spell);
  } else if (choice == 1) {
    if (SpellPrepared(spell->id)) UnprepareSpell(spell->id);
    else PrepareWithSwap(spell);
  } else if (choice == 2) {
    ForgetFromMenu(spell);
  } else if (choice == 3) {
    RunInstanceEdit(inst);
  }
}

// terminate-and-append: StrCat appends at the terminator
// the header buffers: SpellMeta writes at most META_SIZE - 1 characters
#define META_SIZE 48
static char *metaEnd;  // the current buffer's last byte

static char *Append(char *cur, char *s)
{
  return StrAppend(cur, metaEnd, s);
}

// append with spaces squeezed out ("1 min" -> "1min") — the header's
// right segment packs its tokens
static char *AppendPacked(char *cur, char *s)
{
  for (; *s && cur < metaEnd; s++) {
    if (*s != ' ') *cur++ = *s;
  }
  *cur = 0;
  return cur;
}

static void SpellDetailAction(void *ctx)
{
  RunSpellActions((Card*)ctx);
}

// the detail header: "Level 3 Evocation" (a cantrip reads "Evocation
// Cantrip") left, and the compact time/range/duration/components
// ("1min 10ft Inst VS") right-aligned on the same line
static void SpellMeta(Card *spell, char *left, char *right)
{
  metaEnd = left + META_SIZE - 1;
  char *cur = left;
  if (SpellLevel(spell) > 0) {
    cur = Append(cur, "Level ");
    cur = NumToString(SpellLevel(spell), cur);  // the level is 0-9
    cur = Append(cur, " ");
    cur = Append(cur, GetString(SpellSchool(spell)));
  } else {
    cur = Append(cur, GetString(SpellSchool(spell)));
    cur = Append(cur, " Cantrip");
  }
  *cur = 0;

  metaEnd = right + META_SIZE - 1;
  cur = right;
  cur = AppendPacked(cur, GetString(SpellTime(spell)));
  cur = Append(cur, " ");
  cur = AppendPacked(cur, GetString(SpellRange(spell)));
  cur = Append(cur, " ");
  cur = AppendPacked(cur, GetString(SpellDuration(spell)));  // "Inst", "1 min"
  cur = Append(cur, " ");
  if (SpellAttrs(spell) & SPELL_V) cur = Append(cur, "V");
  if (SpellAttrs(spell) & SPELL_S) cur = Append(cur, "S");
  if (SpellAttrs(spell) & SPELL_CONC) cur = Append(cur, "C");
  if (SpellAttrs(spell) & SPELL_RITUAL) cur = Append(cur, "R");
  *cur = 0;
}

// The spell's card through the shared detail view: the one-line header,
// the description below. [Start] opens the same actions menu as [A] on
// the spellbook row.
// the description, led by the material component when the spell has one
// (the header shows V S C R; card authoring.md §C.3); a heap string
static char *SpellDescription(Card *spell)
{
  char *desc = CardDescription(spell);
  Material mat;
  if (!MaterialOf(spell, &mat)) return desc;
  char m[96];
  DescribeMaterial(&mat, m, sizeof m);
  u32 len = StrLen(m) + (desc ? StrLen(desc) : 0) + 16;
  char *out = Alloc(len);
  char *end = out + len - 1;
  out[0] = 0;
  char *cur = StrAppend(StrAppend(StrAppend(out, end, "Material: "), end, m), end, ".\n");
  if (desc) { StrAppend(cur, end, desc); Free(desc); }
  return out;
}

void RunSpellDetail(Card *spell)
{
  char left[META_SIZE], right[META_SIZE];
  SpellMeta(spell, left, right);
  // a card may carry no description; Free of the static "" is a no-op
  char *desc = SpellDescription(spell);
  RunCardDetail(GetString(spell->id), left, right, nil,
      desc ? desc : "", SpellDetailAction, spell);
}

// the scan preview's presentation: the same spell detail with a footer
// button; true when the button closed it (no actions menu — a previewed
// spell isn't castable)
bool RunSpellDetailButton(Card *spell, char *button)
{
  char left[META_SIZE], right[META_SIZE];
  SpellMeta(spell, left, right);
  char *desc = SpellDescription(spell);
  return RunCardDetailButton(GetString(spell->id), left, right, nil,
      desc ? desc : "", button);
}

// page ------------------------------------------------------------------

static void SpellbookPageDraw(View *view)
{
  SpellbookPage *page = (SpellbookPage*)view;
  DrawPageShell(preparedOnly ? "Prepared Spells" : "Spellbook");
  DrawSlotHeader();
  DrawView((View*)&page->scroll);
  if (!VisibleCount()) DrawEmptyMessage(&page->scroll, preparedOnly ? "No prepared spells" : "No spells");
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

/*
Left/Right page the VIEW, not the cursor: the scroll jumps by a full
window of rows and the cursor lands on the first fully visible row.
Pinned at an end, the press falls back to the extreme row.
*/
static void PageScroll(SpellbookPage *page, i32 dir)
{
  u32 count = VisibleCount();
  Rect *sb = &page->scroll.asView.bounds;
  i16 pageH = (i16)(((sb->bottom - sb->top)/rowHeight)*rowHeight);
  i16 old = page->scroll.offset;
  ScrollBy(&page->scroll, (i16)(dir*pageH));
  if (page->scroll.offset == old) {
    MoveSelection(page, dir < 0 ? 0 : count - 1);
    return;
  }
  u32 first = (u32)((page->scroll.offset + rowHeight - 1)/rowHeight);
  page->selected = Min(first, count - 1);
  PlaceCursor(page);
}

// the page menu's entry reads what it will do: Filter Prepared, or Show All
static char filterLabel[16] = "Filter Prepared";

static void TogglePrepared(SpellbookPage *page)
{
  preparedOnly = !preparedOnly;
  CopyStr(preparedOnly ? "Show All" : "Filter Prepared", filterLabel);
  RebuildVisible(page);
  RedrawPage();
  PlaceCursor(page);
}

static void Filter(void) { TogglePrepared(spellbook); }

// a leaf: the menus close, and the page shows its new list
static void FilterAction(void) { SetPendingMenuLeaf(Filter); }

static bool SpellbookPageInput(View *view, u16 input)
{
  SpellbookPage *page = (SpellbookPage*)view;

  if (KeyPressed(BTN_B)) {  // the menu's Filter Prepared / Show All
    TogglePrepared(page);
    return false;
  }

  u32 count = VisibleCount();
  if (count == 0) return false;

  // autokey stops at the ends; wrapping around takes a fresh press
  if (KeyFired(BTN_UP)) {
    if (page->selected > 0) MoveSelection(page, page->selected - 1);
    else if (KeyPressed(BTN_UP)) MoveSelection(page, count - 1);
  }
  if (KeyFired(BTN_DOWN)) {
    if (page->selected < count - 1) MoveSelection(page, page->selected + 1);
    else if (KeyPressed(BTN_DOWN)) MoveSelection(page, 0);
  }
  // left/right page the view (see PageScroll)
  if (KeyFired(BTN_LEFT)) PageScroll(page, -1);
  if (KeyFired(BTN_RIGHT)) PageScroll(page, 1);

  // [A] acts on the spell, [Select] reads its card — either can change
  // the prepared set (and so the list), or expend a slot with a cast
  bool acted = false, ran = false;
  if (KeyPressed(BTN_A)) {
    u32 version = PreparedVersion();
    u32 known = KnownVersion();
    RunSpellActions(VisibleSpell(page->selected));
    acted = version != PreparedVersion() || known != KnownVersion();
    ran = true;
  }
  if (KeyPressed(BTN_SELECT)) {
    u32 version = PreparedVersion();
    RunSpellDetail(VisibleSpell(page->selected));
    acted = version != PreparedVersion();
    ran = true;
  }
  if (acted) {
    RebuildVisible(page);
    RedrawPage();
    PlaceCursor(page);
  } else if (ran) {
    DrawSlotHeader();  // a cast expends a slot without touching the list
  }
  return false;
}

// the page's action menu extra: adds any unknown spell to the book —
// manual entry until spells arrive by card scan. The page reactivates
// behind the menu and rebuilds off KnownVersion.
static Card **learnSpells = 0;  // the open learn menu's rows, for [Select]

static void LearnSpellSelect(Menu *menu, i32 index)
{
  RunSpellDetail(learnSpells[index]);
}

static char *spellLevelLabels[] = {
  "Cantrips", "Level 1", "Level 2", "Level 3", "Level 4",
  "Level 5", "Level 6", "Level 7", "Level 8", "Level 9",
};

// lists one level's unknown spells; true = one was learned
static bool LearnSpellAtLevel(i32 level)
{
  Card **spells = 0;   // vec
  MenuItem *items = 0;  // vec
  for (u32 i = 0; i < NumSpells(); i++) {
    Card *spell = GetSpellAt(i);
    if (SpellKnown(spell->id)) continue;
    if (SpellLevel(spell) != level) continue;
    VecPush(spells, spell);
    MenuItem item = {0};
    item.label = GetString(spell->id);
    VecPush(items, item);
  }

  bool learned = false;
  learnSpells = spells;
  Menu menu;
  InitMenuTitled(&menu, spellLevelLabels[level], items, VecCount(items));
  menu.onSelect = LearnSpellSelect;
  i32 choice = RunMenu(&menu);
  if (choice >= 0) {
    LearnSpell(spells[choice]->id, 0);
    learned = true;
  }
  learnSpells = 0;
  FreeVec(spells);
  FreeVec(items);
  return learned;
}

static void LearnSpellAction(void)
{
  u32 avail[ArrayCount(spellLevelLabels)] = {0};
  u32 total = 0;
  for (u32 i = 0; i < NumSpells(); i++) {
    Card *spell = GetSpellAt(i);
    if (SpellKnown(spell->id)) continue;
    avail[SpellLevel(spell)]++;
    total++;
  }
  if (total == 0) {
    Alert("All spells known");
    return;
  }

  MenuItem items[ArrayCount(spellLevelLabels)] = {0};
  for (u32 i = 0; i < ArrayCount(spellLevelLabels); i++) {
    items[i].label = spellLevelLabels[i];
    items[i].disabled = avail[i] == 0;  // every spell known: browsable, dim
  }
  Menu menu;
  InitMenu(&menu, items, ArrayCount(spellLevelLabels));
  // [B] in a level's list returns here; learning closes both
  for (;;) {
    i32 level = RunMenu(&menu);
    if (level < 0) return;
    if (LearnSpellAtLevel(level)) { SetPendingMenuLeaf(nil); return; }
  }
}

static void SpellbookPageActivate(View *view, bool active)
{
  SpellbookPage *page = (SpellbookPage*)view;
  // the slot rows can change shape while the page is away (a level-up
  // adding a slot level): re-derive the list's top from the header
  i16 top = (i16)(ContentTop() + SlotHeaderHeight());
  bool moved = page->scroll.asView.bounds.top != top;
  if (moved) page->scroll.asView.bounds.top = top;
  if (active && (moved || page->knownSeen != KnownVersion()
      || page->preparedSeen != PreparedVersion())) {
    // the book, the claims, or the slots changed while the page was away
    // (a card scan, a feature setup edit, a level-up)
    RebuildVisible(page);
    RedrawPage();
  }
  if (active) {
    PlaceCursor(page);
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
  SetPageAction(&page->asView, filterLabel, FilterAction);
  page->knownSeen = KnownVersion();
  page->visible = 0;
  page->list.bounds.left = 0;
  page->list.bounds.top = 0;
  page->list.bounds.right = SCREEN_W;
  page->list.bounds.bottom = NumSpells()*rowHeight;
  InitView(&page->list, &page->list.bounds, SpellListDraw, nil, nil, nil);

  Rect scrollBounds = {0, 0, SCREEN_W, SCREEN_H};
  scrollBounds.top = (i16)(ContentTop() + SlotHeaderHeight());
  InitScrollView(&page->scroll, &scrollBounds, &page->list,
      NumSpells()*rowHeight);
  RebuildVisible(page);
}

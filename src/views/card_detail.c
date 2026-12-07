#include "kit.h"
#include "effect.h"
#include "instance.h"
#include "feature.h"
#include "item.h"
#include "spells.h"
#include "ui.h"
#include "views.h"

/*
The card detail: the universal [Select] answer — any UI element that comes
from a card opens its definition. One dialog serves every kind: title, a
metadata header — a first line of left text plus a right-aligned segment
(the spell detail's "Level 3 Evocation" and its compact details; an
item's category), and an optional second left-aligned line (an
item's flag words) — a rule, and the description as wrapped, scrollable
text.

The footer variant (RunCardDetailButton) adds a single button under the
scroll area — the scan preview's "Add" — reported as the run's result:
true for the button, false for [B]. With OK beside it (the Features page's
Pin), OK is selected, so [A] alone just closes: [Left]/[Right] pick between
them, and [Up]/[Down] still scroll.

Descriptions are stored compressed — ROM resources and scanned-card blocks
alike — so the caller fetches the text for display and this view frees it
on close. A ROM def's resident string rides the same contract: freeing a
pointer outside the allocator's domain is a no-op.
*/

typedef struct {
  View asView;
  char *title;
  char *metaLeft;       // optional header line, left-aligned
  char *metaRight;      // optional right-aligned segment, same line
  char *meta2;          // optional second header line, left-aligned
  char *desc;           // owned: freed on close
  CardActionFn action;  // optional [Start] hook (the spell actions menu)
  void *actionCtx;
  char *button;         // optional footer button label; nil = none
  bool withOK;          // an OK button right of it, the default
  i16 sel;              // with OK: 0 the button, 1 OK
  bool pressed;         // the selected footer button is held down
  bool chose;           // the run ended on the footer button, not [B]
  View content;
  TextView text;
  ScrollView scroll;
} CardDetail;


#define detailPad 6
#define buttonH   18

#define okGap     12  // between the button and OK, room for the rings

static char *FooterLabel(CardDetail *d, i16 i) { return i == 1 ? "OK" : d->button; }

// a footer button, bottom-right inside the border: the button (0), and OK
// (1) rightmost when there is one
static void FooterRect(CardDetail *d, i16 i, Rect *out)
{
  i16 right = d->asView.bounds.right - detailPad - 2;
  i16 top = d->asView.bounds.bottom - detailPad - buttonH;
  if (d->withOK && i == 0) right -= Max(44, (i16)TextWidth("OK") + 14) + okGap;
  i16 w = Max(44, (i16)TextWidth(FooterLabel(d, i)) + 14);
  SetRect(out, right - w, top, right, top + buttonH);
}

static i16 FooterH(CardDetail *d)
{
  return d->button ? (i16)(detailPad + buttonH + (d->withOK ? 4 : 0)) : 0;
}

static void DrawFooter(CardDetail *d)
{
  FontInfo info;
  GetFontInfo(&info);
  SetBackground(WIN_BG);
  Rect *b = &d->asView.bounds;

  // the rule separating the footer strip from the scroll area (the
  // strip's top edge, just past the scroll bounds)
  i16 top = (i16)(b->bottom - 3 - FooterH(d));
  SetColor(DK_GRAY);
  MoveTo(b->left + 3, top);
  LineTo(b->right - 3, top);

  // a sole button needs no selection ring: [A] always presses it
  for (i16 i = 0; i < (d->withOK ? 2 : 1); i++) {
    Rect r;
    FooterRect(d, i, &r);
    bool down = d->pressed && (!d->withOK || i == d->sel);
    DrawButtonFrame(&r, down);
    if (d->withOK) DrawButtonSelect(&r, i == d->sel, WIN_BG);
    char *label = FooterLabel(d, i);
    MoveTo((r.left + r.right)/2 - (i16)TextWidth(label)/2,
        (r.top + r.bottom)/2 - LineHeight()/2 + info.ascent);
    if (down) Move(0, -1);
    SetColor(WHITE);
    Print(label);
  }
}

static i16 HeaderLines(CardDetail *d)
{
  return ((d->metaLeft || d->metaRight) ? 1 : 0) + (d->meta2 ? 1 : 0);
}

// the scrolling content: metadata header, a rule, then the description
static void ContentDraw(View *view)
{
  // the content view is a member of its detail
  CardDetail *d = (CardDetail*)((u8*)view - __builtin_offsetof(CardDetail, content));
  FontInfo info;
  GetFontInfo(&info);
  i16 lh = LineHeight();
  i16 left = view->bounds.left + detailPad;
  i16 y = view->bounds.top + detailPad;

  SetColor(BLACK);
  if (HeaderLines(d)) {
    if (d->metaLeft || d->metaRight) {
      if (d->metaLeft) {
        MoveTo(left, y + info.ascent);
        Print(d->metaLeft);
      }
      if (d->metaRight) {
        MoveTo(view->bounds.right - detailPad - (i16)TextWidth(d->metaRight),
            y + info.ascent);
        Print(d->metaRight);
      }
      y += lh;
    }
    if (d->meta2) {
      MoveTo(left, y + info.ascent);
      Print(d->meta2);
      y += lh;
    }
    y += 3;
    SetColor(DK_GRAY);
    MoveTo(view->bounds.left, y);
    LineTo(view->bounds.right, y);
  }

  DrawView((View*)&d->text);
}

static void DetailDraw(View *view)
{
  CardDetail *d = (CardDetail*)view;
  DrawWindow(&view->bounds);
  DrawDialogTitle(&view->bounds, d->title);
  DrawView((View*)&d->scroll);
  if (d->button) DrawFooter(d);
}

static bool DetailInput(View *view, u16 input)
{
  CardDetail *d = (CardDetail*)view;
  i16 viewH = d->scroll.asView.bounds.bottom - d->scroll.asView.bounds.top;

  if (KeyFired(BTN_UP)) ScrollBy(&d->scroll, -LineHeight());
  if (KeyFired(BTN_DOWN)) ScrollBy(&d->scroll, LineHeight());
  if (d->withOK) {  // [Left]/[Right] pick a button
    i16 sel = d->sel;
    if (KeyFired(BTN_LEFT)) sel = 0;
    if (KeyFired(BTN_RIGHT)) sel = 1;
    if (sel != d->sel) {
      d->sel = sel;
      DrawFooter(d);
    }
  } else {
    if (KeyFired(BTN_LEFT)) ScrollBy(&d->scroll, -viewH);
    if (KeyFired(BTN_RIGHT)) ScrollBy(&d->scroll, viewH);
  }

  if (KeyPressed(BTN_START) && d->action) d->action(d->actionCtx);

  if (d->button) {
    if (KeyPressed(BTN_A)) {
      d->pressed = true;
      DrawFooter(d);
    }
    if (KeyReleased(BTN_A) && d->pressed) {
      d->chose = !d->withOK || d->sel == 0;  // OK just closes
      return true;
    }
  }

  if (KeyPressed(BTN_B)) return true;
  return false;
}

// the shared run; `button` (nil = none) reserves the footer strip and
// reports how the dialog closed
static bool RunDetail(char *title, char *metaLeft, char *metaRight,
    char *meta2, char *desc, CardActionFn action, void *actionCtx,
    char *button, bool withOK)
{
  // one per run, so a detail opened from another's [Start] action can't
  // clobber the outer one
  CardDetail *d = Alloc(sizeof(CardDetail));
  i16 lh = LineHeight();
  Rect b;
  SetRect(&b, 4, 4, SCREEN_W - 4, SCREEN_H - 4);
  InitView((View*)d, &b, DetailDraw, DetailInput, nil, nil);
  d->title = title;
  d->metaLeft = metaLeft && metaLeft[0] ? metaLeft : nil;
  d->metaRight = metaRight && metaRight[0] ? metaRight : nil;
  d->meta2 = meta2 && meta2[0] ? meta2 : nil;
  d->desc = desc;
  d->action = action;
  d->actionCtx = actionCtx;
  d->button = button && button[0] ? button : nil;
  d->withOK = withOK && d->button;
  d->sel = 1;  // OK, when there is one
  d->pressed = false;
  d->chose = false;

  /*
  The scroll view runs from under the title bar to the bottom, flush against
  the window's 3px border; the header scrolls with the text. Padding is
  internal: the content view's children are inset in content coordinates.
  A footer button claims its strip from the bottom.
  */
  i16 footerH = FooterH(d);
  Rect scrollBounds;
  SetRect(&scrollBounds, b.left + 3, b.top + 3 + DialogTitleHeight(),
      b.right - 3, (i16)(b.bottom - 3 - footerH));

  i16 contentW = scrollBounds.right - SCROLL_BAR_WIDTH - scrollBounds.left;
  i16 metaH = HeaderLines(d)*lh;
  i16 headerH = detailPad + metaH + (metaH ? 3 + 4 : 0);
  i16 textW = contentW - 2*detailPad;

  Rect textBounds;
  SetRect(&textBounds, detailPad, headerH, detailPad + textW, headerH);
  InitTextView(&d->text, &textBounds, d->desc);

  i16 contentH = headerH + TextViewHeight(&d->text) + detailPad;
  Rect contentBounds;
  SetRect(&contentBounds, 0, 0, contentW, contentH);
  InitView(&d->content, &contentBounds, ContentDraw, nil, nil, nil);
  InitScrollView(&d->scroll, &scrollBounds, &d->content, contentH);

  HoldIdleSleep(true);  // someone may be reading
  Run((View*)d);
  HoldIdleSleep(false);

  FreeTextView(&d->text);
  Free(d->desc);
  bool chose = d->chose;
  Free(d);
  return chose;
}

void RunCardDetail(char *title, char *metaLeft, char *metaRight,
    char *meta2, char *desc, CardActionFn action, void *actionCtx)
{
  RunDetail(title, metaLeft, metaRight, meta2, desc, action, actionCtx, nil, false);
}

// the footer-button presentation (the scan preview's "Add"): true when
// the button closed it, false for [B]
bool RunCardDetailButton(char *title, char *metaLeft, char *metaRight,
    char *meta2, char *desc, char *button)
{
  return RunDetail(title, metaLeft, metaRight, meta2, desc, nil, nil, button, false);
}

// the kind details -----------------------------------------------------

// a def's description under the fetch-show-free contract; a card may
// carry none, and Free of the static "" is a no-op
static char *DefDescription(Card *def)
{
  char *desc = CardDescription(def);
  return desc ? desc : "";
}

// the item header: category on the first line; the flag words on a
// second line when the def has any
static char *ItemMetaCategory(Card *def)
{
  u32 category = CardStringHash(def, HashStr("category"));
  return category ? GetString(category) : nil;
}

static char *ItemMetaFlags(Card *def)
{
  u32 flags = ItemFlags(def);
  bool wear = (flags & ITEM_WEARABLE) != 0;
  bool attune = (flags & ITEM_ATTUNABLE) != 0;
  if (wear && attune) return "Wearable, requires attunement";
  if (wear) return "Wearable";
  if (attune) return "Requires attunement";
  return nil;
}

void RunItemDefDetail(Card *def)
{
  RunCardDetail(VariantLabel(def->id, CardVariant(def)), ItemMetaCategory(def),
      nil, ItemMetaFlags(def),
      DefDescription(def), nil, nil);
}

// the scan preview's presentation: the item detail with a footer button
bool RunItemDefDetailButton(Card *def, char *button)
{
  return RunCardDetailButton(VariantLabel(def->id, CardVariant(def)), ItemMetaCategory(def),
      nil, ItemMetaFlags(def),
      DefDescription(def), button);
}

// the feature header: its category and its first level, "Wizard, Level 3";
// either alone, or nothing
static char *FeatureMeta(Card *def, char *buf, u32 size)
{
  u32 category = CardStringHash(def, HashStr("category"));
  i32 level = CardInt(def, HashStr("level"), 0);
  char *end = buf + size - 1;
  char *cur = StrAppend(buf, end, category ? GetString(category) : "");
  if (level > 0) {
    if (category) cur = StrAppend(cur, end, ", ");
    cur = StrAppend(cur, end, "Level ");
    if (cur + 11 < end) *NumToString(level, cur) = 0;
  }
  return buf[0] ? buf : nil;
}

void RunFeatureDefDetail(Card *def)
{
  char meta[44];
  RunCardDetail(VariantLabel(def->id, CardVariant(def)), FeatureMeta(def, meta, sizeof meta), nil, nil,
      DefDescription(def), nil, nil);
}

// the scan preview's presentation: the feature detail with a footer button
bool RunFeatureDefDetailButton(Card *def, char *button)
{
  char meta[44];
  return RunCardDetailButton(VariantLabel(def->id, CardVariant(def)), FeatureMeta(def, meta, sizeof meta),
      nil, nil, DefDescription(def), button);
}

// the Features page's detail: the button (Pin) and OK, OK the default
bool RunFeatureDefDetailChoice(Card *def, char *button)
{
  char meta[44];
  return RunDetail(VariantLabel(def->id, CardVariant(def)), FeatureMeta(def, meta, sizeof meta),
      nil, nil, DefDescription(def), nil, nil, button, true);
}

// the effect header: its category (Conditions, Senses…), as the other
// kinds show theirs
static char *EffectMeta(Card *def)
{
  u32 category = CardStringHash(def, HashStr("category"));
  return category ? GetString(category) : nil;
}

void RunEffectDefDetail(Card *def)
{
  RunCardDetail(VariantLabel(def->id, CardVariant(def)), EffectMeta(def), nil, nil,
      DefDescription(def), nil, nil);
}

// the scan preview's presentation: the effect detail with a footer button
bool RunEffectDefDetailButton(Card *def, char *button)
{
  return RunCardDetailButton(VariantLabel(def->id, CardVariant(def)), EffectMeta(def),
      nil, nil, DefDescription(def), button);
}

// The generic "Spell" tracker routes to its spell's card — the def has no
// prose of its own; every authored effect shows its own. The instance
// label titles it, so a versioned card reads "Bless (Cleric)".
void RunEffectDetail(Effect *effect)
{
  if (effect->def->id == HashStr("Spell")) {
    Card *spell = FindSpell(effect->variant);
    if (spell) {
      RunSpellDetail(spell);
      return;
    }
  }
  RunCardDetail(InstanceLabel(effect), EffectMeta(effect->def), nil, nil,
      DefDescription(effect->def), nil, nil);
}

// resolves an entity — a hook owner, an offer's card — through the kind
// chain and shows its card; unknown entities show nothing
void ShowCardDetail(void *entity)
{
  if (!entity) return;
  Item *item = ItemForEntity(entity);
  if (item) {
    RunItemDefDetail(item->def);
    return;
  }
  Feature *feat = FeatureForEntity(entity);
  if (feat) {
    RunFeatureDefDetail(feat->def);
    return;
  }
  Effect *effect = EffectForEntity(entity);
  if (effect) {
    RunEffectDetail(effect);
    return;
  }
  Card *spell = SpellForEntity(entity);
  if (spell) RunSpellDetail(spell);
}

// the card of a kind a row's label names, its variant apart ("Magic
// Initiate (Wizard)"), or nil
static Card *LabeledCard(u8 kind, char *label)
{
  Card *card = FindCard(kind, HashStr(label));
  if (card) return card;
  char name[40];
  u32 n = 0;
  while (label[n] && n < sizeof name - 1 && !(label[n] == ' ' && label[n + 1] == '(')) {
    name[n] = label[n];
    n++;
  }
  name[n] = 0;
  return label[n] ? FindCard(kind, HashStr(name)) : nil;
}

/*
[Select] on a list's row, by its label: the card it names. Cards of two kinds
can share a name (Shield), so the kind that names the most of the list wins.
*/
void ShowRowCard(MenuItem *items, u32 num, u32 row)
{
  static const u8 kinds[] = {'S', 'F', 'E', 'I'};
  Card *card = nil;
  u32 best = 0;
  for (u32 k = 0; k < ArrayCount(kinds); k++) {
    Card *c = LabeledCard(kinds[k], items[row].label);
    if (!c) continue;
    u32 named = 0;
    for (u32 i = 0; i < num; i++) named += LabeledCard(kinds[k], items[i].label) != nil;
    if (named <= best) continue;
    best = named;
    card = c;
  }
  if (!card) return;
  switch (card->type) {
  case 'S': RunSpellDetail(card); break;
  case 'F': RunFeatureDefDetail(card); break;
  case 'E': RunEffectDefDetail(card); break;
  case 'I': RunItemDefDetail(card); break;
  }
}

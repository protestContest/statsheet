#include "kit.h"
#include "effect.h"
#include "feature.h"
#include "item.h"
#include "spells.h"
#include "ui.h"
#include "views.h"

/*
The card detail: the universal [Select] answer — any UI element that comes
from a card opens its definition. One dialog serves every kind: title, up
to two compact metadata lines, a rule, and the description as wrapped,
scrollable text (the spell detail's layout, generalized).

Descriptions are stored compressed — ROM resources and scanned-card blocks
alike — so the caller fetches the text for display and this view frees it
on close. A ROM def's resident string rides the same contract: freeing a
pointer outside the allocator's domain is a no-op.
*/

typedef struct {
  View asView;
  char *title;
  char *meta1, *meta2;  // optional compact header lines
  char *desc;           // owned: freed on close
  CardActionFn action;  // optional [Start] hook (the spell actions menu)
  void *actionCtx;
  View content;
  TextView text;
  ScrollView scroll;
} CardDetail;

static CardDetail detail;
static bool inited = false;

#define detailPad 6

static i16 MetaLines(CardDetail *d)
{
  return (d->meta1 ? 1 : 0) + (d->meta2 ? 1 : 0);
}

// the scrolling content: metadata header, a rule, then the description
static void ContentDraw(View *view)
{
  CardDetail *d = &detail;
  FontInfo info;
  GetFontInfo(&info);
  i16 lh = LineHeight();
  i16 left = view->bounds.left + detailPad;
  i16 y = view->bounds.top + detailPad;

  SetColor(BLACK);
  if (d->meta1) {
    MoveTo(left, y + info.ascent);
    Print(d->meta1);
    y += lh;
  }
  if (d->meta2) {
    MoveTo(left, y + info.ascent);
    Print(d->meta2);
    y += lh;
  }
  if (MetaLines(d)) {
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
}

static bool DetailInput(View *view, u16 input)
{
  CardDetail *d = (CardDetail*)view;
  i16 viewH = d->scroll.asView.bounds.bottom - d->scroll.asView.bounds.top;

  if (KeyFired(BTN_UP)) ScrollBy(&d->scroll, -LineHeight());
  if (KeyFired(BTN_DOWN)) ScrollBy(&d->scroll, LineHeight());
  if (KeyFired(BTN_LEFT)) ScrollBy(&d->scroll, -viewH);
  if (KeyFired(BTN_RIGHT)) ScrollBy(&d->scroll, viewH);

  if (KeyPressed(BTN_START) && d->action) d->action(d->actionCtx);

  if (KeyPressed(BTN_B)) return true;
  return false;
}

void RunCardDetail(char *title, char *meta1, char *meta2, char *desc,
    CardActionFn action, void *actionCtx)
{
  if (!inited) {
    Rect z = {0, 0, 0, 0};
    InitView((View*)&detail, &z, DetailDraw, DetailInput, nil, nil);
    inited = true;
  }

  i16 lh = LineHeight();
  Rect b;
  SetRect(&b, 4, 4, SCREEN_W - 4, SCREEN_H - 4);
  detail.asView.bounds = b;
  detail.title = title;
  detail.meta1 = meta1 && meta1[0] ? meta1 : nil;
  detail.meta2 = meta2 && meta2[0] ? meta2 : nil;
  detail.desc = desc;
  detail.action = action;
  detail.actionCtx = actionCtx;

  /*
  The scroll view runs from under the title bar to the bottom, flush against
  the window's 3px border; the header scrolls with the text. Padding is
  internal: the content view's children are inset in content coordinates.
  */
  Rect scrollBounds;
  SetRect(&scrollBounds, b.left + 3, b.top + 3 + DialogTitleHeight(),
      b.right - 3, b.bottom - 3);

  i16 contentW = scrollBounds.right - SCROLL_BAR_WIDTH - scrollBounds.left;
  i16 metaH = MetaLines(&detail)*lh;
  i16 headerH = detailPad + metaH + (metaH ? 3 + 4 : 0);
  i16 textW = contentW - 2*detailPad;

  Rect textBounds;
  SetRect(&textBounds, detailPad, headerH, detailPad + textW, headerH);
  InitTextView(&detail.text, &textBounds, detail.desc);

  i16 contentH = headerH + TextViewHeight(&detail.text) + detailPad;
  Rect contentBounds;
  SetRect(&contentBounds, 0, 0, contentW, contentH);
  InitView(&detail.content, &contentBounds, ContentDraw, nil, nil, nil);
  InitScrollView(&detail.scroll, &scrollBounds, &detail.content, contentH);

  Run((View*)&detail);

  FreeTextView(&detail.text);
  Free(detail.desc);
  detail.desc = nil;
}

// the kind details -----------------------------------------------------

// a def's description under the fetch-show-free contract; a card may
// carry none, and Free of the static "" is a no-op
static char *DefDescription(Card *def)
{
  char *desc = CardDescription(def);
  return desc ? desc : "";
}

void RunItemDefDetail(Card *def)
{
  char *meta = nil;
  u32 flags = ItemFlags(def);
  bool wear = (flags & ITEM_WEARABLE) != 0;
  bool attune = (flags & ITEM_ATTUNABLE) != 0;
  if (wear && attune) meta = "Wearable, requires attunement";
  else if (wear) meta = "Wearable";
  else if (attune) meta = "Requires attunement";
  RunCardDetail(GetString(def->id), meta, nil, DefDescription(def), nil, nil);
}

void RunFeatureDefDetail(Card *def)
{
  RunCardDetail(GetString(def->id), nil, nil, DefDescription(def), nil, nil);
}

void RunEffectDefDetail(Card *def)
{
  RunCardDetail(GetString(def->id), nil, nil, DefDescription(def), nil, nil);
}

// The generic "Spell" tracker routes to its spell's card — the def has no
// prose of its own; every authored effect shows its own. The instance
// label titles it, so a versioned card reads "Bless (Cleric)".
void RunEffectDetail(Effect *effect)
{
  if (effect->def->id == HashStr("Spell")) {
    Card *spell = FindSpell(effect->version);
    if (spell) {
      RunSpellDetail(spell);
      return;
    }
  }
  RunCardDetail(effect->label, nil, nil, DefDescription(effect->def), nil, nil);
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

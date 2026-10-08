#include "kit.h"
#include "ui.h"
#include "views.h"
#include "card.h"
#include "reader.h"
#include "spells.h"
#include "feature.h"
#include "item.h"
#include "effect.h"
#include "save.h"

/*
The scan flow (design.md "Data Cards"): a "Scan Card" action-menu entry
opens this dialog, which reflects the reader's state and keeps a scan
window open — re-commanding SCAN whenever the reader's window times out
back to sleep — until a tag arrives or the player dismisses with [B]
(which sends SLEEP so the field powers off at once). A verified payload
closes the dialog into the preview: the card detail with an "Add"
footer button — Add commits (define + assign + save checkpoint), [B]
discards the scan, defining nothing; no separate commit menu.
Committing runs through CommitPreview (dedup against ROM and prior
scans). The flow then returns to scanning for the next card.
*/

typedef struct {
  View asView;
  ReaderState state;
  bool got;  // a payload arrived; run the preview after the dialog closes
} ScanDialog;

static char *StateText(ReaderState s)
{
  switch (s) {
  case READER_ABSENT:   return "No reader connected";
  case READER_SLEEPING: return "Reader sleeping";
  case READER_SCANNING: return "Tap a card...";
  case READER_READING:  return "Reading...";
  case READER_READY:    return "Reading...";
  }
  return "";
}

static void ScanDraw(View *view)
{
  ScanDialog *d = (ScanDialog*)view;
  FontInfo info;
  GetFontInfo(&info);

  DrawWindow(&view->bounds);
  DrawDialogTitle(&view->bounds, "Scan Card");

  Rect line;
  SetRect(&line, view->bounds.left + 3, view->bounds.top + 3 + DialogTitleHeight(),
      view->bounds.right - 3, view->bounds.bottom - 3);
  SetBackground(WIN_BG);
  EraseRect(&line);

  char *text = StateText(d->state);
  SetColor(BLACK);
  MoveTo((view->bounds.left + view->bounds.right)/2 - (i16)TextWidth(text)/2,
      view->bounds.top + 3 + DialogTitleHeight() + 8 + info.ascent);
  Print(text);
}

static bool ScanInput(View *view, u16 input)
{
  ScanDialog *d = (ScanDialog*)view;

  // one poll per frame (the Run loop is VSync-paced); the reader's window
  // timing out back to sleep gets a fresh SCAN, so scanning is continuous
  ReaderState s = ReaderPoll();
  if (s == READER_READY) {
    d->got = true;
    return true;
  }
  if (s == READER_SLEEPING) ReaderScan();
  if (s != d->state) {
    d->state = s;
    ScanDraw(view);
  }

  if (KeyPressed(BTN_B)) {
    ReaderSleep();  // close the window now; don't wait out the timeout
    return true;
  }
  return false;
}

// the assign step, per kind, with the scanned card's own variant (spells
// have none); learning and granting are no-ops when already assigned
// (model.md "Adding cards"): a scanned card's setup rows open as they do when
// added by hand: an item's or effect's on their own, a feature's on its
// level's checklist
static void AssignPrimary(u8 type, u32 id, u32 variant)
{
  Card *def = FindCard(type, id);
  if (!def) return;
  switch (type) {
  case 'S': LearnSpell(id, 0); break;
  case 'I': {
    Item *item = ItemById(AddItem(id, 1, variant));
    if (item) RunFeatureSetup(item, GetString(id));
    break;
  }
  case 'F':
    if (!FeatureGranted(def)) OpenFeatureSetup(GrantFeatureVersion(def, variant));
    break;
  case 'E': {
    Effect *e = AddEffect(id, variant, 0);
    if (e) RunFeatureSetup(e, GetString(id));
    break;
  }
  }
}

static char *KindName(u8 type)
{
  switch (type) {
  case 'S': return "Spell";
  case 'I': return "Item";
  case 'F': return "Feature";
  case 'E': return "Effect";
  }
  return "Card";
}

// a preview card's description under the detail view's fetch-show-free
// contract; "" for a card without prose (Free of the literal is a no-op)
static char *PreviewDescription(Card *c)
{
  char *desc = CardDescription(c);
  return desc ? desc : "";
}

// the preview: the card detail IS the commit surface — its "Add" footer
// commits, [B] discards the scan, defining nothing
static void RunScanPreview(void)
{
  u32 plen;
  u8 *payload = ReaderPayload(&plen);
  CardPreview p = PreviewCardPayload(payload, plen);
  if (VecCount(p.cards) == 0) {
    DiscardPreview(&p);
    Alert("Unreadable card");
    return;
  }

  Card *primary = p.cards[0];
  u8 type = primary->type;
  u32 id = primary->id;
  // read from the scanned copy: the commit may resolve to the ROM's card
  u32 variant = CardVariant(primary);

  // the preview presents the kind's own detail dialog, footer added — a
  // spell shows the spell header, an item its category and flags, a
  // feature its category or class membership, an effect its category; the
  // generic fallback covers an unexpected kind byte
  bool add;
  if (type == 'S') {
    add = RunSpellDetailButton(primary, "Add");
  } else if (type == 'I') {
    add = RunItemDefDetailButton(primary, "Add");
  } else if (type == 'F') {
    add = RunFeatureDefDetailButton(primary, "Add");
  } else if (type == 'E') {
    add = RunEffectDefDetailButton(primary, "Add");
  } else {
    add = RunCardDetailButton(GetString(id), KindName(type), nil, nil,
        PreviewDescription(primary), "Add");
  }
  if (!add) {
    DiscardPreview(&p);
    return;
  }

  // Add: define everything the card carries (primary + companions,
  // deduped), assign the primary, and checkpoint the save (design.md
  // "Data Cards")
  CommitPreview(&p);
  AssignPrimary(type, id, variant);
  SaveGame();
}

void RunScanDialog(void)
{
  InitReader();

  while (true) {
    ScanDialog d;
    d.state = READER_SCANNING;
    d.got = false;

    i16 w = 150;
    i16 h = 3 + DialogTitleHeight() + 8 + LineHeight() + 12;
    Rect b;
    b.left = SCREEN_W/2 - w/2;
    b.top = SCREEN_H/2 - h/2;
    b.right = b.left + w;
    b.bottom = b.top + h;
    InitView(&d.asView, &b, ScanDraw, ScanInput, nil, nil);

    ReaderScan();
    Run(&d.asView);
    if (!d.got) return;  // dismissed; SLEEP already sent

    // handle the card, then go around for the next tap
    RunScanPreview();
  }
}

#include "kit.h"
#include "sprite.h"
#include "ui.h"
#include "stats.h"
#include "spells.h"
#include "feature.h"
#include "card.h"
#include "item.h"
#include "save.h"
#include "views.h"

/*
The create-character view (design.md "Character Creation"): the onboarding
rail. The screen splits into a LEFT COLUMN (window gray, fitted to the
longest step label, edged like a modal window) holding a vertically
centered checklist of the creation steps — Name, Class, Background,
Species, Languages, Ability Scores, Details, Done — and a right column of
the ordinary field where each step's dialogs run.

The rail navigates freely: [Up]/[Down] move, [A] runs the selected step,
and completing a step through its own Done AUTO-LAUNCHES the next one, so
a straight run walks Name -> Done without touching the rail. [B] inside a
step returns to the rail instead (choose any step, revisit a finished one
— every step is sticky and remembers its choices); [B] on the rail leaves
creation for the splash, behind a confirm when anything has been entered.
The final Done requires a name, expands starting equipment, sets HP whole,
and writes the record; nothing persists before it.

Creation is NOT a level-up: Level is set to 1 directly, each pick sets its
origin stat (Class/Species/Background), and the grant sweep pulls in the
matching features the MOMENT a stat lands (no onlevelup runs). The picks'
non-interactive work lands immediately through onadd; every choice defers
to the Details sitting. Abandoning creation scrubs the half-built
character (RunCreateCharacter's exit).
*/

#define rowGap     4
#define railGutter 22  // cursor sprite, then the check, then the labels
#define railPad    4   // between the labels and the border
#define railEdge   3   // the window-style right border

enum {
  ROW_NAME,
  ROW_CLASS,
  ROW_BG,
  ROW_SPECIES,
  ROW_LANG,
  ROW_ABILITIES,
  ROW_DETAILS,
  ROW_DONE,
  NUM_ROWS,
};

static char *rowLabels[NUM_ROWS] = {
  "Name", "Class", "Background", "Species", "Languages", "Ability Scores",
  "Features", "Done",
};

// the Choose-2 standard languages (Common is automatic, set at view open)
static char *langLabels[] = {"Common Sign", "Draconic", "Dwarvish",
    "Elvish", "Giant", "Gnomish", "Goblin", "Halfling", "Orc"};
static char *langStats[] = {"LangCommonSign", "LangDraconic", "LangDwarvish",
    "LangElvish", "LangGiant", "LangGnomish", "LangGoblin", "LangHalfling",
    "LangOrc"};
#define NUM_LANGS 9

typedef struct {
  View asView;
  char name[16];
  bool done[NUM_ROWS];
  Card *klass;
  Card *background;
  Card *species;
  bool langPicked[NUM_LANGS];  // the player's own Choose-2 (delta memory)
  u32 sel;
  bool created;
  bool started;  // the Name step auto-opens on the first frame
} CreateView;

// fitted to the longest label plus the gutter, padding, and border
static i16 RailWidth(void)
{
  i16 w = 0;
  for (u32 i = 0; i < NUM_ROWS; i++) {
    w = Max(w, (i16)TextWidth(rowLabels[i]));
  }
  return (i16)(railGutter + w + railPad + railEdge);
}

static i16 RowTop(u32 row)
{
  i16 pitch = (i16)(LineHeight() + rowGap);
  i16 top = (i16)((SCREEN_H - NUM_ROWS*pitch)/2);
  return (i16)(top + (i16)row*pitch);
}

static void PlaceRailCursor(CreateView *cv)
{
  PlaceListCursor(2, RowTop(cv->sel) + (LineHeight() - 8)/2 + 1);
}

static void DrawCreate(View *view)
{
  CreateView *cv = (CreateView*)view;
  FontInfo info;
  GetFontInfo(&info);

  i16 rw = RailWidth();
  Rect rail = {0, 0, (i16)(rw - railEdge), SCREEN_H};
  FillRect(&rail, WIN_BG);
  // the right border, layered like a modal window's frame: the mid tone
  // against the gray, the two dark lines against the field
  Rect edge = {(i16)(rw - railEdge), 0, (i16)(rw - railEdge + 1), SCREEN_H};
  FillRect(&edge, RGB(90,90,90));
  edge.left += 1;
  edge.right = rw;
  FillRect(&edge, RGB(48,48,48));
  Rect field = {rw, 0, SCREEN_W, SCREEN_H};
  FillRect(&field, BG);

  for (u32 i = 0; i < NUM_ROWS; i++) {
    DrawListRow(railGutter, rw - railEdge - railPad, RowTop(i) + info.ascent,
        rowLabels[i], nil, cv->done[i], cv->done[i]);
  }
}

/*
Pick one origin from the `type:`-marked cards of a kind (type: class /
background / species) — the creation menus. [Select] reads the card;
`current` (the standing pick, or nil) opens preselected. Returns the
picked def, or nil on [B].
*/
static Card **pickFeatureDefs;

static void PickFeatureSelect(Menu *menu, i32 index)
{
  if (pickFeatureDefs) RunFeatureDefDetail(pickFeatureDefs[index]);
}

static Card *PickTypeFeature(char *title, char *typeStr, Card *current)
{
  u32 hType = HashStr("type");
  u32 want = HashStr(typeStr);
  Card **defs = Alloc(NumCardsOfType('F') * sizeof(Card*));
  MenuItem *items = Alloc(NumCardsOfType('F') * sizeof(MenuItem));
  u32 count = 0;
  for (u32 i = 0; i < NumCardsOfType('F'); i++) {
    Card *def = CardOfTypeAt('F', i);
    if (CardStringHash(def, hType) != want) continue;
    defs[count] = def;
    items[count].label = GetString(def->id);
    items[count].handler = nil;
    items[count].detail = nil;
    items[count].disabled = false;
    count++;
  }
  Menu menu;
  InitMenuTitled(&menu, title, items, count);
  menu.onSelect = PickFeatureSelect;
  if (current) {
    for (u32 i = 0; i < count; i++) {
      if (defs[i] == current) menu.selected = i;
    }
  }
  pickFeatureDefs = defs;
  i32 choice = RunMenu(&menu);
  pickFeatureDefs = 0;
  Card *picked = choice >= 0 ? defs[choice] : nil;
  Free(items);
  Free(defs);
  return picked;
}

// revoke every sweep-granted member of `value` on the membership `axisHash`
// — the old origin's cascade when a pick is switched (the sweep is
// grant-only, so a switch unwinds the stale members here)
static void RevokeMembersOf(u32 axisHash, u32 value)
{
  if (!value) return;
  for (;;) {
    Feature **granted = GrantedFeatures();
    Card *victim = nil;
    for (u32 i = 0; i < VecCount(granted); i++) {
      if (CardStringHash(granted[i]->def, axisHash) == value) {
        victim = granted[i]->def;
        break;
      }
    }
    if (!victim) break;
    RevokeFeature(victim);  // cascades; re-scan the (mutated) granted vec
  }
}

/*
An origin pick step (Class / Background / Species) is STICKY: the pick
sets its origin stat, whose observer sweeps in the matching member
features, and the origin card is granted itself (its onadd runs, its setup
rows surface later in Details — never a nested dialog here). Re-picking a
DIFFERENT card unwinds the old one: its cascade (RevokeFeature) plus the
stale sweep members (RevokeMembersOf); the new stat re-sweeps.
*/
static bool RunPickStep(char *title, char *typeStr, char *originStat,
    Card **slot)
{
  Card *pick = PickTypeFeature(title, typeStr, *slot);
  if (!pick) return false;
  if (pick == *slot) return true;  // re-picked the same card: nothing changes
  if (*slot) {
    u32 old = (*slot)->id;
    RevokeFeature(*slot);
    RevokeMembersOf(HashStr(typeStr), old);
  }
  *slot = pick;
  UpdateStat(GetStat(originStat), (i32)pick->id);  // observer -> grant sweep
  GrantFeatureQuiet(pick, 0);  // the origin card itself, immediate onadd
  return true;
}

/*
Languages: the Choose-2 over the standard table (Common is automatic). The
Lang* stats are COUNTERS — positive = known, stacking with any species /
background grant — so the step applies DELTAS against its own remembered
picks (cv->langPicked), never absolute writes. Returns completed once two
are chosen.
*/
static bool RunLanguages(CreateView *cv)
{
  bool checked[NUM_LANGS + 1];
  for (u32 i = 0; i < NUM_LANGS; i++) checked[i] = cv->langPicked[i];
  if (!RunMultiChoose("Languages", "languages", langLabels, NUM_LANGS, 2,
      checked, nil)) {
    // [B] cancels: the standing picks keep their deltas
    u32 kept = 0;
    for (u32 i = 0; i < NUM_LANGS; i++) {
      if (cv->langPicked[i]) kept++;
    }
    return kept == 2;
  }

  u32 count = 0;
  for (u32 i = 0; i < NUM_LANGS; i++) {
    if (checked[i] != cv->langPicked[i]) {
      Stat *s = GetStat(langStats[i]);
      UpdateStat(s, StatEffective(s) + (checked[i] ? 1 : -1));
      cv->langPicked[i] = checked[i];
    }
    if (cv->langPicked[i]) count++;
  }
  return count == 2;
}

// runs one rail step; true = it completed through its own Done
static bool RunRow(CreateView *cv, u32 row)
{
  switch (row) {
  case ROW_NAME:
    return RunKeyboard("Character Name", cv->name, 15) && cv->name[0];
  case ROW_CLASS:
    return RunPickStep("Class", "class", "Class", &cv->klass);
  case ROW_BG:
    return RunPickStep("Background", "background", "Background",
        &cv->background);
  case ROW_SPECIES:
    return RunPickStep("Species", "species", "Species", &cv->species);
  case ROW_LANG:
    return RunLanguages(cv);
  case ROW_ABILITIES:
    // resume shows the committed assignment; a first visit starts blank
    // (the dev-seeded stats would otherwise read as a pre-made spread)
    return RunAbilityPicker(cv->done[ROW_ABILITIES]);
  case ROW_DETAILS:
    // the consolidated choice sheet: every granted card's pending setup
    // rows, background -> species -> class order (offers.c orders them)
    OfferReset();
    PushPendingSetup(0);
    return RunOfferChecklist("Features");
  case ROW_DONE: {
    if (!cv->name[0]) {
      Alert("Name your character first");
      return false;
    }
    // starting equipment: the class + background option-A `contains:`
    // manifests, deduped at max quantity, plus their gold attribute
    u32 hContains = HashStr("contains");
    u32 hGold = HashStr("gold");
    char *cm = cv->klass ? CardCode(cv->klass, hContains) : nil;
    char *bm = cv->background ? CardCode(cv->background, hContains) : nil;
    ExpandStartingEquipment(cm, bm);
    i32 gold = 0;
    if (cv->klass) gold += CardInt(cv->klass, hGold, 0);
    if (cv->background) gold += CardInt(cv->background, hGold, 0);
    UpdateStat(GetStat("Gold"), gold);
    // a fresh character starts whole (HP's calc is TmpHP; the max lands
    // in the adjustment, like healing does)
    UpdateStat(GetStat("HP"), StatValue("MaxHP"));
    CreateSave(cv->name);
    cv->created = true;
    return true;
  }
  }
  return false;
}

static bool AnyProgress(CreateView *cv)
{
  for (u32 i = 0; i < NUM_ROWS; i++) {
    if (cv->done[i]) return true;
  }
  if (cv->name[0] || cv->klass || cv->species || cv->background) return true;
  for (u32 i = 0; i < NUM_LANGS; i++) if (cv->langPicked[i]) return true;
  return false;
}

// Run steps from `row`, each completion auto-launching the next; the base
// repaints between steps — fresh check, advanced cursor — so each chained
// dialog opens over a current rail. Stops at a step the player backed out
// of, or AT Done (finishing is the player's own press). Returns whether
// the character was created.
static bool RunStepsFrom(CreateView *cv, View *view, u32 row)
{
  for (;;) {
    bool completed = RunRow(cv, row);
    if (cv->created) return true;
    if (row == ROW_NAME) cv->done[ROW_NAME] = cv->name[0] != 0;
    else if (row != ROW_DONE && completed) cv->done[row] = true;
    if (completed) row++;
    cv->sel = row;
    DrawCreate(view);
    ShowListCursor();
    PlaceRailCursor(cv);
    if (!completed) break;
    if (row == ROW_DONE) break;
  }
  return false;
}

static bool CreateInput(View *view, u16 input)
{
  CreateView *cv = (CreateView*)view;

  // the Name step opens itself the first time the view is polled, so New
  // Game lands the player straight on the keyboard
  if (!cv->started) {
    cv->started = true;
    if (RunStepsFrom(cv, view, ROW_NAME)) return true;
    return false;
  }

  if (KeyFired(BTN_UP)) {
    cv->sel = (cv->sel + NUM_ROWS - 1) % NUM_ROWS;
    PlaceRailCursor(cv);
  }
  if (KeyFired(BTN_DOWN)) {
    cv->sel = (cv->sel + 1) % NUM_ROWS;
    PlaceRailCursor(cv);
  }
  if (KeyPressed(BTN_A) || KeyPressed(BTN_START)) {
    // Run the selected step; each completion auto-launches the next, a
    // [B] anywhere drops back to the rail.
    if (RunStepsFrom(cv, view, cv->sel)) return true;
  }
  if (KeyPressed(BTN_B)) {
    if (!AnyProgress(cv)) return true;
    if (RunConfirm("Abandon this character?", "Abandon", "Stay")) return true;
    DrawCreate(view);
    ShowListCursor();
    PlaceRailCursor(cv);
  }
  return false;
}

static void CreateActivate(View *view, bool active)
{
  CreateView *cv = (CreateView*)view;
  if (!active) {
    HideListCursor();
    return;
  }
  PlaceRailCursor(cv);
  ShowListCursor();
}

bool RunCreateCharacter(void)
{
  CreateView cv = {0};

  // creation is not a level-up: Level goes straight to 1, and each origin
  // pick's stat write sweeps in its features (no card fires a grant)
  UpdateStat(GetStat("Level"), 1);
  // Common is automatic (a counter delta, reverted on abandon)
  Stat *common = GetStat("LangCommon");
  UpdateStat(common, StatEffective(common) + 1);

  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  InitView(&cv.asView, &bounds, DrawCreate, CreateInput, CreateActivate, nil);
  Run(&cv.asView);

  if (!cv.created) {
    // creation abandoned: scrub the half-built character — revokes
    // cascade (bumps, feats, learned spells), the spellbook resets, the
    // origin stats and the languages this rail set return to zero, and
    // Level returns to 0 (so a re-entry sweeps fresh)
    while (VecCount(GrantedFeatures()) > 0) {
      Feature **granted = GrantedFeatures();
      RevokeFeature(granted[VecCount(granted) - 1]->def);
    }
    ResetSpellbook();
    UpdateStat(GetStat("Level"), 0);
    UpdateStat(GetStat("Class"), 0);
    UpdateStat(GetStat("Subclass"), 0);
    UpdateStat(GetStat("Species"), 0);
    UpdateStat(GetStat("Background"), 0);
    UpdateStat(common, StatEffective(common) - 1);
    for (u32 i = 0; i < NUM_LANGS; i++) {
      if (!cv.langPicked[i]) continue;
      Stat *s = GetStat(langStats[i]);
      UpdateStat(s, StatEffective(s) - 1);
    }
  }
  return cv.created;
}

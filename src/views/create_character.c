#include "kit.h"
#include "sprite.h"
#include "ui.h"
#include "stats.h"
#include "spells.h"
#include "feature.h"
#include "card.h"
#include "save.h"
#include "views.h"

/*
The create-character view (design.md "Character Creation"): the onboarding
rail. The screen splits into a LEFT COLUMN (window gray, fitted to the
longest step label, edged like a modal window) holding a vertically
centered checklist of the creation steps — Name, Base Stats, Species,
Background, Spellcasting, Done — and a right column of the ordinary
field where each step's dialogs run.

The rail navigates freely: [Up]/[Down] move, [A] runs the selected step,
and completing a step through its own Done AUTO-LAUNCHES the next one, so
a straight run walks Name -> ... -> Done without touching the rail. [B]
inside a step returns to the rail instead (choose any step, revisit a
finished one — every step is sticky and remembers its choices); [B] on the
rail leaves creation for the splash, behind a confirm when anything has
been entered. The final Done requires a name, sets HP whole, and writes
the record; nothing persists before it.

Creation is NOT a level-up: Level is set to 1 directly and the level-1
kit granted quietly when the view opens; the kit's choices are reached
through the Spellcasting step (its setup checklist: Cantrips, Spellbook,
Prepared Spells). Abandoning creation scrubs the half-built character
(RunCreateCharacter's exit).
*/

#define rowGap     4
#define railGutter 22  // cursor sprite, then the check, then the labels
#define railPad    4   // between the labels and the border
#define railEdge   3   // the window-style right border

enum {
  ROW_NAME,
  ROW_STATS,
  ROW_SPECIES,
  ROW_BG,
  ROW_SKILLS,
  ROW_CLASS,
  ROW_DONE,
  NUM_ROWS,
};

static char *rowLabels[NUM_ROWS] = {
  "Name", "Base Stats", "Species", "Background", "Skills", "Spellcasting",
  "Done",
};

typedef struct {
  View asView;
  char name[16];
  bool done[NUM_ROWS];
  Card *species;
  Card *background;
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
Pick one feature from the defs carrying a marker attribute (species: 1 /
background: 1) — the creation menus. [Select] reads the card; `current`
(the standing pick, or nil) opens preselected. Returns the picked def,
or nil on [B]; the STEP owns granting and the setup checklist.
*/
static Card **pickFeatureDefs;

static void PickFeatureSelect(Menu *menu, i32 index)
{
  if (pickFeatureDefs) RunFeatureDefDetail(pickFeatureDefs[index]);
}

static Card *PickMarkedFeature(char *title, char *marker, Card *current)
{
  u32 hMarker = HashStr(marker);
  Card **defs = Alloc(NumCardsOfType('F') * sizeof(Card*));
  MenuItem *items = Alloc(NumCardsOfType('F') * sizeof(MenuItem));
  u32 count = 0;
  for (u32 i = 0; i < NumCardsOfType('F'); i++) {
    Card *def = CardOfTypeAt('F', i);
    if (!CardInt(def, hMarker, 0)) continue;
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

/*
A pick step (Species / Background) is STICKY: the pick stays granted,
with its setup choices, until a DIFFERENT card is chosen — [B] out of
its setup checklist returns to the rail with everything intact, and
re-choosing it reopens the remembered setup. Choosing another card
revokes the old pick; the engine's SOURCE cascade takes everything its
choices granted with it (a Versatile feat and its claims, the bumps via
onremove). Completed = its setup closed via Done.
*/
static bool RunPickStep(char *title, char *marker, Card **slot)
{
  Card *pick = PickMarkedFeature(title, marker, *slot);
  if (!pick) return false;
  if (*slot && pick != *slot) {
    RevokeFeature(*slot);
    *slot = nil;
  }
  if (!*slot) {
    *slot = pick;
    GrantFeatureQuiet(pick, 0);
  }
  return RunFeatureSetup(GrantFeatureQuiet(pick, 0), GetString(pick->id));
}

// runs one rail step; true = it completed through its own Done
static bool RunRow(CreateView *cv, u32 row)
{
  switch (row) {
  case ROW_NAME:
    return RunKeyboard("Character Name", cv->name, 15) && cv->name[0];
  case ROW_STATS:
    return RunAbilityPicker();
  case ROW_SKILLS: {
    // the Wizard class's Choose-2 skill proficiencies, opened directly as
    // the "Skills" dialog (the same multi-select the card's setup uses)
    Card *wiz = FindCard('F', HashStr("Wizard"));
    if (!wiz) return false;
    static char *labels[] = {"Arcana", "History", "Insight",
        "Investigation", "Medicine", "Nature", "Religion"};
    static char *flags[] = {"ArcanaProf", "HistoryProf", "InsightProf",
        "InvestigationProf", "MedicineProf", "NatureProf", "ReligionProf"};
    static char *slots[] = {"skill1", "skill2"};
    RunChooseProfs(GrantFeatureQuiet(wiz, 0), "Skills",
        "skill proficiencies", labels, flags, 7, slots, 2);
    return true;
  }
  case ROW_CLASS: {
    Card *def = FindCard('F', HashStr("Spellcasting"));
    if (!def) return false;
    return RunFeatureSetup(GrantFeatureQuiet(def, 0), "Spellcasting");
  }
  case ROW_SPECIES:
    if (RunPickStep("Species", "species", &cv->species)) {
      // a species switch may have taken the background with it
      if (cv->background && !FeatureGranted(cv->background)) {
        cv->background = nil;
        cv->done[ROW_BG] = false;
      }
      return true;
    }
    return false;
  case ROW_BG:
    return RunPickStep("Background", "background", &cv->background);
  case ROW_DONE:
    if (!cv->name[0]) {
      Alert("Name your wizard first");
      return false;
    }
    // a fresh character starts whole (HP's calc is TmpHP; the max lands
    // in the adjustment, like healing does)
    UpdateStat(GetStat("HP"), StatValue("MaxHP"));
    CreateSave(cv->name);
    cv->created = true;
    return true;
  }
  return false;
}

static bool AnyProgress(CreateView *cv)
{
  for (u32 i = 0; i < NUM_ROWS; i++) {
    if (cv->done[i]) return true;
  }
  return cv->name[0] || cv->species || cv->background;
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

  // the class kit, up front: Level 1 and the Wizard class card, granted
  // quietly — its onadd runs ^GrantClassFeatures, pulling in the level-1
  // features; their choices are the Spellcasting rail step
  UpdateStat(GetStat("Level"), 1);
  Card *wizard = FindCard('F', HashStr("Wizard"));
  Assert(wizard);
  if (!FeatureGranted(wizard)) GrantFeatureQuiet(wizard, 0);
  // Heroic Inspiration isn't a class feature (no level marker); every
  // fresh character starts with it
  Card *inspiration = FindCard('F', HashStr("Heroic Inspiration"));
  if (inspiration && !FeatureGranted(inspiration)) {
    GrantFeatureQuiet(inspiration, 0);
  }

  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  InitView(&cv.asView, &bounds, DrawCreate, CreateInput, CreateActivate, nil);
  Run(&cv.asView);

  if (!cv.created) {
    // creation abandoned: scrub the half-built character — revokes
    // cascade (bumps, feats, learned spells), the spellbook resets,
    // Level returns to 0
    while (VecCount(GrantedFeatures()) > 0) {
      Feature **granted = GrantedFeatures();
      RevokeFeature(granted[VecCount(granted) - 1]->def);
    }
    ResetSpellbook();
    UpdateStat(GetStat("Level"), 0);
  }
  return cv.created;
}

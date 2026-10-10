#include "views.h"
#include "traps.h"
#include "attack.h"
#include "damage.h"
#include "kit.h"
#include "instance.h"
#include "ui.h"
#include "stats.h"
#include "hooks.h"
#include "save.h"
#include "feature.h"
#include "item.h"
#include "effect.h"
#include "spells.h"
#include "roll.h"

// action menu stubs; each will grow into its dialog flow
static const struct { char *label; char *stat; } saves[] = {
  {"STR Save", "SaveSTR"}, {"DEX Save", "SaveDEX"}, {"CON Save", "SaveCON"},
  {"INT Save", "SaveINT"}, {"WIS Save", "SaveWIS"}, {"CHA Save", "SaveCHA"},
};
static MenuItem saveItems[ArrayCount(saves)];
static Menu saveMenu;

// the check menu: the six abilities (plain checks: the modifier alone),
// then the skills (stats.c's table)
static char *abilityNames[] = {"STR", "DEX", "CON", "INT", "WIS", "CHA"};
static char *abilityChecks[] = {"STR Check", "DEX Check", "CON Check",
  "INT Check", "WIS Check", "CHA Check"};
#define NUM_CHECKS (6 + NUM_SKILLS)
static MenuItem skillItems[NUM_CHECKS];
static char skillMods[NUM_CHECKS][8];
static Menu skillMenu;

static char *modNames[] = {"ModSTR", "ModDEX", "ModCON", "ModINT", "ModWIS", "ModCHA"};

// the menu lists the skills, then the abilities
static char *CheckStat(u32 i)
{
  return i < NUM_SKILLS ? Skills[i].stat : modNames[i - NUM_SKILLS];
}

static char *CheckLabel(u32 i)
{
  return i < NUM_SKILLS ? Skills[i].label : abilityChecks[i - NUM_SKILLS];
}

static u32 CheckName(u32 i)
{
  return HashStr(i < NUM_SKILLS ? Skills[i].stat : abilityNames[i - NUM_SKILLS]);
}

// the chosen check or save, rolled once the menus have closed
static u32 chosenRoll;
static void RunChosenCheck(void) { CheckRoll(chosenRoll, 0, 0); }
static void RunChosenSave(void) { SaveRoll(chosenRoll, 0, 0); }

static void SkillCheckAction(void)
{
  for (u32 i = 0; i < NUM_CHECKS; i++) {
    i32 mod = StatValue(CheckStat(i));
    char *cur = skillMods[i];
    if (mod >= 0) *cur++ = '+';
    *NumToString(mod, cur) = 0;
    skillItems[i].detail = skillMods[i];
  }
  // relayout with the freshly formatted details, keeping the remembered
  // selection across the re-init
  u32 selected = skillMenu.selected;
  InitMenu(&skillMenu, skillItems, ArrayCount(skillItems));
  skillMenu.selected = selected;
  i32 choice = RunMenu(&skillMenu);
  if (choice < 0) return;  // [B]: back to Dice Check
  chosenRoll = CheckName((u32)choice);
  SetPendingMenuLeaf(RunChosenCheck);
}

static void SavingThrowAction(void)
{
  i32 choice = RunMenu(&saveMenu);
  if (choice < 0) return;
  chosenRoll = HashStr(abilityNames[choice]);
  SetPendingMenuLeaf(RunChosenSave);
}

// the amount, through the pipeline; the type is asked only when a typed
// rule needs it (a Resistance), as the DamageType question
static void DamageAction(void)
{
  i32 amount = RunNumberPrompt("Damage", 0, 0, 999);
  if (amount <= 0) return;
  TakeDamage(amount, 0, 0);
}

static void HealAction(void)
{
  Heal(RunNumberPrompt("Heal", 0, 0, 999));
}

static void TempHPAction(void)
{
  GainTempHP(RunNumberPrompt("Temp HP", 0, 0, 999));
}

void RunShortRest(void);
void RunLongRest(void);

static void HealthAction(void)
{
  MenuItem items[5] = {0};
  items[0].label = "Take Damage";
  items[0].handler = DamageAction;
  items[0].leaf = true;
  items[1].label = "Heal";
  items[1].handler = HealAction;
  items[1].leaf = true;
  items[2].label = "Temp HP";
  items[2].handler = TempHPAction;
  items[2].leaf = true;
  items[3].label = "Short Rest";
  items[3].handler = RunShortRest;
  items[3].leaf = true;
  items[4].label = "Long Rest";
  items[4].handler = RunLongRest;
  items[4].leaf = true;
  Menu menu;
  InitMenu(&menu, items, 5);
  RunMenu(&menu);
}

static void RollDiceAction(void)    { RunGenericRoll(); }
// initiative is a Dexterity check (2024)
static bool HasUnattuned(void)
{
  for (u32 n = 0; n < NumItems(); n++) {
    Item *it = ItemAt(n);
    if ((ItemFlags(it->def) & ITEM_ATTUNABLE) && !(it->flags & INST_ATTUNED)) return true;
  }
  return false;
}

// built-in short-rest step: spend one Hit Die (checked once one is spent;
// a dismissed roll spends nothing). Re-runnable to spend more.
static bool SpendOneHitDie(void)
{
  return SpendHitDie() >= 0;
}

// built-in short-rest step: attune one item, refused past MaxAttuned like the
// item menu (design.md "Attunement")
static bool AttuneOne(void)
{
  if (NumAttuned() >= (u32)StatValue("MaxAttuned")) {
    Alert("Attunement limit reached");
    return false;
  }
  MenuItem *items = NewMenuItems(NumItems());
  u32 *idx = Alloc(NumItems() * sizeof(u32));
  u32 num = 0;
  for (u32 n = 0; n < NumItems(); n++) {
    Item *it = ItemAt(n);
    if (!(ItemFlags(it->def) & ITEM_ATTUNABLE) || (it->flags & INST_ATTUNED)) continue;
    items[num].label = GetString(it->def->id);
    items[num].handler = nil;
    items[num].detail = nil;
    items[num].disabled = false;
    idx[num] = n;
    num++;
  }
  i32 choice = -1;
  if (num > 0) {
    Menu menu;
    InitMenu(&menu, items, num);
    choice = RunMenu(&menu);
  }
  if (choice >= 0) SetItemAttuned(idx[choice], true);
  Free(items);
  Free(idx);
  return choice >= 0;
}


/*
A rest (model.md "Resting") is a checklist bracketed by events:
shortrest.start / longrest.start, then the checklist — its built-in steps
and every card's rows — and, once the player finishes it with Done, the
standard effects, the pool refills and shortrest.end / longrest.end.
Backing out of the checklist interrupts the rest: no recharges.
*/
/*
The engine's lines in a rest's Passive effects node: what finishing it will
do (model.md "Resting"), the cards whose uses come back last.
*/
static char restLines[16][40];

#define shortRestRounds 600   // 1 hour
#define longRestRounds  4800  // 8 hours

static void RestLine(u32 n, char *a, char *b)
{
  char *end = restLines[n] + sizeof restLines[n] - 1;
  StrAppend(StrAppend(restLines[n], end, a), end, b);
}

static u32 RestLines(bool longRest)
{
  u32 n = 0;
  if (longRest) {
    RestLine(n++, "HP back to full", "");
    RestLine(n++, "All Hit Dice back", "");
    if (MaxSlotLevel()) RestLine(n++, "Spell slots restored", "");
    if (StatValue("TmpHP") > 0) RestLine(n++, "Temporary HP lost", "");
  }
  u32 resets = (1u << POOL_SHORT) | (longRest ? 1u << POOL_LONG : 0);
  for (u32 i = 0; i < NumInstances() && n < ArrayCount(restLines); i++) {
    Instance *inst = InstanceAt(i);
    bool back = false;
    for (u32 s = 0; s < inst->def->numSlots && !inst->removing; s++) {
      CardSlot *slot = &CardSlots(inst->def)[s];
      back = back || (slot->vtype == VALUE_POOL && (resets & (1u << slot->reset))
                      && PoolRemaining(inst, s) < PoolMax(inst, s));
    }
    if (back) RestLine(n++, InstanceLabel(inst), ": uses back");
  }
  // the effects whose time runs out during the rest, once per label
  u32 rounds = longRest ? longRestRounds : shortRestRounds;
  for (u32 i = 0; i < NumActiveEffects() && n < ArrayCount(restLines); i++) {
    Effect *e = ActiveEffectAt(i);
    if (!e->ttl || e->ttl > rounds || e->removing) continue;
    char line[40] = {0};
    StrAppend(StrAppend(line, line + sizeof line - 1, InstanceLabel(e)), line + sizeof line - 1, " ends");
    bool dup = false;
    for (u32 k = 0; k < n; k++) dup = dup || StrEq(restLines[k], line);
    if (!dup) RestLine(n++, line, "");
  }
  return n;
}

// the Passive effects node, after the cards' rows and the built-in steps
static void PushPassive(bool longRest)
{
  u32 n = RestLines(longRest);
  char *lines[ArrayCount(restLines)];
  for (u32 i = 0; i < n; i++) lines[i] = restLines[i];
  PushRestPassive(lines, n);
}

static void ShortRest(void)
{
  FireHook("shortrest.start");
  OfferReset();
  CollectRestRows("shortrest.rows");
  if (StatValue("NumHitDie") > 0 && StatValue("HP") < StatValue("MaxHP")) {
    OfferPushStep("Spend Hit Dice", SpendOneHitDie);
  }
  if (NumAttuned() < (u32)StatValue("MaxAttuned") && HasUnattuned()) {
    OfferPushStep("Attune", AttuneOne);
  }
  PushPassive(false);
  if (!RunOfferChecklist("Short Rest")) return;
  RefillPools(1u << POOL_SHORT);
  PassTime(shortRestRounds);  // an hour passes (model.md "Durations")
  FireHook("shortrest.end");
  SaveGame();  // a completed rest is a save checkpoint (design.md "Data Cards")
}

// the rest's flow frame: its Rest field tells what a rest ends ("Rest"
// ^Context; Haste skips Lethargic)
static void InRest(char *kind, void (*rest)(void))
{
  Frame *frame = OpenFrame(false);
  SetField(frame, HashStr("Rest"), (i32)HashStr(kind));
  rest();
  CloseFrame(frame);
}

void RunShortRest(void) { InRest("Short", ShortRest); }

/*
2024 Long Rest: all lost HP and spent Hit Dice back, temporary HP ends,
spell slots reset (applied here in C), short and long pools refill, then
longrest.end (Exhaustion losing a level, overnight effects ending).
*/
static void LongRest(void)
{
  // confirmed: the completed rest applies every recharge and overwrites the
  // save checkpoint — the most destructive single press in the app
  if (!RunConfirm("Take a Long Rest?", "Rest", "Cancel")) return;

  FireHook("longrest.start");
  OfferReset();
  CollectRestRows("longrest.rows");
  PushPassive(true);
  if (!RunOfferChecklist("Long Rest")) return;

  UpdateStat(GetStat("TmpHP"), 0);
  UpdateStat(GetStat("HP"), StatValue("MaxHP"));
  Stat *hitDice = GetStat("NumHitDie");
  if (hitDice->adj < 0) UpdateStat(hitDice, hitDice->value);
  for (i16 level = 1; level <= 9; level++) {
    char name[] = "L0SlotsUsed";
    name[1] = (char)('0' + level);
    UpdateStat(GetStat(name), 0);
  }
  RefillPools((1u << POOL_SHORT) | (1u << POOL_LONG));
  PassTime(longRestRounds);  // 8 hours pass (model.md "Durations")
  FireHook("longrest.end");
  SaveGame();  // a completed rest is a save checkpoint (design.md "Data Cards")
}

void RunLongRest(void) { InRest("Long", LongRest); }

// the related-roll and rest groups, one submenu each
static void DiceCheckAction(void)
{
  MenuItem items[3] = {0};
  items[0].label = "Check";
  items[0].handler = SkillCheckAction;
  items[1].label = "Saving Throw";
  items[1].handler = SavingThrowAction;
  items[2].label = "Roll Dice";
  items[2].handler = RollDiceAction;
  items[2].leaf = true;
  Menu menu;
  InitMenu(&menu, items, 3);
  RunMenu(&menu);
}

static void BattleAction(void)
{
  RunCombatMenu();
}

static void SaveAction(void)
{
  SaveGame();
  Alert("Game saved");
}

static void LevelUpAction(void);

static void SystemAction(void)
{
  MenuItem items[3] = {0};
  items[0].label = "Save";
  items[0].handler = SaveAction;
  items[0].leaf = true;
  items[1].label = "Level Up";
  items[1].handler = LevelUpAction;
  items[1].leaf = true;
  items[2].label = "Scan Card";
  items[2].handler = RunScanDialog;
  items[2].leaf = true;
  Menu menu;
  InitMenu(&menu, items, 3);
  RunMenu(&menu);
}

/*
Level Up (model.md "Levels"): levelup.before, raise the Level stat
(Level-derived stats recompute), levelup.after (the parents grant what the
level brings; per-level automatic work), the new level's instance of each
parentless `levels` feature, then the level's checklist: the features
granted at that level, with their setup rows.
*/
bool RunLevelUp(void)
{
  Stat *level = GetStat("Level");
  i32 newLevel = level->value + level->adj + 1;

  static char title[16];
  title[0] = 0;
  char *cur = StrCat(title, "Level ");
  cur = NumToString(newLevel, cur);
  *cur = 0;

  SaveGame();  // the checkpoint "Cancel level up" returns to
  i32 maxBefore = StatValue("MaxHP");
  LevelStatsBefore();
  FireHook("levelup.before");
  UpdateStat(level, newLevel);

  FireHook("levelup.after");
  GrantNewLevel(newLevel);

  // the level's subtree; a row that widens the grants (the level-3
  // subclass pick) grows the open tree in place. [B] asks to cancel, which
  // restores the checkpoint, Level and all
  bool completed;
  OfferLevelUpRows(true);
  for (;;) {
    OfferReset();
    PushLevelTree(newLevel, true);
    completed = RunOfferChecklist(title);
    if (completed) break;
    if (RunConfirm("Cancel level up?", "Cancel Level Up", "Keep Going")) {
      OfferLevelUpRows(false);
      RestoreCheckpoint();
      return false;
    }
  }
  OfferLevelUpRows(false);

  // new vitality arrives as current HP too: whatever Max HP the whole
  // flow gained (the level's own points, a CON bump, Tough's +2) heals
  // by the same amount
  i32 gained = StatValue("MaxHP") - maxBefore;
  if (gained > 0) UpdateStat(GetStat("HP"), StatValue("HP") + gained);
  return completed;
}

static void LevelUpAction(void)
{
  Stat *level = GetStat("Level");
  i32 newLevel = level->value + level->adj + 1;

  // confirmed: choosing it bumps Level (cascading every derived stat) and
  // ends in a save checkpoint — unwinding an accident is manual
  static char prompt[24];
  prompt[0] = 0;
  char *cur = StrCat(prompt, "Level up to ");
  *cur = 0;  // StrCat appends at the terminator
  cur = NumToString(newLevel, cur);
  *cur++ = '?';
  *cur = 0;
  if (!RunConfirm(prompt, "Level Up", "Cancel")) return;

  RunLevelUp();
  SaveGame();  // a completed Level Up is a save checkpoint
}

// the shared entries, on every page
// four groups, one submenu each; the per-page extras (Learn Spell, Add
// Item/Effect/Feature) append after these on their own pages
static MenuItem actionItems[] = {
  {.label = "Dice Check", .handler = DiceCheckAction},
  {.label = "Combat", .handler = BattleAction},
  {.label = "Health", .handler = HealthAction},
  {.label = "System", .handler = SystemAction},
};

// pages register their extras at init (Add Item, Learn Spell, ...); the
// current page's entries append below the shared ones
typedef struct {
  View *page;
  char *label;
  void (*handler)(void);
} PageAction;

#define maxPageActions 8

static PageAction pageActions[maxPageActions];
static u32 numPageActions = 0;

void SetPageAction(View *page, char *label, void (*handler)(void))
{
  Assert(numPageActions < maxPageActions);
  pageActions[numPageActions].page = page;
  pageActions[numPageActions].label = label;
  pageActions[numPageActions].handler = handler;
  numPageActions++;
}

void InitActionMenu(void)
{
  for (u32 i = 0; i < ArrayCount(saves); i++) {
    saveItems[i].label = saves[i].label;
    saveItems[i].handler = nil;  // dispatched by index in SavingThrowAction
    saveItems[i].detail = nil;
    saveItems[i].disabled = false;
  }
  InitMenu(&saveMenu, saveItems, ArrayCount(saveItems));

  for (u32 i = 0; i < NUM_CHECKS; i++) {
    skillItems[i].label = CheckLabel(i);
    skillItems[i].handler = nil;
    skillItems[i].detail = nil;
    skillItems[i].disabled = false;
  }
  InitMenu(&skillMenu, skillItems, ArrayCount(skillItems));
}

void RunActionMenu(void)
{
  MenuItem items[ArrayCount(actionItems) + maxPageActions] = {0};
  u32 count = 0;
  for (u32 i = 0; i < ArrayCount(actionItems); i++) {
    items[count++] = actionItems[i];
  }
  for (u32 i = 0; i < numPageActions; i++) {
    if (!PageIsCurrent(pageActions[i].page)) continue;
    items[count].label = pageActions[i].label;
    items[count].handler = pageActions[i].handler;  // in place: [B] comes back
    count++;
  }

  Menu menu;
  InitMenu(&menu, items, count);
  RunMenu(&menu);  // groups run in place; a leaf unwinds the chain
  void (*leaf)(void) = TakePendingMenuLeaf();
  if (leaf) {
    leaf();  // over the main screen, menus gone
    // a leaf's mutations land AFTER its menus popped (LearnSpell fires
    // once its RunMenu returns), so the pop-time reactivation saw stale
    // state — activate again so the page rebuilds before the repaint
    ActivateView(GetPageList(), true);
  }
  RedrawPage();  // whatever the menus and flows covered
}

#include "views.h"
#include "traps.h"
#include "attack.h"
#include "kit.h"
#include "ui.h"
#include "stats.h"
#include "hooks.h"
#include "save.h"
#include "feature.h"
#include "item.h"

// action menu stubs; each will grow into its dialog flow
static const struct { char *label; char *stat; } saves[] = {
  {"STR Save", "SaveSTR"}, {"DEX Save", "SaveDEX"}, {"CON Save", "SaveCON"},
  {"INT Save", "SaveINT"}, {"WIS Save", "SaveWIS"}, {"CHA Save", "SaveCHA"},
};
static MenuItem saveItems[ArrayCount(saves)];
static Menu saveMenu;

static const struct { char *label; char *stat; } skills[] = {
  {"Acrobatics", "Acrobatics"},   {"Animal Handling", "AnimalHandling"},
  {"Arcana", "Arcana"},           {"Athletics", "Athletics"},
  {"Deception", "Deception"},     {"History", "History"},
  {"Insight", "Insight"},         {"Intimidation", "Intimidation"},
  {"Investigation", "Investigation"}, {"Medicine", "Medicine"},
  {"Nature", "Nature"},           {"Perception", "Perception"},
  {"Performance", "Performance"}, {"Persuasion", "Persuasion"},
  {"Religion", "Religion"},       {"Sleight of Hand", "SleightOfHand"},
  {"Stealth", "Stealth"},         {"Survival", "Survival"},
};
static MenuItem skillItems[ArrayCount(skills)];
static char skillMods[ArrayCount(skills)][8];
static Menu skillMenu;

/*
Roll context (design.md "Roll context"): the flow that starts a roll parks
the machine-checkable context in flow variables before the roll's own flow
opens (nested flows inherit), so riders gate on it through ^Var — Dodging
on CurSave "DEX", Cloak of Elvenkind on CurSkill "Stealth".
*/
static void RunContextTest(char *title, u32 type, i32 mod, char *var, char *value)
{
  OpenFlowContext();
  SetFlowVar(var, (i32)HashStr(value));
  RunD20Test(title, type, mod);
  CloseFlowContext();
}

static void SkillCheckAction(void)
{
  for (u32 i = 0; i < ArrayCount(skills); i++) {
    i32 mod = StatValue(skills[i].stat);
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
  if (choice >= 0) {
    RunContextTest(skills[choice].label, ROLL_CHECK,
        StatValue(skills[choice].stat), "CurSkill", skills[choice].stat);
  }
}

// the bare ability names cards compare CurSave against ("DEX")
static char *saveAbility[] = {"STR", "DEX", "CON", "INT", "WIS", "CHA"};

static void SavingThrowAction(void)
{
  i32 choice = RunMenu(&saveMenu);
  if (choice >= 0) {
    RunContextTest(saves[choice].label, ROLL_SAVE,
        StatValue(saves[choice].stat), "CurSave", saveAbility[choice]);
  }
}
// the attack list: every "listattacks" offer plus Unarmed Strike
static void AttackAction(void)
{
  RunAttackList(nil);
}


/*
Damage applies to temporary hit points first, then real ones (HP's calc
includes TmpHP, so the displayed total tracks both); the "damage" hook
fires after, with the full amount taken — Concentration's CON save lives
there. Healing restores real hit points up to the maximum and fires no
hook until something listens.
*/
void ApplyDamage(i32 amount)
{
  if (amount <= 0) return;
  i32 tmp = StatValue("TmpHP");
  i32 absorbed = Min(tmp, amount);
  if (absorbed > 0) UpdateStat(GetStat("TmpHP"), tmp - absorbed);
  i32 rest = amount - absorbed;
  if (rest > 0) {
    i32 hp = StatValue("HP");
    UpdateStat(GetStat("HP"), Max(0, hp - rest));
  }
  // the hook fires inside a flow, so a callback's ^Lets reach the roll it
  // starts — Concentration parks CurSave/ConcSave before its CON save
  OpenFlowContext();
  FireHook1("damage", amount);
  CloseFlowContext();
}

void ApplyHeal(i32 amount)
{
  if (amount <= 0) return;
  i32 cap = StatValue("MaxHP") + StatValue("TmpHP");
  UpdateStat(GetStat("HP"), Min(StatValue("HP") + amount, cap));
}

// <amount> ^Damage / <amount> ^Heal: statlang hit-point changes go through
// the same implementation as the action — damage fires the "damage" hook
// (Concentration keeps its contract), healing respects the caps
void TrapDamage(CalcState *state)
{
  Assert(state->top >= 1);
  ApplyDamage(state->stack[--state->top]);
}

void TrapHeal(CalcState *state)
{
  Assert(state->top >= 1);
  ApplyHeal(state->stack[--state->top]);
}

/*
<amount> <type> <matchType> ^Resist / ^Vulnerable: the whole predamage
callback in one trap — when the entered type matches and the flag hasn't
applied this event, set it and halve (or double) the Damage variable. The
amount argument is consumed unused: the Damage flow variable is the
working copy. "Multiple instances count as only one": the flag's
per-event lifetime is the no-stacking rule.
*/
typedef enum { DMG_HALVE, DMG_DOUBLE, DMG_ZERO } DmgOp;

static void AdjustTypedDamage(CalcState *state, u32 flagId, DmgOp op)
{
  Assert(state->top >= 3);
  u32 matchType = (u32)state->stack[--state->top];
  u32 type = (u32)state->stack[--state->top];
  state->top--;  // amount
  if (type != matchType) return;

  i32 applied;
  if (GetContextVar(state, flagId, &applied) && applied) return;
  SetContextVar(state, flagId, 1);

  i32 dmg;
  if (!GetContextVar(state, HashStr("Damage"), &dmg)) {
    Assert(false);  // outside the typed damage flow
    return;
  }
  i32 out = op == DMG_HALVE ? dmg/2 : op == DMG_DOUBLE ? dmg*2 : 0;
  SetContextVar(state, HashStr("Damage"), out);
}

void TrapResist(CalcState *state)
{
  AdjustTypedDamage(state, HashStr("Resisted"), DMG_HALVE);
}

void TrapVulnerable(CalcState *state)
{
  AdjustTypedDamage(state, HashStr("Vulnerable"), DMG_DOUBLE);
}

// immunity zeroes the damage on a type match. Its own per-event flag keeps
// it independent of resistance — either can fire, and 0 dominates whatever
// a halve/double does after it (design.md "predamage")
void TrapImmune(CalcState *state)
{
  AdjustTypedDamage(state, HashStr("Immune"), DMG_ZERO);
}

/*
The typed damage flow: prompt the amount, then the type (defaulting to
None), park the amount in a Damage flow variable, and fire "predamage" so
resistance and vulnerability effects can adjust it before it applies. The
adjusted amount then goes through ApplyDamage, which fires the "damage"
hook with the figure actually taken.
*/
static char *damageTypes[] = {
  "None", "Acid", "Bludgeoning", "Cold", "Fire", "Force", "Lightning",
  "Necrotic", "Piercing", "Poison", "Psychic", "Radiant", "Slashing",
  "Thunder",
};

void ApplyTypedDamage(i32 amount, u32 type)
{
  if (amount <= 0) return;

  OpenFlowContext();
  CalcState st;
  InitCalcState(&st);
  SetContextVar(&st, HashStr("Damage"), amount);
  FreeContext(&st);

  FireHook2("predamage", amount, (i32)type);

  CalcState rd;
  InitCalcState(&rd);
  i32 final = amount;
  GetContextVar(&rd, HashStr("Damage"), &final);
  FreeContext(&rd);
  CloseFlowContext();

  ApplyDamage(final);
}

static void DamageAction(void)
{
  i32 amount = RunNumberPrompt("Damage", 0, 0, 999);
  if (amount <= 0) return;

  MenuItem items[ArrayCount(damageTypes)];
  for (u32 i = 0; i < ArrayCount(damageTypes); i++) {
    items[i].label = damageTypes[i];
    items[i].handler = nil;
    items[i].detail = nil;
    items[i].disabled = false;
  }
  Menu menu;
  InitMenu(&menu, items, ArrayCount(damageTypes));
  i32 choice = RunMenu(&menu);
  if (choice < 0) choice = 0;  // dismissed: untyped

  ApplyTypedDamage(amount, HashStr(damageTypes[choice]));

  // dropping to 0 hands the screen to the death save flow
  if (StatValue("HP") <= 0) RunDeathSave();
}

static void HealAction(void)
{
  ApplyHeal(RunNumberPrompt("Heal", 0, 0, 999));
}

static void ShortRestAction(void);
static void LongRestAction(void);

static void HealthAction(void)
{
  MenuItem items[4] = {0};
  items[0].label = "Take Damage";
  items[0].handler = DamageAction;
  items[0].leaf = true;
  items[1].label = "Heal";
  items[1].handler = HealAction;
  items[1].leaf = true;
  items[2].label = "Short Rest";
  items[2].handler = ShortRestAction;
  items[2].leaf = true;
  items[3].label = "Long Rest";
  items[3].handler = LongRestAction;
  items[3].leaf = true;
  Menu menu;
  InitMenu(&menu, items, 4);
  RunMenu(&menu);
}

static void RollDiceAction(void)    { RunDiceDialog(); }
// initiative is a Dexterity check (2024); CurSkill carries its name
static void InitiativeAction(void)
{
  RunContextTest("Initiative", ROLL_CHECK, StatValue("Initiative"),
      "CurSkill", "Initiative");
}

static bool HasUnattuned(void)
{
  for (u32 n = 0; n < NumItems(); n++) {
    Item *it = ItemAt(n);
    if ((ItemFlags(it->def) & ITEM_ATTUNABLE) && !it->attuned) return true;
  }
  return false;
}

// built-in short-rest step: spend one Hit Die, healing die + CON modifier
// ("minimum of 0 hit points regained"). Re-runnable to spend more.
static void SpendHitDie(void)
{
  if (StatValue("NumHitDie") <= 0) return;  // nothing left to spend
  DiceGroup g = { nil, 1, DieIndexForSize(StatValue("HitDieType")),
                  (i16)StatValue("ModCON"), 0 };
  i32 healed = RunRoll("Hit Dice", ROLL_HITDICE, &g, 1);
  if (healed < 0) return;  // dismissed without rolling; the die stays unspent
  UpdateStat(GetStat("NumHitDie"), StatValue("NumHitDie") - 1);
  ApplyHeal(Max(0, healed));
}

// built-in short-rest step: attune one item, refused past MaxAttuned like the
// item menu (design.md "Attunement")
static void AttuneOne(void)
{
  if (NumAttuned() >= (u32)StatValue("MaxAttuned")) {
    Alert("Attunement limit reached");
    return;
  }
  MenuItem *items = Alloc(NumItems() * sizeof(MenuItem));
  u32 *idx = Alloc(NumItems() * sizeof(u32));
  u32 num = 0;
  for (u32 n = 0; n < NumItems(); n++) {
    Item *it = ItemAt(n);
    if (!(ItemFlags(it->def) & ITEM_ATTUNABLE) || it->attuned) continue;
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
}

/*
A short rest's checklist is its built-in steps — Spend Hit Dice (Hit Dice
remain and HP below max) and Attune (an unattuned attunable item and a free
slot) — then the offers features answer with on "shortrest" (Arcane Recovery,
Memorize Spell). See design.md "Leveling Up".
*/
static void ShortRestAction(void)
{
  OfferReset();
  if (StatValue("NumHitDie") > 0 && StatValue("HP") < StatValue("MaxHP")) {
    OfferPushStep("Spend Hit Dice", SpendHitDie);
  }
  if (NumAttuned() < (u32)StatValue("MaxAttuned") && HasUnattuned()) {
    OfferPushStep("Attune", AttuneOne);
  }
  CollectOffers("shortrest");
  RunOfferChecklist("Short Rest");
  SaveGame();  // a completed rest is a save checkpoint (design.md "Data Cards")
}

/*
2024 Long Rest: regain all lost HP and spent Hit Dice, temporary HP ends
(applied here in C). The "longrest" hook then does double duty: imperative
recharges (Spellcasting's slots, Portent's dice) run as it's collected, and
any player-choice offer (Spellcasting's Change Prepared Spells) becomes a
checklist item — the automatic/interactive split of design.md "Leveling Up".
Ability-score and HP-maximum restoration wait for the effects system, since
reductions will be modeled as effects.
*/
static void LongRestAction(void)
{
  // confirmed: selecting it applies restoration and every recharge at once,
  // and the completed rest overwrites the save checkpoint — the most
  // destructive single press in the app
  if (!RunConfirm("Take a Long Rest?", "Rest", "Cancel")) return;

  UpdateStat(GetStat("TmpHP"), 0);  // first: HP's calc depends on TmpHP
  UpdateStat(GetStat("HP"), StatValue("MaxHP"));

  Stat *hitDice = GetStat("NumHitDie");
  if (hitDice->adj < 0) UpdateStat(hitDice, hitDice->value);

  OfferReset();
  CollectOffers("longrest");
  RunOfferChecklist("Long Rest");
  SaveGame();  // a completed rest is a save checkpoint (design.md "Data Cards")
}

// the related-roll and rest groups, one submenu each
static void DiceCheckAction(void)
{
  MenuItem items[3] = {0};
  items[0].label = "Skill Check";
  items[0].handler = SkillCheckAction;
  items[0].leaf = true;
  items[1].label = "Saving Throw";
  items[1].handler = SavingThrowAction;
  items[1].leaf = true;
  items[2].label = "Roll Dice";
  items[2].handler = RollDiceAction;
  items[2].leaf = true;
  Menu menu;
  InitMenu(&menu, items, 3);
  RunMenu(&menu);
}

static void BattleAction(void)
{
  MenuItem items[2] = {0};
  items[0].label = "Attack";
  items[0].handler = AttackAction;
  items[0].leaf = true;
  items[1].label = "Initiative";
  items[1].handler = InitiativeAction;
  items[1].leaf = true;
  Menu menu;
  InitMenu(&menu, items, 2);
  RunMenu(&menu);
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
Level Up (design.md "Leveling Up"): raise the Level stat (Level-derived stats
recompute through the DAG), work the per-level offers cards already held make
on "levelup" as a checklist, then grant any feature that unlocks at the new
level — after the offers, so a feature gained this level doesn't also offer
this turn.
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

  i32 maxBefore = StatValue("MaxHP");
  UpdateStat(level, newLevel);
  OfferReset();

  /*
  Class-feature grants ride the class card's "levelup" callback — its
  ^GrantClassFeatures fires quietly inside this collection (design.md
  "Leveling Up"). The offers collected are the RECURRING per-level ones;
  a feature granted during the fire answers the hook from the next level
  on (the snapshot preceded it), and its first-assignment choices
  surface below as pending setups, pushed to the checklist's front.
  */
  u32 before = VecCount(GrantedFeatures());
  CollectOffers("levelup");

  PushPendingSetup(before);
  // a checklist item that widens the grants mid-run (the level-3
  // subclass pick) grows the open checklist in place (offers.c
  // AppendPendingSetup) — no follow-up pass needed
  bool completed = RunOfferChecklist(title);

  // new vitality arrives as current HP too: whatever Max HP the whole
  // flow gained (the level's own points, a CON bump, Tough's +2) heals
  // by the same amount
  i32 gained = StatValue("MaxHP") - maxBefore;
  if (gained > 0) ApplyHeal(gained);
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
  {"Dice Check", DiceCheckAction, nil, false, false},
  {"Health", HealthAction, nil, false, false},
  {"Battle", BattleAction, nil, false, false},
  {"System", SystemAction, nil, false, false},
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

  for (u32 i = 0; i < ArrayCount(skills); i++) {
    skillItems[i].label = skills[i].label;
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
    items[count].handler = pageActions[i].handler;
    items[count].leaf = true;
    count++;
  }

  Menu menu;
  InitMenu(&menu, items, count);
  RunMenu(&menu);  // groups run in place; a leaf unwinds the chain
  void (*leaf)(void) = TakePendingMenuLeaf();
  if (leaf) leaf();  // over the main screen, menus gone
  RedrawPage();  // whatever the menus and flows covered
}

#include "views.h"
#include "ui.h"
#include "stats.h"
#include "hooks.h"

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
static Menu skillMenu;

static void SkillCheckAction(void)
{
  i32 choice = RunMenu(&skillMenu);
  if (choice >= 0) RunD20Test(skills[choice].label, StatValue(skills[choice].stat));
}

static void SavingThrowAction(void)
{
  i32 choice = RunMenu(&saveMenu);
  if (choice >= 0) RunD20Test(saves[choice].label, StatValue(saves[choice].stat));
}
static void AttackAction(void)      { Alert("Not implemented"); }
static void DamageHealAction(void)  { Alert("Not implemented"); }
static void RollDiceAction(void)    { RunDiceDialog(); }
static void InitiativeAction(void)  { RunD20Test("Initiative", StatValue("Initiative")); }
static void ShortRestAction(void)   { Alert("Not implemented"); }
/*
2024 Long Rest: "You regain all lost Hit Points and all spent Hit Point
Dice"; temporary hit points end; then features recharge through the
"longrest" hook — spell slots return there, via the spell-level features, so
rests do the right thing for casters and non-casters alike. Ability score
and HP-maximum restoration wait for the effects system — a negative
adjustment isn't distinguishable from character customization, so reductions
will be modeled as effects.
*/
static void LongRestAction(void)
{
  UpdateStat(GetStat("TmpHP"), 0);  // first: HP's calc depends on TmpHP
  UpdateStat(GetStat("HP"), StatValue("MaxHP"));

  Stat *hitDice = GetStat("NumHitDie");
  if (hitDice->adj < 0) UpdateStat(hitDice, hitDice->value);

  FireHook("longrest");
}

static MenuItem actionItems[] = {
  {"Skill check", SkillCheckAction, nil, false},
  {"Saving throw", SavingThrowAction, nil, false},
  {"Attack", AttackAction, nil, false},
  {"Damage/heal", DamageHealAction, nil, false},
  {"Roll dice", RollDiceAction, nil, false},
  {"Initiative", InitiativeAction, nil, false},
  {"Short rest", ShortRestAction, nil, false},
  {"Long rest", LongRestAction, nil, false},
};

static Menu actionMenu;

void InitActionMenu(void)
{
  InitMenu(&actionMenu, actionItems, ArrayCount(actionItems));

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
  i32 choice = RunMenu(&actionMenu);
  if (choice >= 0) actionItems[choice].handler();
}

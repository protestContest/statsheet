#include "views.h"
#include "ui.h"
#include "stats.h"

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
static void CastSpellAction(void)   { Alert("Not implemented"); }
static void DamageHealAction(void)  { Alert("Not implemented"); }
static void RollDiceAction(void)    { RunDiceDialog(); }
static void InitiativeAction(void)  { RunD20Test("Initiative", StatValue("Initiative")); }
static void ShortRestAction(void)   { Alert("Not implemented"); }
static void LongRestAction(void)    { Alert("Not implemented"); }

static MenuItem actionItems[] = {
  {"Skill check", SkillCheckAction},
  {"Saving throw", SavingThrowAction},
  {"Attack", AttackAction},
  {"Cast spell", CastSpellAction},
  {"Damage/heal", DamageHealAction},
  {"Roll dice", RollDiceAction},
  {"Initiative", InitiativeAction},
  {"Short rest", ShortRestAction},
  {"Long rest", LongRestAction},
};

static Menu actionMenu;

void InitActionMenu(void)
{
  InitMenu(&actionMenu, actionItems, ArrayCount(actionItems));

  for (u32 i = 0; i < ArrayCount(saves); i++) {
    saveItems[i].label = saves[i].label;
    saveItems[i].handler = nil;  // dispatched by index in SavingThrowAction
  }
  InitMenu(&saveMenu, saveItems, ArrayCount(saveItems));

  for (u32 i = 0; i < ArrayCount(skills); i++) {
    skillItems[i].label = skills[i].label;
    skillItems[i].handler = nil;
  }
  InitMenu(&skillMenu, skillItems, ArrayCount(skillItems));
}


void RunActionMenu(void)
{
  i32 choice = RunMenu(&actionMenu);
  if (choice >= 0) actionItems[choice].handler();
}

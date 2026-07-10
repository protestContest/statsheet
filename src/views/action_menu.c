#include "views.h"
#include "effect.h"
#include "kit.h"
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
  if (choice >= 0) {
    RunD20Test(skills[choice].label, ROLL_CHECK, StatValue(skills[choice].stat));
  }
}

static void SavingThrowAction(void)
{
  i32 choice = RunMenu(&saveMenu);
  if (choice >= 0) {
    RunD20Test(saves[choice].label, ROLL_SAVE, StatValue(saves[choice].stat));
  }
}
static void AttackAction(void)      { Alert("Not implemented"); }

// the same flow as the Spellcasting feature's Cast Spell — casting is
// common enough to deserve the direct entry
static void CastSpellAction(void)   { RunSpellPicker(0); }

/*
Damage applies to temporary hit points first, then real ones (HP's calc
includes TmpHP, so the displayed total tracks both); the "damage" hook
fires after, with the full amount taken — Concentration's CON save lives
there. Healing restores real hit points up to the maximum and fires no
hook until something listens.
*/
static void DamageAction(void)
{
  i32 amount = RunNumberPrompt("Damage", 0, 0, 999);
  if (amount <= 0) return;

  i32 tmp = StatValue("TmpHP");
  i32 absorbed = Min(tmp, amount);
  if (absorbed > 0) UpdateStat(GetStat("TmpHP"), tmp - absorbed);
  i32 rest = amount - absorbed;
  if (rest > 0) {
    i32 hp = StatValue("HP");
    UpdateStat(GetStat("HP"), Max(0, hp - rest));
  }
  FireHook1("damage", amount);
}

static void HealAction(void)
{
  i32 amount = RunNumberPrompt("Heal", 0, 0, 999);
  if (amount <= 0) return;

  i32 cap = StatValue("MaxHP") + StatValue("TmpHP");
  UpdateStat(GetStat("HP"), Min(StatValue("HP") + amount, cap));
}

static void DamageHealAction(void)
{
  MenuItem items[2] = {0};
  items[0].label = "Damage";
  items[1].label = "Heal";
  Menu menu;
  InitMenu(&menu, items, 2);
  i32 choice = RunMenu(&menu);
  if (choice == 0) DamageAction();
  else if (choice == 1) HealAction();
}

// adds any defined effect manually — mostly conditions the DM hands out.
// The generic "Spell" tracker is skipped; casts instance it themselves.
static void AddEffectAction(void)
{
  EffectDef *defs[24];
  MenuItem items[24];
  u32 count = 0;
  for (u32 i = 0; i < NumEffectDefs() && count < ArrayCount(items); i++) {
    EffectDef *def = GetEffectDefAt(i);
    if (CompareStr(def->name, "Spell") == 0) continue;
    defs[count] = def;
    items[count].label = def->name;
    items[count].handler = nil;
    items[count].detail = nil;
    items[count].disabled = false;
    count++;
  }
  Menu menu;
  InitMenu(&menu, items, count);
  i32 choice = RunMenu(&menu);
  if (choice >= 0) AddEffect(HashStr(defs[choice]->name), 0);
}

static void RollDiceAction(void)    { RunDiceDialog(); }
// initiative is a Dexterity check (2024)
static void InitiativeAction(void)  { RunD20Test("Initiative", ROLL_CHECK, StatValue("Initiative")); }

/*
A short rest changes nothing by itself — hit-die spending will be its own
flow — but features offer follow-ups through the "shortrest" hook (Arcane
Recovery's dialog, Memorize Spell's swap). The offers show as a menu the
player can run any number of before dismissing it; offers recollect after
each action, so a feature that expended itself drops out.
*/
static void ShortRestAction(void)
{
  while (true) {
    u8 *actions[8];
    MenuItem items[8];
    u32 num = 0;

    u32 hookId = HashStr("shortrest");
    u32 count = NumHooks(hookId);
    for (u32 n = 0; n < count && num < ArrayCount(actions); n++) {
      CalcState st;
      InitCalcState(&st);
      st.pc = GetHook(hookId, n);
      Eval(&st);
      if (st.top == 2) {
        u32 label = st.stack[--st.top];
        actions[num] = (u8*)st.stack[--st.top];
        items[num].label = GetString(label);
        items[num].handler = nil;
        items[num].detail = nil;
        items[num].disabled = false;
        num++;
      } else {
        Assert(st.top == 1 && st.stack[0] == 0);
        st.top = 0;
      }
      FreeContext(&st);
    }
    if (num == 0) break;

    Menu menu;
    InitMenu(&menu, items, num);
    i32 choice = RunMenu(&menu);
    if (choice < 0) break;

    CalcState st;
    InitCalcState(&st);
    st.pc = actions[choice];
    Eval(&st);
    Assert(st.top == 0);
    FreeContext(&st);
  }
}

/*
2024 Long Rest: "You regain all lost Hit Points and all spent Hit Point
Dice"; temporary hit points end; then features recharge through the
"longrest" hook — Spellcasting restores every spell slot there, so rests do
the right thing for casters and non-casters alike. Ability score and
HP-maximum restoration wait for the effects system — a negative adjustment
isn't distinguishable from character customization, so reductions will be
modeled as effects.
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
  {"Cast spell", CastSpellAction, nil, false},
  {"Damage/heal", DamageHealAction, nil, false},
  {"Add effect", AddEffectAction, nil, false},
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

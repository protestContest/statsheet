#include "views.h"
#include "attack.h"
#include "kit.h"
#include "ui.h"
#include "stats.h"
#include "hooks.h"
#include "save.h"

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
// the attack list: every "listattacks" offer plus Unarmed Strike
static void AttackAction(void)
{
  RunAttackList(nil);
}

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
  FireHook1("damage", amount);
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
static void AdjustTypedDamage(CalcState *state, u32 flagId, bool halve)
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
  SetContextVar(state, HashStr("Damage"), halve ? dmg/2 : dmg*2);
}

void TrapResist(CalcState *state)
{
  AdjustTypedDamage(state, HashStr("Resisted"), true);
}

void TrapVulnerable(CalcState *state)
{
  AdjustTypedDamage(state, HashStr("Vulnerable"), false);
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
}

static void HealAction(void)
{
  ApplyHeal(RunNumberPrompt("Heal", 0, 0, 999));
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
static void *restOwners[8];  // the open offers menu's cards, for [Select]

static void ShortRestSelect(Menu *menu, i32 index)
{
  ShowCardDetail(restOwners[index]);
}

static void ShortRestAction(void)
{
  while (true) {
    u8 *actions[8];
    u32 labels[8];
    void **owners = restOwners;
    MenuItem items[8];
    u32 num = 0;

    // snapshot, like every firing: a callback may register or unregister
    HookSnap *snap = SnapshotHookVec(HashStr("shortrest"));
    for (u32 n = 0; n < VecCount(snap) && num < ArrayCount(actions); n++) {
      void *owner = snap[n].owner;
      void *prev = SetCurrentEntity(owner);  // the callback may read state
      CalcState st;
      InitCalcState(&st);
      st.pc = snap[n].code;
      Eval(&st);
      if (st.top == 2) {
        u32 label = st.stack[--st.top];
        u8 *action = (u8*)st.stack[--st.top];
        // same-label offers collapse to one (first wins), as everywhere
        bool dup = false;
        for (u32 i = 0; i < num; i++) {
          if (labels[i] == label) dup = true;
        }
        if (!dup) {
          actions[num] = action;
          labels[num] = label;
          owners[num] = owner;
          items[num].label = GetString(label);
          items[num].handler = nil;
          items[num].detail = nil;
          items[num].disabled = false;
          num++;
        }
      } else {
        Assert(st.top == 1 && st.stack[0] == 0);
        st.top = 0;
      }
      FreeContext(&st);
      SetCurrentEntity(prev);
    }
    FreeVec(snap);
    if (num == 0) break;

    Menu menu;
    InitMenu(&menu, items, num);
    menu.onSelect = ShortRestSelect;
    i32 choice = RunMenu(&menu);
    if (choice < 0) break;

    // the offering card is the current entity while its action runs
    void *prev = SetCurrentEntity(owners[choice]);
    CalcState st;
    InitCalcState(&st);
    st.pc = actions[choice];
    Eval(&st);
    Assert(st.top == 0);
    FreeContext(&st);
    SetCurrentEntity(prev);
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

// the related-roll and rest groups, one submenu each
static void DiceCheckAction(void)
{
  MenuItem items[3] = {0};
  items[0].label = "Skill Check";
  items[1].label = "Saving Throw";
  items[2].label = "Roll Dice";
  Menu menu;
  InitMenu(&menu, items, 3);
  switch (RunMenu(&menu)) {
  case 0: SkillCheckAction(); break;
  case 1: SavingThrowAction(); break;
  case 2: RollDiceAction(); break;
  }
}

static void RestAction(void)
{
  MenuItem items[2] = {0};
  items[0].label = "Short Rest";
  items[1].label = "Long Rest";
  Menu menu;
  InitMenu(&menu, items, 2);
  switch (RunMenu(&menu)) {
  case 0: ShortRestAction(); break;
  case 1: LongRestAction(); break;
  }
}

static void SaveAction(void)
{
  SaveGame();
  Alert("Game saved");
}

// the shared entries, on every page
static MenuItem actionItems[] = {
  {"Dice Check", DiceCheckAction, nil, false},
  {"Attack", AttackAction, nil, false},
  {"Cast Spell", CastSpellAction, nil, false},
  {"Damage/Heal", DamageHealAction, nil, false},
  {"Initiative", InitiativeAction, nil, false},
  {"Rest", RestAction, nil, false},
  {"Save", SaveAction, nil, false},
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
    count++;
  }

  Menu menu;
  InitMenu(&menu, items, count);
  i32 choice = RunMenu(&menu);
  if (choice >= 0) items[choice].handler();
}

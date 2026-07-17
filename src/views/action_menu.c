#include "views.h"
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
// initiative is a Dexterity check (2024); CurSkill carries its name
static void InitiativeAction(void)
{
  RunContextTest("Initiative", ROLL_CHECK, StatValue("Initiative"),
      "CurSkill", "Initiative");
}

/*
A rest, and Level Up, present a checklist (design.md "Leveling Up"): the
flow's own built-in steps plus the offers cards answer with on the rest or
levelup hook. A checklist item is one of a few kinds, dispatched by
RunChecklistItem; [Select] opens the backing card where there is one.
*/
enum { CI_OFFER, CI_HITDICE, CI_ATTUNE, CI_FEATURE };
static u8 ciKind[16];
static u8 *ciAction[16];            // CI_OFFER: the offer's bytecode
static void *ciOwner[16];           // CI_OFFER: offering card (and [Select])
static Card *ciFeature[16];   // CI_FEATURE: the feature to grant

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
  MenuItem items[16] = {0};
  u32 idx[16];
  u32 num = 0;
  for (u32 n = 0; n < NumItems() && num < ArrayCount(items); n++) {
    Item *it = ItemAt(n);
    if (!(ItemFlags(it->def) & ITEM_ATTUNABLE) || it->attuned) continue;
    items[num].label = GetString(it->def->id);
    idx[num] = n;
    num++;
  }
  if (num == 0) return;
  Menu menu;
  InitMenu(&menu, items, num);
  i32 choice = RunMenu(&menu);
  if (choice >= 0) SetItemAttuned(idx[choice], true);
}

// a card offer: run its stored action in the offering card's context
static void RunOffer(u32 i)
{
  void *prev = SetCurrentEntity(ciOwner[i]);
  CalcState st;
  InitCalcState(&st);
  st.pc = ciAction[i];
  Eval(&st);
  Assert(st.top == 0);
  FreeContext(&st);
  SetCurrentEntity(prev);
}

static void RunChecklistItem(u32 i)
{
  switch (ciKind[i]) {
  case CI_OFFER:   RunOffer(i); break;
  case CI_HITDICE: SpendHitDie(); break;
  case CI_ATTUNE:  AttuneOne(); break;
  case CI_FEATURE: GrantFeature(ciFeature[i]); break;
  }
}

static void ChecklistItemSelect(u32 i)
{
  if (ciKind[i] == CI_OFFER)   ShowCardDetail(ciOwner[i]);
  if (ciKind[i] == CI_FEATURE) RunFeatureDefDetail(ciFeature[i]);
}

/*
Collect a rest/levelup hook's offers into the checklist arrays, appended
after `base` items, returning the new count. Every callback is evaluated, so
imperative work — a long rest's recharges — runs regardless; only a callback
that leaves (action, label) becomes an item, while one leaving nothing (a
recharge) or 0 (a declined offer) contributes none. Same-label offers
collapse to the first, as everywhere.
*/
static u32 CollectOffers(char *hook, MenuItem *items, u32 base, u32 cap)
{
  u32 labels[16];
  u32 num = base;
  // snapshot, like every firing: a callback may register or unregister
  HookSnap *snap = SnapshotHookVec(HashStr(hook));
  for (u32 n = 0; n < VecCount(snap); n++) {
    void *prev = SetCurrentEntity(snap[n].owner);  // a callback may read state
    CalcState st;
    InitCalcState(&st);
    st.pc = snap[n].code;
    Eval(&st);
    if (st.top == 2) {
      u32 label = st.stack[--st.top];
      u8 *action = (u8*)st.stack[--st.top];
      bool dup = false;
      for (u32 i = base; i < num; i++) if (labels[i] == label) dup = true;
      if (!dup && num < cap) {
        ciKind[num] = CI_OFFER;
        ciAction[num] = action;
        ciOwner[num] = snap[n].owner;
        labels[num] = label;
        items[num].label = GetString(label);
        num++;
      }
    } else {
      Assert(st.top == 0 || (st.top == 1 && st.stack[0] == 0));
    }
    st.top = 0;
    FreeContext(&st);
    SetCurrentEntity(prev);
  }
  FreeVec(snap);
  return num;
}

static void RunChecklistItems(char *title, MenuItem *items, u32 num)
{
  if (num == 0) return;
  bool done[16];
  Checklist cl;
  InitChecklist(&cl, title, items, done, num, RunChecklistItem);
  cl.onSelect = ChecklistItemSelect;
  RunChecklist(&cl);
}

/*
A short rest's checklist is its built-in steps — Spend Hit Dice (Hit Dice
remain and HP below max) and Attune (an unattuned attunable item and a free
slot) — then the offers features answer with on "shortrest" (Arcane Recovery,
Memorize Spell). See design.md "Leveling Up".
*/
static void ShortRestAction(void)
{
  MenuItem items[16] = {0};
  u32 num = 0;
  if (StatValue("NumHitDie") > 0 && StatValue("HP") < StatValue("MaxHP")) {
    ciKind[num] = CI_HITDICE;
    items[num].label = "Spend Hit Dice";
    num++;
  }
  if (NumAttuned() < (u32)StatValue("MaxAttuned") && HasUnattuned()) {
    ciKind[num] = CI_ATTUNE;
    items[num].label = "Attune";
    num++;
  }
  num = CollectOffers("shortrest", items, num, ArrayCount(items));
  RunChecklistItems("Short Rest", items, num);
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

  MenuItem items[16] = {0};
  u32 num = CollectOffers("longrest", items, 0, ArrayCount(items));
  RunChecklistItems("Long Rest", items, num);
  SaveGame();  // a completed rest is a save checkpoint (design.md "Data Cards")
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

/*
Level Up (design.md "Leveling Up"): raise the Level stat (Level-derived stats
recompute through the DAG), work the per-level offers cards already held make
on "levelup" as a checklist, then grant any feature that unlocks at the new
level — after the offers, so a feature gained this level doesn't also offer
this turn.
*/
static void LevelUpAction(void)
{
  Stat *level = GetStat("Level");
  i32 newLevel = StatValue("Level") + 1;

  static char title[16];
  title[0] = 0;
  char *cur = StrCat(title, "Level ");
  cur = NumToString(newLevel, cur);
  *cur = 0;

  // confirmed: choosing it bumps Level (cascading every derived stat) and
  // ends in a save checkpoint — unwinding an accident is manual
  static char prompt[24];
  prompt[0] = 0;
  cur = StrCat(prompt, "Level up to ");
  *cur = 0;  // StrCat appends at the terminator
  cur = NumToString(newLevel, cur);
  *cur++ = '?';
  *cur = 0;
  if (!RunConfirm(prompt, "Level Up", "Cancel")) return;

  UpdateStat(level, newLevel);

  MenuItem items[16] = {0};
  u32 num = CollectOffers("levelup", items, 0, ArrayCount(items));
  RunChecklistItems(title, items, num);

  // features that unlock at the new level (subclass empty or matching)
  MenuItem fitems[16] = {0};
  u32 fnum = 0;
  for (u32 i = 0; i < NumCardsOfType('F') && fnum < ArrayCount(fitems); i++) {
    Card *def = CardOfTypeAt('F', i);
    if (CardInt(def, HashStr("level"), 0) != newLevel) continue;
    u32 subclass = CardStringHash(def, HashStr("subclass"));
    if (subclass && subclass != (u32)StatValue("Subclass")) continue;
    if (FeatureGranted(def)) continue;
    ciKind[fnum] = CI_FEATURE;
    ciFeature[fnum] = def;
    fitems[fnum].label = GetString(def->id);
    fnum++;
  }
  RunChecklistItems(title, fitems, fnum);
  SaveGame();  // a completed Level Up is a save checkpoint
}

// the shared entries, on every page
static MenuItem actionItems[] = {
  {"Dice Check", DiceCheckAction, nil, false},
  {"Attack", AttackAction, nil, false},
  {"Cast Spell", CastSpellAction, nil, false},
  {"Damage/Heal", DamageHealAction, nil, false},
  {"Initiative", InitiativeAction, nil, false},
  {"Rest", RestAction, nil, false},
  {"Level Up", LevelUpAction, nil, false},
  {"Scan Card", RunScanDialog, nil, false},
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

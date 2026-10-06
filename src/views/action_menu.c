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
#include "effect.h"
#include "spells.h"

// action menu stubs; each will grow into its dialog flow
static const struct { char *label; char *stat; } saves[] = {
  {"STR Save", "SaveSTR"}, {"DEX Save", "SaveDEX"}, {"CON Save", "SaveCON"},
  {"INT Save", "SaveINT"}, {"WIS Save", "SaveWIS"}, {"CHA Save", "SaveCHA"},
};
static MenuItem saveItems[ArrayCount(saves)];
static Menu saveMenu;

// the skill label<->stat table lives in stats.c (shared with ^SkillRoll)
static MenuItem skillItems[NUM_SKILLS];
static char skillMods[NUM_SKILLS][8];
static Menu skillMenu;

/*
Roll context (design.md "Roll context"): the flow that starts a roll parks
its typed context before the roll's own flow opens (nested flows inherit),
so riders read it through the typed traps — Dodging on ^CurSave "DEX",
Cloak of Elvenkind on ^CurSkill "Stealth".
*/
static void RunContextTest(char *title, u32 type, i32 mod, void (*park)(i32), char *value)
{
  OpenFlowContext();
  park((i32)HashStr(value));
  RunD20Test(title, type, mod);
  CloseFlowContext();
}

static void SkillCheckAction(void)
{
  for (u32 i = 0; i < NUM_SKILLS; i++) {
    i32 mod = StatValue(Skills[i].stat);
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
    RunContextTest(Skills[choice].label, ROLL_CHECK,
        StatValue(Skills[choice].stat), ParkCurSkill, Skills[choice].stat);
  }
}

// the bare ability names cards compare CurSave against ("DEX")
static char *saveAbility[] = {"STR", "DEX", "CON", "INT", "WIS", "CHA"};

static void SavingThrowAction(void)
{
  i32 choice = RunMenu(&saveMenu);
  if (choice >= 0) {
    RunContextTest(saves[choice].label, ROLL_SAVE,
        StatValue(saves[choice].stat), ParkCurSave, saveAbility[choice]);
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
  // the hook fires inside a flow, so a callback's roll (Concentration's CON
  // save through ^SaveRoll) joins this flow's context rather than nesting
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

// <amount> <type> ^Damage / <amount> ^Heal: statlang hit-point changes go
// through the same path as the action — damage enters the predamage
// negotiation (type 0 = untyped) so resistances apply no matter who deals
// it, then temp HP absorb and the "damage" hook; healing respects the caps
void TrapDamage(CalcState *state)
{
  Assert(state->top >= 2);
  u32 type = (u32)state->stack[--state->top];
  ApplyTypedDamage(state->stack[--state->top], type);
}

void TrapHeal(CalcState *state)
{
  Assert(state->top >= 1);
  ApplyHeal(state->stack[--state->top]);
}

/*
<amount> <type> <matchType> ^Resist / ^Vulnerable / ^Immune: a set-only
mark, not arithmetic — consume the hook's inputs and, when the entered type
matches (matchType 0 marks unconditionally, for a card that tested its own
condition), mark the flow. The flow computes halve/double/zero once at
close, in the rules' order. Set-only and idempotent: "multiple instances
count as only one" needs no per-event guard.
*/
static void MarkTypedDamage(CalcState *state, u32 markKey)
{
  Assert(state->top >= 3);
  u32 matchType = (u32)state->stack[--state->top];
  u32 type = (u32)state->stack[--state->top];
  state->top--;  // amount
  if (matchType != 0 && type != matchType) return;
  SetMark(state, markKey);
}

void TrapResist(CalcState *state)
{
  MarkTypedDamage(state, HashStr("Resisted"));
}

void TrapVulnerable(CalcState *state)
{
  MarkTypedDamage(state, HashStr("Vulnerable"));
}

void TrapImmune(CalcState *state)
{
  MarkTypedDamage(state, HashStr("Immune"));
}

/*
The typed damage flow: prompt the amount, then the type (defaulting to
None), fire "predamage" (each callback returns a signed delta, they sum),
then compute the result once in the rules' order — max(0, amount + deltas),
zeroed if immune, else halved if resisted, then doubled if vulnerable. The
adjusted amount goes through ApplyDamage, which fires the "damage" hook with
the figure actually taken.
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
  i32 delta = FireDeltas("predamage", amount, (i32)type);

  CalcState st;
  InitCalcState(&st);
  bool immune = IsMarked(&st, HashStr("Immune"));
  bool resisted = IsMarked(&st, HashStr("Resisted"));
  bool vulnerable = IsMarked(&st, HashStr("Vulnerable"));
  FreeContext(&st);
  CloseFlowContext();

  i32 final = Max(0, amount + delta);
  if (immune) final = 0;
  else {
    if (resisted) final /= 2;
    if (vulnerable) final *= 2;
  }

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
      ParkCurSkill, "Initiative");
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
                  (i16)StatValue("ModCON"), 0, false };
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
The automatic half of a rest or level event (design.md "The rest and level
events"): run the named code attribute — onshortrest/onlongrest/onlevelup —
on every live instance of every kind, each as the current entity. These are
unscoped code attributes read by name, not registered hooks; a nil attr is
a no-op. Effects are snapshotted first: an overnight effect's onlongrest
removes itself, mutating the active list mid-run.
*/
static void RunEventOn(void *entity, Card *def, u32 name)
{
  char *code = CardCode(def, name);
  if (!code) return;
  void *prev = SetCurrentEntity(entity);
  CalcState st;
  InitCalcState(&st);
  st.pc = (u8*)code;
  Eval(&st);
  Assert(st.top == 0);
  Assert(st.auxTop == 0);
  FreeContext(&st);
  SetCurrentEntity(prev);
}

// Instances are snapshotted by id first: an instance's code may remove
// others (or itself), so each one is looked up again before it runs.
static void RunEventCode(char *key)
{
  u32 name = HashStr(key);

  u32 *ids = 0;
  Feature **feats = GrantedFeatures();
  for (u32 i = 0; i < VecCount(feats); i++) VecPush(ids, feats[i]->id);
  for (u32 i = 0; i < VecCount(ids); i++) {
    Feature *feat = FeatureById(ids[i]);
    if (feat) RunEventOn(feat, feat->def, name);
  }

  VecTrunc(ids, 0);
  for (u32 i = 0; i < NumActiveEffects(); i++) VecPush(ids, ActiveEffectAt(i)->id);
  for (u32 i = 0; i < VecCount(ids); i++) {
    Effect *effect = EffectById(ids[i]);
    if (effect) RunEventOn(effect, effect->def, name);
  }

  VecTrunc(ids, 0);
  for (u32 i = 0; i < NumItems(); i++) VecPush(ids, ItemAt(i)->id);
  for (u32 i = 0; i < VecCount(ids); i++) {
    Item *item = ItemById(ids[i]);
    if (item) RunEventOn(item, item->def, name);
  }
  FreeVec(ids);

  for (u32 i = 0; i < NumKnown(); i++) {
    Card *sp = GetSpell(KnownSpellAt(i));
    RunEventOn(sp, sp, name);
  }
}

/*
A short rest runs the automatic half first — every live instance's
onshortrest (The Third Eye ending its benefit) — then builds its checklist:
its built-in steps (Spend Hit Dice, present with Hit Dice left and HP below
max; Attune, present with an unattuned attunable item and a free slot) and
every card's shortrestactions rows (Arcane Recovery, Memorize Spell). See
design.md "The rest and level events".
*/
static void ShortRestAction(void)
{
  RunEventCode("onshortrest");

  OfferReset();
  if (StatValue("NumHitDie") > 0 && StatValue("HP") < StatValue("MaxHP")) {
    OfferPushStep("Spend Hit Dice", SpendHitDie);
  }
  if (NumAttuned() < (u32)StatValue("MaxAttuned") && HasUnattuned()) {
    OfferPushStep("Attune", AttuneOne);
  }
  CollectOffers("shortrestactions");
  RunOfferChecklist("Short Rest");
  SaveGame();  // a completed rest is a save checkpoint (design.md "Data Cards")
}

/*
2024 Long Rest: regain all lost HP and spent Hit Dice, temporary HP ends
(applied here in C). The event splits (design.md "The rest and level
events"): every live instance's onlongrest runs the automatic recharges
(Spellcasting clearing its used-slot counters, Portent rerolling its dice,
overnight effects removing themselves), then the longrestactions rows
(Change Prepared Spells) collect into the checklist. Ability-score and
HP-maximum restoration wait for the effects system, since reductions will
be modeled as effects.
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

  RunEventCode("onlongrest");

  OfferReset();
  CollectOffers("longrestactions");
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
recompute through the DAG), then run the level's event split (design.md "The
rest and level events") — every assigned card's onlevelup runs the automatic
per-level work (Tough's +2), then the levelupactions rows cards already held
make collect into a checklist, joined at the front by the pending setup rows
of features granted at the new level.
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

  /*
  The automatic half runs first — every live instance's onlevelup — then
  the RECURRING per-level offers collect from levelupactions. A feature
  granted while this runs surfaces its first-assignment choices below as
  pending setups, pushed to the checklist's front (design.md "Leveling Up").
  */
  u32 before = VecCount(GrantedFeatures());
  RunEventCode("onlevelup");

  // grant this level's newly-owed features (design.md "Leveling Up"):
  // AFTER onlevelup, so a same-level grant's arrival is its onadd's job,
  // never an onlevelup for the level it arrived at. Their pending setups
  // surface below via PushPendingSetup; the mid-checklist subclass pick
  // sweeps again on its own (the Subclass observer) into the open list.
  RunGrantSweep();

  OfferReset();
  CollectOffers("levelupactions");

  PushPendingSetup(before);
  // a checklist item that widens the grants mid-run (the level-3
  // subclass pick) grows the open checklist in place (offers.c's
  // feature-change observer) — no follow-up pass needed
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

  for (u32 i = 0; i < NUM_SKILLS; i++) {
    skillItems[i].label = Skills[i].label;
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
  if (leaf) {
    leaf();  // over the main screen, menus gone
    // a leaf's mutations land AFTER its menus popped (LearnSpell fires
    // once its RunMenu returns), so the pop-time reactivation saw stale
    // state — activate again so the page rebuilds before the repaint
    ActivateView(GetPageList(), true);
  }
  RedrawPage();  // whatever the menus and flows covered
}

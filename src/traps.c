#include "traps.h"
#include "attack.h"
#include "combat.h"
#include "cast.h"
#include "damage.h"
#include "effect.h"
#include "feature.h"
#include "hooks.h"
#include "instance.h"
#include "gear.h"
#include "item.h"
#include "roll.h"
#include "context.h"
#include "damage.h"
#include "kit.h"
#include "spells.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"
#include "stats.h"
#include "prof.h"

#define RequireArgs(state, n)  Assert((state)->top >= (n))
#define Pop(state)  ((state)->stack[--(state)->top])
#define Push(state, val) do { \
  Assert((state)->top < ArrayCount((state)->stack)); \
  (state)->stack[(state)->top++] = (val); \
} while (0)

static void TrapAlert(CalcState *state);
static void TrapConfirm(CalcState *state);
static void TrapRemind(CalcState *state);
static void TrapFormat(CalcState *state);
static void TrapSetStat(CalcState *state);
static void TrapGetStat(CalcState *state);
static void TrapGetState(CalcState *state);
static void TrapRemaining(CalcState *state);
static void TrapSpend(CalcState *state);
static void TrapRestore(CalcState *state);
static void TrapSetState(CalcState *state);
static void TrapSelf(CalcState *state);
static void TrapVariant(CalcState *state);
static void TrapSetVariant(CalcState *state);
static void TrapRemoveSelf(CalcState *state);
static void TrapLabel(CalcState *state);
static void TrapTile(CalcState *state);
static void TrapSpacing(CalcState *state);
static void TrapCheck(CalcState *state);
static void TrapSpent(CalcState *state);
static void TrapCharges(CalcState *state);
static void TrapValue(CalcState *state);
static void TrapFraction(CalcState *state);
static void TrapOptions(CalcState *state);
static void TrapRand(CalcState *state);
static void TrapMin(CalcState *state);
static void TrapMax(CalcState *state);
static void TrapContains(CalcState *state);
static void TrapEach(CalcState *state);
static void TrapTimes(CalcState *state);
static void TrapFilter(CalcState *state);

typedef void (*TrapFn)(CalcState *state);
typedef struct {
  char *name;
  TrapFn fn;
} TrapDef;

static TrapDef trapDefs[] = {
  {"Alert", TrapAlert},
  {"Remind", TrapRemind},
  {"SpendTime", TrapSpendTime},
  {"UseAttack", TrapUseAttack},
  {"Rounds", TrapRounds},
  {"SetTime", TrapSetTime},
  {"RollValues", TrapRollValues},
  {"WeaponAttack", TrapWeaponAttack},
  {"SlotsLeft", TrapSlotsLeft},
  {"RestoreSlots", TrapRestoreSlots},
  {"Confirm", TrapConfirm},
  {"Format", TrapFormat},
  {"SetStat", TrapSetStat},
  {"GetStat", TrapGetStat},
  {"AddEffect", TrapAddEffect},
  {"AddDependent", TrapAddDependent},
  {"RemoveDependent", TrapRemoveDependent},
  {"Prevent", TrapPrevent},
  {"RemoveEffect", TrapRemoveEffect},
  {"EndSpell", TrapEndSpell},
  {"UseSelf", TrapUseSelf},
  {"SpendHitDie", TrapSpendHitDie},
  {"HasEffect", TrapHasEffect},
  {"RemoveSelf", TrapRemoveSelf},
  {"PickDie", TrapPickDie},
  {"DamageRoll", TrapDamageRoll},
  {"DamageRolls", TrapDamageRolls},
  {"CheckRoll", TrapCheckRoll},
  {"HealRoll", TrapHealRoll},
  {"RollPool", TrapRollPool},
  {"AddDice", TrapAddDice},
  {"SetDie", TrapSetDie},
  {"UnrollDie", TrapUnrollDie},
  {"SetFlag", TrapSetFlag},
  {"RollDice", TrapRollDice},
  {"EndRoll", TrapEndRoll},
  {"RollNote", TrapRollNote},
  {"SaveNote", TrapSaveNote},
  {"TargetSave", TrapTargetSave},
  {"Dice", TrapDice},
  {"DieInfo", TrapDieInfo},
  {"TestDice", TrapTestDice},
  {"HasFlag", TrapHasFlag},
  {"RollValue", TrapRollValue},
  {"Context", TrapContext},
  {"Applied", TrapApplied},
  {"SetApplied", TrapSetApplied},
  {"Ask", TrapAsk},
  {"Each", TrapEach},
  {"Times", TrapTimes},
  {"Filter", TrapFilter},
  {"SaveRoll", TrapSaveRoll},
  {"SpellAttack", TrapSpellAttack},
  {"Resist", TrapResist},
  {"Vulnerable", TrapVulnerable},
  {"Immune", TrapImmune},
  {"Label", TrapLabel},
  {"Tile", TrapTile},
  {"Spacing", TrapSpacing},
  {"Check", TrapCheck},
  {"Spent", TrapSpent},
  {"Charges", TrapCharges},
  {"Value", TrapValue},
  {"Fraction", TrapFraction},
  {"Options", TrapOptions},
  {"Rand", TrapRand},
  {"Min", TrapMin},
  {"Max", TrapMax},
  {"Contains", TrapContains},
  {"PickSlots", TrapPickSlots},
  {"LearnSpells", TrapLearnSpells},
  {"ForgetSpells", TrapForgetSpells},
  {"Spells", TrapSpells},
  {"SpellQuery", TrapSpellQuery},
  {"SpellInfo", TrapSpellInfo},
  {"PrepareSpells", TrapPrepareSpells},
  {"UnprepareSpells", TrapUnprepareSpells},
  {"GrantFeature", TrapGrantFeature},
  {"RevokeGrants", TrapRevokeGrants},
  {"RevokeFeature", TrapRevokeFeature},
  {"Granted", TrapGranted},
  {"SetVariant", TrapSetVariant},
  {"AbilityBumps", TrapAbilityBumps},
  {"Menu", TrapMenu},
  {"Choose", TrapChoose},
  {"ApplyStats", TrapApplyStats},
  {"RevertStats", TrapRevertStats},
  {"AskNumber", TrapAskNumber},
  {"GetState", TrapGetState},
  {"Remaining", TrapRemaining},
  {"Spend", TrapSpend},
  {"Restore", TrapRestore},
  {"Self", TrapSelf},
  {"SetState", TrapSetState},
  {"Variant", TrapVariant},
  {"AddItem", TrapAddItem},
  {"HasItem", TrapHasItem},
  {"RemoveItem", TrapRemoveItem},
  {"Pay", TrapPay},
  {"ItemInfo", TrapItemInfo},
  {"ItemQuery", TrapItemQuery},
  {"SetDuration", TrapSetDuration},
  {"Send", TrapSend},
  {"Prof", TrapProf},
  {"GainProf", TrapGainProf},
  {"LoseProf", TrapLoseProf},
  {"PutItemIn", TrapPutItemIn},
  {"Equipped", TrapEquipped},
  {"Attuned", TrapAttuned},
  {"Attack", TrapAttack},
  {"PickAttack", TrapPickAttack},
  {"ChooseFeat", TrapChooseFeat},
  {"Cast", TrapCast},
  {"CastAt", TrapCastAt},
  {"Prepay", TrapPrepay},
  {"Resolve", TrapResolve},
  {"ExpendSlot", TrapExpendSlot},
  {"SetContext", TrapSetContext},
  {"CaptureContext", TrapCaptureContext},
  {"WithContext", TrapWithContext},
  {"Damage", TrapDamage},
  {"Heal", TrapHeal},
  {"GainTempHP", TrapGainTempHP},
  {"Die", TrapDie},
};

static HashMap trapMap = EmptyHashMap;

void InitTraps(void)
{
  for (u32 i = 0; i < ArrayCount(trapDefs); i++) {
    u32 hash = HashStr(trapDefs[i].name);
    HashMapSet(&trapMap, hash, i);
  }
  SetHookOwnerIdFn(EntityInstanceId);  // hooks fire in instance-id order
}

static u32 prompts;
u32 PromptCount(void) { return prompts; }
void NotePrompt(void) { prompts++; }

// the traps that ask the player something (rolls note it as they open)
static bool Asks(TrapFn fn)
{
  return fn == TrapConfirm || fn == TrapMenu || fn == TrapChoose || fn == TrapAskNumber
      || fn == TrapAbilityBumps || fn == TrapChooseFeat || fn == TrapPickSlots;
}

void DoTrap(u32 trapNum, CalcState *state)
{
  u32 index;
  Assert(HashMapFetch(&trapMap, trapNum, &index));
  if (Asks(trapDefs[index].fn)) NotePrompt();
  trapDefs[index].fn(state);
}

// the entity's display name through the kind chain (the same verification
// ^State uses), or nil for an unknown entity
char *EntityCardName(void *entity)
{
  u32 id = EntityCardId(entity);
  return id ? GetString(id) : nil;
}

// the entity's instance id (model.md "Instances"), or 0 for none; a spell
// card mid-cast answers with its learned instance
u32 EntityInstanceId(void *entity)
{
  if (!entity) return 0;
  Instance *inst = InstanceForEntity(entity);
  if (inst) return inst->id;
  Card *spell = SpellForEntity(entity);
  if (spell) return SpellInstance(spell->id);
  return 0;
}

// ^Self -- id: the instance whose code is running (0 for none)
static void TrapSelf(CalcState *state)
{
  Push(state, (i32)EntityInstanceId(CurrentEntity()));
}

// the entity's defining card id through the same chain, or 0 — what the
// group-adding traps stamp as a dice group's source (design.md "Rolling
// Dice"); the id is a registered title, so GetString(id) always displays
u32 EntityCardId(void *entity)
{
  if (!entity) return 0;
  Instance *inst = InstanceForEntity(entity);
  if (inst) return inst->def->id;
  Card *spell = SpellForEntity(entity);
  if (spell) return spell->id;
  return 0;
}

/*
The shared formatter: pops the format's % values off the stack and builds
the text. A format with no placeholders allocates nothing — the interned
string itself comes back, flagged unowned.
*/
static char *FormatArgs(CalcState *state, u32 fmtHash, bool *allocated)
{
  char *fmt = GetString(fmtHash);
  u32 numItems = 0;
  u32 fmtLen = 0;
  bool breaks = false;
  for (char *cur = fmt; *cur != 0; cur++) {
    if (cur[0] == '\\' && cur[1] == 'n') breaks = true;
    if (*cur == '%') {
      cur++;
      if (*cur == '+') cur++;  // %+d: signed number ("+3", "-1")
      Assert(*cur == 'd' || *cur == 's');  // %d number, %s string hash
      numItems++;
    } else {
      fmtLen++;
    }
  }

  if (numItems == 0 && !breaks) {
    *allocated = false;
    return fmt;
  }

  RequireArgs(state, numItems);
  u32 firstItem = state->top - numItems;

  // measure each item against its placeholder type
  u32 itemsLen = 0;
  u32 item = firstItem;
  for (char *cur = fmt; *cur != 0; cur++) {
    if (*cur != '%') continue;
    cur++;
    i32 value = state->stack[item++];
    if (*cur == '+') {
      cur++;
      if (value >= 0) itemsLen++;  // the explicit '+' (negatives carry '-')
    }
    itemsLen += *cur == 's' ? StrLen(GetString((u32)value))
                            : NumDigits(value, 10);
  }

  char *msg = Alloc(fmtLen + itemsLen + 1);
  item = firstItem;
  char *dst = msg;
  for (char *src = fmt; *src != 0; src++) {
    if (src[0] == '\\' && src[1] == 'n') {  // a line break
      *dst++ = '\n';
      src++;
    } else if (*src == '%') {
      src++;
      i32 value = state->stack[item++];
      if (*src == '+') {
        src++;
        if (value >= 0) *dst++ = '+';
      }
      if (*src == 's') {
        for (char *text = GetString((u32)value); *text; text++) *dst++ = *text;
      } else {
        NumToString(value, dst);
        dst += NumDigits(value, 10);
      }
    } else {
      *dst++ = *src;
    }
  }
  *dst = 0;
  state->top -= numItems;

  *allocated = true;
  return msg;
}

static void TrapAlert(CalcState *state)
{
  RequireArgs(state, 1);
  bool allocated;
  char *msg = FormatArgs(state, Pop(state), &allocated);
  Alert(msg);
  if (allocated) Free(msg);
}

// args… text ^Remind: ^Alert, once per card per hook firing (two Prone
// reminding at your turn's start show once)
static void TrapRemind(CalcState *state)
{
  RequireArgs(state, 1);
  bool allocated;
  char *msg = FormatArgs(state, Pop(state), &allocated);
  if (RemindOnce(EntityCardId(CurrentEntity()))) Alert(msg);
  if (allocated) Free(msg);
}

/*
<values…> <fmt> <yes> <no> ^Confirm -- 0/1: the modal confirm with ^Alert's
formatting; yes/no are label hashes. The no button is the pre-selected safe
out. ^Alert tells, ^Menu chooses, ^Confirm asks — a card's gate for "you
may, at a cost" (a potion at full HP, Dodging at Speed 0).
*/
static void TrapConfirm(CalcState *state)
{
  RequireArgs(state, 3);
  u32 noHash = Pop(state);
  u32 yesHash = Pop(state);
  bool allocated;
  char *msg = FormatArgs(state, Pop(state), &allocated);
  bool yes = RunConfirm(msg, GetString(yesHash), GetString(noHash));
  if (allocated) Free(msg);
  Push(state, yes ? 1 : 0);
}

// <values> <fmt> ^Format: builds a display string, pushing its address —
// dialog info parameters take addresses, not hashes. The context's strings
// arena owns an allocated result (see design.md "Strings").
// args… text ^Format -- string: the formatted text, as a string hash
static void TrapFormat(CalcState *state)
{
  RequireArgs(state, 1);
  bool allocated;
  char *msg = FormatArgs(state, Pop(state), &allocated);
  u32 hash = InternString(msg, StrLen(msg));
  if (allocated) Free(msg);
  Push(state, (i32)hash);
}

/*
Widget traps: each pops its arguments, builds a view, and pushes it. A
feature's view expression leaves its widgets on the stack, and the feature
row collects them (see BuildFeatureView).
*/

static void TrapLabel(CalcState *state)
{
  RequireArgs(state, 1);
  u32 strHash = Pop(state);
  // hash 0 is an unset slot (a blank Spell Scroll's spell) — an empty
  // label, not a lookup crash, so ^Label works on optional state
  LabelView *label = NewLabelView(strHash ? GetString(strHash) : "");
  Push(state, (i32)label);
}

// <tileNum> ^Tile: an 8x8 spritesheet tile drawn into the row by copying
// its pixels (like a glyph), not an OAM sprite. The number is sheet-
// relative — 0 is the first tile — so the card author counts from the top
// of sprites.tga, not from the 512 base the sheet loads into. A state-read
// number (`[expr] ^State ^Tile`) is captured at build and refreshes on the
// row's rebuild.
static void TrapTile(CalcState *state)
{
  RequireArgs(state, 1);
  u16 tile = (u16)Pop(state);
  Push(state, (i32)NewTileView(SHEET_TILE_BASE + tile));
}

static void TrapSpacing(CalcState *state)
{
  Push(state, (i32)NewSpacer());
}

// <binding quote> ^Check: a checkbox reflecting the quote's value
static void TrapCheck(CalcState *state)
{
  RequireArgs(state, 1);
  u8 *binding = (u8*)Pop(state);
  Push(state, (i32)NewCheckboxView(binding));
}

// <binding quote> ^Spent: a number dimmed by its paired toggle;
// the quote pushes (value, used)
static void TrapSpent(CalcState *state)
{
  RequireArgs(state, 1);
  u8 *binding = (u8*)Pop(state);
  Push(state, (i32)NewSpentView(binding));
}

// ^DismissModal: dismisses the modal the running expression was invoked
// over, once control returns to it. An action uses this before ^Reroll.

// <binding quote> ^Charges: slot pips; the quote pushes (total, used)
static void TrapCharges(CalcState *state)
{
  RequireArgs(state, 1);
  u8 *binding = (u8*)Pop(state);
  Push(state, (i32)NewChargesView(binding));
}

// <binding quote> ^Value: a bare number reflecting the quote's value
static void TrapValue(CalcState *state)
{
  RequireArgs(state, 1);
  u8 *binding = (u8*)Pop(state);
  Push(state, (i32)NewValueView(binding));
}

// <binding quote> ^Fraction: "used/total" text; the quote pushes
// (total, used) — the same binding shape as ^Charges, for big pools
static void TrapFraction(CalcState *state)
{
  RequireArgs(state, 1);
  u8 *binding = (u8*)Pop(state);
  Push(state, (i32)NewFractionView(binding));
}

// <labels> <binding quote> ^Options: a string chosen from a list by the
// quote's value; the view copies the labels out of the build context
static void TrapOptions(CalcState *state)
{
  RequireArgs(state, 2);
  u8 *binding = (u8*)Pop(state);
  u32 labelsID = (u32)Pop(state);
  i32 *labels = GetList(state, labelsID);
  Push(state, (i32)NewOptionsView(labels, VecCount(labels), binding));
}

// <n> ^Rand: a random roll, 1..n
static void TrapRand(CalcState *state)
{
  static bool seeded = false;
  RequireArgs(state, 1);
  i32 n = Pop(state);
  Assert(n > 0);
  if (!seeded) { SeedRandom(TickCount()); seeded = true; }
  Push(state, 1 + Random() % n);
}

// <a> <b> ^Min / ^Max: the smaller / the larger
static void TrapMin(CalcState *state)
{
  RequireArgs(state, 2);
  i32 b = Pop(state), a = Pop(state);
  Push(state, Min(a, b));
}

static void TrapMax(CalcState *state)
{
  RequireArgs(state, 2);
  i32 b = Pop(state), a = Pop(state);
  Push(state, Max(a, b));
}

// <x> <list> ^Contains: 1 when x is an element of the list
static void TrapContains(CalcState *state)
{
  RequireArgs(state, 2);
  i32 *list = GetList(state, (u32)Pop(state));
  i32 x = Pop(state);
  bool found = false;
  for (u32 i = 0; i < VecCount(list) && !found; i++) found = list[i] == x;
  Push(state, found);
}

/*
The loops (guide §H.12): the quote runs on this state's own stacks, once
per element, so what it pushes stays (inside a list, it lands in the list);
a guard inside it ends only that iteration.
*/
// list quote ^Each: the quote once per element, the element pushed
static void TrapEach(CalcState *state)
{
  RequireArgs(state, 2);
  u8 *quote = (u8*)Pop(state);
  u32 id = (u32)Pop(state);
  for (u32 i = 0; i < VecCount(GetList(state, id)); i++) {
    Push(state, GetList(state, id)[i]);  // the quote may grow the list table
    CallQuote(state, quote);
  }
}

// n quote ^Times: the quote n times, the index pushed
static void TrapTimes(CalcState *state)
{
  RequireArgs(state, 2);
  u8 *quote = (u8*)Pop(state);
  i32 n = Pop(state);
  for (i32 i = 0; i < n; i++) {
    Push(state, i);
    CallQuote(state, quote);
  }
}

// list quote ^Filter -- list': the elements the quote (x -- 0/1) keeps
static void TrapFilter(CalcState *state)
{
  RequireArgs(state, 2);
  u8 *quote = (u8*)Pop(state);
  u32 id = (u32)Pop(state);
  i32 *kept = 0;
  VecMakeRoom(kept, 1);
  for (u32 i = 0; i < VecCount(GetList(state, id)); i++) {
    i32 x = GetList(state, id)[i];
    Push(state, x);
    CallQuote(state, quote);
    RequireArgs(state, 1);
    if (Pop(state)) VecPush(kept, x);
  }
  Push(state, (i32)AddList(state, kept));
}

// stores a value to a stat: <value> <name> ^SetStat
static void TrapSetStat(CalcState *state)
{
  RequireArgs(state, 2);
  u32 id = Pop(state);
  i32 value = Pop(state);
  UpdateStat(GetStatByID(id), value);
}

// <name> ^GetStat: a stat's effective value by name hash — the dynamic read
// beside ^SetStat. A bare symbol reads a stat statically; ^GetStat serves code
// whose stat name is data (a feat's chosen-ability claim).
static void TrapGetStat(CalcState *state)
{
  RequireArgs(state, 1);
  Stat *stat = GetStatByID((u32)Pop(state));
  state->stack[state->top++] = stat->value + stat->adj;
}


/*
Applied marks: the once-per-flow latch (design.md "Flow contexts and
working memory"). <key> ^Applied reads whether the key was marked in this
flow (0 when never set — unset is not an error), <key> ^SetApplied marks
it. Set-only, dying with the flow. The gate reads; only the pressed action
marks, so an offer collected without a button press never consumes it.
*/



/*
Private card state: named slots on the current entity, resolved through
the kind chain — each module verifies the entity against its own instances
and hands back the slot (see design.md "Cards"). Writes repaint the kind's
rows and invalidate the prepared-spell cache (claim slots feed it; a
redundant invalidation just recollects lazily).
*/

// the running instance and its slot's index; asserts on a missing slot
// (an authoring bug)
static Instance *SelfSlot(u32 nameHash, u32 *slot)
{
  Instance *inst = SelfInstance();
  Assert(inst);
  i32 n = SlotIndex(inst, nameHash);
  Assert(n >= 0);
  *slot = (u32)n;
  return inst;
}

static u8 SlotType(Instance *inst, u32 slot)
{
  return CardSlots(inst->def)[slot].vtype;
}

// name ^GetState -- value: a plain slot's value, a copy of a list slot's
// elements, or a pool's uses left
static void TrapGetState(CalcState *state)
{
  RequireArgs(state, 1);
  u32 slot;
  Instance *inst = SelfSlot((u32)Pop(state), &slot);
  i32 value;
  if (SlotType(inst, slot) == VALUE_LIST) {
    i32 *copy = 0;
    i32 *list = SlotList(inst, slot);
    for (u32 i = 0; i < VecCount(list); i++) VecPush(copy, list[i]);
    VecMakeRoom(copy, 1);  // an empty list is still a list
    value = (i32)AddList(state, copy);
  } else if (SlotType(inst, slot) == VALUE_POOL) {
    value = PoolRemaining(inst, slot);
  } else {
    value = inst->state[slot];
  }
  Push(state, value);
}

// value name ^SetState: plain slots only; a list slot stores a copy of a
// list's values (0 empties it)
static void TrapSetState(CalcState *state)
{
  RequireArgs(state, 2);
  u32 slot;
  Instance *inst = SelfSlot((u32)Pop(state), &slot);
  i32 value = Pop(state);
  Assert(SlotType(inst, slot) != VALUE_POOL);  // pools change by ^Spend/^Restore
  if (SlotType(inst, slot) == VALUE_LIST) {
    i32 *copy = 0;
    i32 *list = value ? GetList(state, value) : 0;
    for (u32 i = 0; i < VecCount(list); i++) VecPush(copy, list[i]);
    SetSlotList(inst, slot, copy);
  } else {
    inst->state[slot] = value;
  }
  InstanceChanged(inst);
}

static Instance *SelfPool(u32 nameHash, u32 *slot)
{
  Instance *inst = SelfSlot(nameHash, slot);
  Assert(SlotType(inst, *slot) == VALUE_POOL);
  return inst;
}

// name ^Remaining -- n
static void TrapRemaining(CalcState *state)
{
  RequireArgs(state, 1);
  u32 slot;
  Instance *inst = SelfPool((u32)Pop(state), &slot);
  Push(state, PoolRemaining(inst, slot));
}

// n name ^Spend -- 1/0: refused, with an alert, when fewer remain
static void TrapSpend(CalcState *state)
{
  RequireArgs(state, 2);
  u32 slot;
  Instance *inst = SelfPool((u32)Pop(state), &slot);
  i32 n = Pop(state);
  i32 left = PoolRemaining(inst, slot);
  if (n > left) {
    Alert(left ? "Not enough uses left" : "No uses left");
    Push(state, 0);
    return;
  }
  SetPoolRemaining(inst, slot, left - n);
  Push(state, 1);
}

// n name ^Restore: add n back, capped at the max
static void TrapRestore(CalcState *state)
{
  RequireArgs(state, 2);
  u32 slot;
  Instance *inst = SelfPool((u32)Pop(state), &slot);
  i32 n = Pop(state);
  SetPoolRemaining(inst, slot, PoolRemaining(inst, slot) + n);
}

// ^Variant -- variant: the running instance's variant (0 for none)
static void TrapVariant(CalcState *state)
{
  Instance *inst = SelfInstance();
  Push(state, inst ? (i32)inst->variant : 0);
}

/*
variant ^SetVariant: re-variant the running instance in place. Its id is
its identity, so what it sourced stays attached. Refused with an alert when
that (name, variant) already exists (the choosing row disables taken
variants via ^Granted first).
*/
static void TrapSetVariant(CalcState *state)
{
  RequireArgs(state, 1);
  u32 variant = (u32)Pop(state);
  Instance *inst = SelfInstance();
  if (!inst || inst->variant == variant) return;
  for (u32 i = 0; i < NumInstances(); i++) {
    Instance *other = InstanceAt(i);
    if (other != inst && other->def == inst->def && other->variant == variant
        && !other->removing) {
      char msg[128] = "You already have ";
      char *e = StrCat(msg, InstanceLabel(other));
      *e = 0;
      Alert(msg);
      return;
    }
  }
  inst->variant = variant;
  InstanceChanged(inst);
}

// ^RemoveSelf: remove the running instance (and its children)
static void TrapRemoveSelf(CalcState *state)
{
  (void)state;
  Instance *inst = SelfInstance();
  if (inst) RemoveInstance(inst);
}

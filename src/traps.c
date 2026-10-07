#include "traps.h"
#include "attack.h"
#include "effect.h"
#include "feature.h"
#include "hooks.h"
#include "instance.h"
#include "item.h"
#include "kit.h"
#include "spells.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"
#include "stats.h"

#define RequireArgs(state, n)  Assert((state)->top >= (n))
#define Pop(state)  ((state)->stack[--(state)->top])
#define Push(state, val) do { \
  Assert((state)->top < ArrayCount((state)->stack)); \
  (state)->stack[(state)->top++] = (val); \
} while (0)

static void TrapAlert(CalcState *state);
static void TrapConfirm(CalcState *state);
static void TrapFormat(CalcState *state);
static void TrapSetStat(CalcState *state);
static void TrapGetStat(CalcState *state);
static void TrapApplied(CalcState *state);
static void TrapSetApplied(CalcState *state);
static void TrapCurSkill(CalcState *state);
static void TrapCurSave(CalcState *state);
static void TrapCurAttack(CalcState *state);
static void TrapCurDamageType(CalcState *state);
static void TrapRollSource(CalcState *state);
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
static void TrapDismissModal(CalcState *state);

typedef void (*TrapFn)(CalcState *state);
typedef struct {
  char *name;
  TrapFn fn;
} TrapDef;

static TrapDef trapDefs[] = {
  {"Alert", TrapAlert},
  {"Confirm", TrapConfirm},
  {"Format", TrapFormat},
  {"SetStat", TrapSetStat},
  {"GetStat", TrapGetStat},
  {"Applied", TrapApplied},
  {"SetApplied", TrapSetApplied},
  {"CurSkill", TrapCurSkill},
  {"CurSave", TrapCurSave},
  {"CurAttack", TrapCurAttack},
  {"CurDamageType", TrapCurDamageType},
  {"RollSource", TrapRollSource},
  {"AddEffect", TrapAddEffect},
  {"AddDependent", TrapAddDependent},
  {"RemoveDependent", TrapRemoveDependent},
  {"Prevent", TrapPrevent},
  {"RemoveEffect", TrapRemoveEffect},
  {"HasEffect", TrapHasEffect},
  {"RemoveSelf", TrapRemoveSelf},
  {"Concentrate", TrapConcentrate},
  {"AddSpellEffect", TrapAddSpellEffect},
  {"SpellDuration", TrapSpellDuration},
  {"Roll", TrapRoll},
  {"Reroll", TrapReroll},
  {"Reopen", TrapReopen},
  {"PickDie", TrapPickDie},
  {"AddGroup", TrapAddGroup},
  {"DamageRoll", TrapDamageRoll},
  {"RollSpec", TrapRollSpec},
  {"RollResults", TrapRollResults},
  {"SaveRoll", TrapSaveRoll},
  {"SkillRoll", TrapSkillRoll},
  {"SpellAttack", TrapSpellAttack},
  {"Resist", TrapResist},
  {"Vulnerable", TrapVulnerable},
  {"Immune", TrapImmune},
  {"NoConcentration", TrapNoConcentration},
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
  {"PrepareSpell", TrapPrepareSpell},
  {"SwapSpell", TrapSwapSpell},
  {"PreparedList", TrapPreparedList},
  {"PickSlots", TrapPickSlots},
  {"ExpendCast", TrapExpendCast},
  {"FreeCast", TrapFreeCast},
  {"SlotOffers", TrapSlotOffers},
  {"PickSpell", TrapPickSpell},
  {"PickLevel", TrapPickLevel},
  {"SpellFlags", TrapSpellFlags},
  {"SpellSchool", TrapSpellSchool},
  {"SpellKnown", TrapSpellKnown},
  {"SpellLevel", TrapSpellLevel},
  {"SpellPrepared", TrapSpellPrepared},
  {"LearnSpell", TrapLearnSpell},
  {"LearnSpells", TrapLearnSpells},
  {"ForgetSpells", TrapForgetSpells},
  {"ChooseSpells", TrapChooseSpells},
  {"GrantFeature", TrapGrantFeature},
  {"GrantFeatureVersion", TrapGrantFeatureVersion},
  {"RevokeFeatureVersion", TrapRevokeFeatureVersion},
  {"RevokeGrants", TrapRevokeGrants},
  {"Granted", TrapGranted},
  {"SetVariant", TrapSetVariant},
  {"RevertBumps", TrapRevertBumps},
  {"ApplyBumps", TrapApplyBumps},
  {"AbilityBumps", TrapAbilityBumps},
  {"Menu", TrapMenu},
  {"Choose", TrapChoose},
  {"ToggleFlags", TrapToggleFlags},
  {"GetState", TrapGetState},
  {"Remaining", TrapRemaining},
  {"Spend", TrapSpend},
  {"Restore", TrapRestore},
  {"Self", TrapSelf},
  {"SetState", TrapSetState},
  {"Variant", TrapVariant},
  {"AddItem", TrapAddItem},
  {"PutItemIn", TrapPutItemIn},
  {"Equipped", TrapEquipped},
  {"Attuned", TrapAttuned},
  {"Attack", TrapAttack},
  {"PickAttack", TrapPickAttack},
  {"ChooseProfs", TrapChooseProfs},
  {"ChooseFeat", TrapChooseFeat},
  {"Cast", TrapCast},
  {"Castable", TrapCastable},
  {"RollTotal", TrapRollTotal},
  {"Damage", TrapDamage},
  {"Heal", TrapHeal},
  {"SetAdv", TrapSetAdv},
  {"SetDisadv", TrapSetDisadv},
  {"SetCrit", TrapSetCrit},
  {"DismissModal", TrapDismissModal},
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

void DoTrap(u32 trapNum, CalcState *state)
{
  u32 index;
  Assert(HashMapFetch(&trapMap, trapNum, &index));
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
  for (char *cur = fmt; *cur != 0; cur++) {
    if (*cur == '%') {
      cur++;
      if (*cur == '+') cur++;  // %+d: signed number ("+3", "-1")
      Assert(*cur == 'd' || *cur == 's');  // %d number, %s string hash
      numItems++;
    } else {
      fmtLen++;
    }
  }

  if (numItems == 0) {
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
    if (*src == '%') {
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
  msg[fmtLen + itemsLen] = 0;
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
static void TrapFormat(CalcState *state)
{
  RequireArgs(state, 1);
  bool allocated;
  char *msg = FormatArgs(state, Pop(state), &allocated);
  if (allocated) OwnString(state, msg);
  Push(state, (i32)msg);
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
static void TrapDismissModal(CalcState *state)
{
  DismissModal();
}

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
static void TrapApplied(CalcState *state)
{
  RequireArgs(state, 1);
  u32 key = Pop(state);
  Push(state, IsMarked(state, key) ? 1 : 0);
}

static void TrapSetApplied(CalcState *state)
{
  RequireArgs(state, 1);
  SetMark(state, Pop(state));
}

/*
Typed roll context: read-only pieces of the current roll's context, each
parked by the roll's invocation and 0 when the current flow never set it
(design.md "Roll context"). Riders gate on them with one comparison.
*/
static void TrapCurSkill(CalcState *state)      { Push(state, state->ctx->curSkill); }
static void TrapCurSave(CalcState *state)       { Push(state, state->ctx->curSave); }
static void TrapCurAttack(CalcState *state)     { Push(state, state->ctx->curAttack); }
static void TrapCurDamageType(CalcState *state) { Push(state, state->ctx->curDamageType); }
static void TrapRollSource(CalcState *state)    { Push(state, state->ctx->rollSource); }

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
  Instance *inst = InstanceForEntity(CurrentEntity());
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
  Instance *inst = InstanceForEntity(CurrentEntity());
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
  Instance *inst = InstanceForEntity(CurrentEntity());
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
  Instance *inst = InstanceForEntity(CurrentEntity());
  if (inst) RemoveInstance(inst);
}

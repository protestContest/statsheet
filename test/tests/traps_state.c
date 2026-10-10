#include "harness.h"
#include "card.h"
#include "stats.h"
#include "instance.h"
#include "feature.h"
#include "effect.h"
#include "item.h"
#include "hooks.h"
#include <stdio.h>
#include <string.h>

/*
The traps for context and marks, stats, instance state and pools
(support/card authoring.md §H.1–H.4), each run directly as card code.
Frames come from ^WithContext: a list holding "Spell" makes a cast's frame.
*/

static Card *Need(u8 kind, char *name)
{
  Card *card = FindCard(kind, HashStr(name));
  if (!card) Fail(__FILE__, __LINE__, "no %c card %s", kind, name);
  return card;
}

// code run as the instance
static i32 EvalAs(Instance *inst, char *code)
{
  void *prev = SetCurrentEntity(inst);
  i32 v = EvalCode(code);
  SetCurrentEntity(prev);
  return v;
}

static Feature *Grant(char *name)
{
  GrantFeature(Need('F', name));
  return FeatureAt(NumFeatures() - 1);
}

// test/cards/list-state.txt: picks {"Acid" 3}, uses pool [2] long
static Feature *ListState(void)
{
  LoadTestCard("list-state");
  return Grant("List State");
}

static u32 ItemIndex(u32 id)
{
  for (u32 i = 0; i < NumItems(); i++) {
    if (ItemAt(i)->id == id) return i;
  }
  Fail(__FILE__, __LINE__, "no item %u", id);
  return 0;
}

/* §H.1 Context and marks */

TEST(context_reads_frames_innermost_first)
{
  CHECK_EQ(EvalCode("\"Nope\" ^Context"), 0);
  CHECK_EQ(EvalCode("{\"DC\" 15} [ \"DC\" ^Context ] ^WithContext"), 15);
  CHECK_EQ(EvalCode("{\"DC\" 15} [ {\"DC\" 12} [ \"DC\" ^Context ] ^WithContext ] ^WithContext"), 12);
  CHECK_EQ(EvalCode("{\"DC\" 15} [ {\"Kind\" \"Save\"} [ \"DC\" ^Context ] ^WithContext ] ^WithContext"), 15);
}

TEST(self_is_the_running_instance)
{
  Lenient(true);
  Feature *feat = Grant("Lucky");
  CHECK_EQ(EvalAs(feat, "^Self"), feat->id);
  CHECK_EQ(EvalCode("^Self"), 0);
}

// a mark lives on the innermost open frame and ends with it; outside
// one there's nothing to mark
TEST(setapplied_marks_innermost_frame)
{
  CHECK_EQ(EvalCode("{} [ \"m\" ^SetApplied \"m\" ^Applied ] ^WithContext"), 1);
  CHECK_EQ(EvalCode("{} [ {} [ \"m\" ^SetApplied ] ^WithContext \"m\" ^Applied ] ^WithContext"), 0);
  CHECK_EQ(EvalCode("\"m\" ^SetApplied \"m\" ^Applied"), 0);
}

TEST(applied_unset_reads_zero)
{
  CHECK_EQ(EvalCode("{} [ \"m\" ^Applied ] ^WithContext"), 0);
}

// §H.1: ^Applied looks through the enclosing rolls and casts too
TEST(applied_sees_enclosing_frames)
{
  CHECK_EQ(EvalCode("{} [ \"m\" ^SetApplied {} [ \"m\" ^Applied ] ^WithContext ] ^WithContext"), 1);
}

// the field lands on the innermost cast's frame, past a roll inside it
TEST(setcontext_writes_the_cast_frame)
{
  CHECK_EQ(EvalCode("{\"Spell\" \"Bless\"} [ 5 \"dist\" ^SetContext \"dist\" ^Context ] ^WithContext"), 5);
  CHECK_EQ(EvalCode("{\"Spell\" \"Bless\"} [ {\"Kind\" \"Damage\"} [ 5 \"dist\" ^SetContext ] ^WithContext"
      " \"dist\" ^Context ] ^WithContext"), 5);
  CHECK_EQ(EvalCode("5 \"dist\" ^SetContext \"dist\" ^Context"), 0);
}

static void SetFlowKey(void *arg)
{
  (void)arg;
  EvalCode("{\"Spell\" \"Bless\"} [ 3 \"CastLevel\" ^SetContext ] ^WithContext");
}

TEST(setcontext_refuses_flow_keys)
{
  char *msg = Isolated(SetFlowKey, 0);
  CHECK(msg && strstr(msg, "can't set a flow's key"));
}

// strict: a second prompt would fail the test
TEST(ask_asks_once_per_frame)
{
  Answer(1);  // Hearing
  CHECK_EQ(EvalCode("{} [ \"ReliesOn\" ^Ask : \"ReliesOn\" ^Ask = \\ \"Hearing\" = & ] ^WithContext"), 1);
  CHECK(Transcript("Does the check rely on"));
}

// an answer a caller already set anywhere up the chain isn't asked
TEST(ask_takes_a_known_answer)
{
  CHECK_EQ(EvalCode("{\"SaveCondition\" 0} [ {} [ \"SaveCondition\" ^Ask ] ^WithContext ] ^WithContext"), 0);
  CHECK_EQ((u32)EvalCode("{\"ReliesOn\" \"Sight\"} [ \"ReliesOn\" ^Ask ] ^WithContext"), HashStr("Sight"));
}

TEST(capturecontext_takes_cast_fields)
{
  char *cast = "{\"Spell\" \"Bless\" \"CastLevel\" 2 \"Ability\" \"WIS\" \"Source\" 7"
      " \"Kind\" \"Save\" \"DC\" 13 \"dist\" 4}";
  char code[300];
  snprintf(code, sizeof code, "%s [ ^CaptureContext # ] ^WithContext", cast);
  CHECK_EQ(EvalCode(code), 8);  // Spell, CastLevel, Ability, Source
  snprintf(code, sizeof code, "%s [ ^CaptureContext ] ^WithContext"
      " [ \"CastLevel\" ^Context \"Kind\" ^Context + \"dist\" ^Context + ] ^WithContext", cast);
  CHECK_EQ(EvalCode(code), 2);
  CHECK_EQ(EvalCode("{\"Spell\" \"Bless\" \"CastLevel\" 2} [ {\"Kind\" \"Damage\"} [ ^CaptureContext # ]"
      " ^WithContext ] ^WithContext"), 4);
  CHECK_EQ(EvalCode("^CaptureContext #"), 0);
}

// the frame holds while the quote runs, sharing the stack; 0 adds no fields
TEST(withcontext_pushes_a_frame)
{
  CHECK_EQ(EvalCode("{\"CastLevel\" 3} [ \"CastLevel\" ^Context ] ^WithContext \"CastLevel\" ^Context +"), 3);
  CHECK_EQ(EvalCode("5 0 [ 1 + ] ^WithContext"), 6);
  CHECK_EQ(EvalCode("{\"DC\" 15} [ 0 [ \"DC\" ^Context ] ^WithContext ] ^WithContext"), 15);
}

/* §H.2 Stats */

TEST(setstat_sets_an_input)
{
  Lenient(true);
  i32 ac = StatOf("AC");
  EvalCode("5 \"ACBonus\" ^SetStat");
  CHECK_EQ(StatOf("ACBonus"), 5);
  EvalCode("ACBonus 2 + \"ACBonus\" ^SetStat");
  CHECK_EQ(StatOf("ACBonus"), 7);
  CHECK_EQ(StatOf("AC"), ac + 7);
}

TEST(getstat_by_computed_name)
{
  Lenient(true);
  CHECK_EQ(EvalCode("\"Arcana\" ^GetStat"), StatOf("Arcana"));
  UpdateStat(GetStat("L3Slots"), 2);
  CHECK_EQ(EvalCode("{\"L1Slots\" \"L3Slots\"} 1 @ ^GetStat"), StatOf("L3Slots"));
  EvalCode("3 \"ACBonus\" ^SetStat");
  CHECK_EQ(EvalCode("\"AC\" ^GetStat"), StatOf("AC"));
}

TEST(applystats_adds_each_pair)
{
  Lenient(true);
  i32 prof = StatOf("MaxHPBonus"), speed = StatOf("Speed"), ability = StatOf("SpellAbility");
  EvalCode("{\"MaxHPBonus\" 1 \"SpeedBonus\" 10 \"SpellAbility\" \"INT\"} ^ApplyStats");
  CHECK_EQ(StatOf("MaxHPBonus"), prof + 1);
  CHECK_EQ(StatOf("Speed"), speed + 10);
  CHECK_EQ((u32)StatOf("SpellAbility"), (u32)ability + HashStr("INT"));
  EvalCode("{\"MaxHPBonus\" 1} ^ApplyStats");
  CHECK_EQ(StatOf("MaxHPBonus"), prof + 2);
}

TEST(revertstats_subtracts_each_pair)
{
  Lenient(true);
  i32 prof = StatOf("MaxHPBonus"), speed = StatOf("Speed"), ability = StatOf("SpellAbility");
  EvalCode("{\"MaxHPBonus\" 1 \"SpeedBonus\" 10 \"SpellAbility\" \"INT\"} ^ApplyStats");
  EvalCode("{\"MaxHPBonus\" 1 \"SpeedBonus\" 10 \"SpellAbility\" \"INT\"} ^RevertStats");
  CHECK_EQ(StatOf("MaxHPBonus"), prof);
  CHECK_EQ(StatOf("Speed"), speed);
  CHECK_EQ(StatOf("SpellAbility"), ability);
}

/* §H.3 Instance state */

// a plain slot's value, a list slot's elements, a pool's uses left
TEST(getstate_by_slot_type)
{
  Lenient(true);
  Feature *feat = ListState();
  CHECK_EQ(EvalAs(feat, "\"picks\" ^GetState #"), 2);
  CHECK_EQ((u32)EvalAs(feat, "\"picks\" ^GetState 0 @"), HashStr("Acid"));
  CHECK_EQ(EvalAs(feat, "\"uses\" ^GetState"), 2);
  EvalAs(feat, "1 \"uses\" ^Spend _");
  CHECK_EQ(EvalAs(feat, "\"uses\" ^GetState"), 1);
  LoadTestCard("use-twice");
  CHECK_EQ(EvalAs(Grant("Use Twice"), "\"uses\" ^GetState"), 0);
}

TEST(getstate_list_is_a_copy)
{
  Lenient(true);
  Feature *feat = ListState();
  CHECK_EQ((u32)EvalAs(feat, "\"picks\" ^GetState 0 9 ! \"picks\" ^GetState 0 @"), HashStr("Acid"));
}

TEST(setstate_plain_and_list)
{
  Lenient(true);
  LoadTestCard("use-twice");
  CHECK_EQ(EvalAs(Grant("Use Twice"), "5 \"uses\" ^SetState \"uses\" ^GetState"), 5);
  Feature *feat = ListState();
  // the slot keeps a copy: changing the list after doesn't reach it
  CHECK_EQ((u32)EvalAs(feat, "{\"Cold\" 4} : \"picks\" ^SetState 0 7 ! \"picks\" ^GetState 0 @"),
      HashStr("Cold"));
  CHECK_EQ(EvalAs(feat, "\"picks\" ^GetState #"), 2);
  CHECK_EQ(EvalAs(feat, "0 \"picks\" ^SetState \"picks\" ^GetState #"), 0);
}

TEST(variant_reads_self)
{
  Lenient(true);
  Effect *fire = AddEffect(HashStr("Resistance"), HashStr("Fire"), 0);
  Effect *any = AddEffect(HashStr("Resistance"), 0, 0);
  CHECK_EQ((u32)EvalAs(fire, "^Variant"), HashStr("Fire"));
  CHECK_EQ(EvalAs(any, "^Variant"), 0);
  CHECK_EQ(EvalCode("^Variant"), 0);
}

// re-variants in place; refused with an alert when the variant exists
TEST(setvariant_refuses_a_taken_variant)
{
  Lenient(true);
  Effect *fire = AddEffect(HashStr("Resistance"), HashStr("Fire"), 0);
  u32 id = fire->id;
  AddEffect(HashStr("Resistance"), HashStr("Cold"), 0);
  CHECK_EQ((u32)EvalAs(fire, "\"Acid\" ^SetVariant ^Variant"), HashStr("Acid"));
  CHECK_EQ(fire->id, id);
  CHECK_EQ((u32)EvalAs(fire, "\"Cold\" ^SetVariant ^Variant"), HashStr("Acid"));
  CHECK(Transcript("You already have"));
}

TEST(equipped_reads_the_item)
{
  Lenient(true);
  u32 id = AddItem(HashStr("Cloak of Protection"), 1, 0);
  CHECK_EQ(EvalAs(ItemAt(ItemIndex(id)), "^Equipped"), 0);
  SetItemEquipped(ItemIndex(id), true);
  CHECK_EQ(EvalAs(ItemAt(ItemIndex(id)), "^Equipped"), 1);
}

TEST(attuned_reads_the_item)
{
  Lenient(true);
  u32 id = AddItem(HashStr("Cloak of Protection"), 1, 0);
  SetItemEquipped(ItemIndex(id), true);
  CHECK_EQ(EvalAs(ItemAt(ItemIndex(id)), "^Attuned"), 0);
  SetItemAttuned(ItemIndex(id), true);
  CHECK_EQ(EvalAs(ItemAt(ItemIndex(id)), "^Attuned"), 1);
}

// Paralyzed goes with its dependents; the running code still finishes,
// and its marks still count
TEST(removeself_removes_self_and_children)
{
  Lenient(true);
  Effect *paralyzed = AddEffect(HashStr("Paralyzed"), 0, 0);
  CHECK_EQ(EffectCount(HashStr("Incapacitated")), 1);
  CHECK_EQ(EvalAs(paralyzed, "{} [ ^RemoveSelf \"m\" ^SetApplied \"m\" ^Applied 6 + ] ^WithContext"), 7);
  CHECK_EQ(EffectCount(HashStr("Paralyzed")), 0);
  CHECK_EQ(EffectCount(HashStr("Incapacitated")), 0);
}

TEST(useself_runs_a_features_use)
{
  Lenient(true);
  LoadTestCard("use-twice");
  Feature *feat = Grant("Use Twice");
  CHECK_EQ(EvalAs(feat, "^UseSelf _ \"uses\" ^GetState"), 1);
}

// an effect's Trigger: Prone's onuse stands you up
TEST(useself_runs_an_effects_trigger)
{
  Effect *prone = AddEffect(HashStr("Prone"), 0, 0);
  EvalAs(prone, "^UseSelf");
  CHECK_EQ(EffectCount(HashStr("Prone")), 0);
}

/* §H.4 Pools */

TEST(remaining_counts_uses_left)
{
  Lenient(true);
  Feature *feat = ListState();
  CHECK_EQ(EvalAs(feat, "\"uses\" ^Remaining"), 2);
  EvalAs(feat, "1 \"uses\" ^Spend _");
  CHECK_EQ(EvalAs(feat, "\"uses\" ^Remaining"), 1);
}

TEST(spend_refuses_when_short)
{
  Lenient(true);
  Feature *feat = ListState();
  CHECK_EQ(EvalAs(feat, "3 \"uses\" ^Spend"), 0);
  CHECK(Transcript("Not enough uses left"));
  CHECK_EQ(EvalAs(feat, "\"uses\" ^Remaining"), 2);
  CHECK_EQ(EvalAs(feat, "2 \"uses\" ^Spend"), 1);
  CHECK_EQ(EvalAs(feat, "\"uses\" ^Remaining"), 0);
  CHECK_EQ(EvalAs(feat, "1 \"uses\" ^Spend"), 0);
  CHECK(Transcript("No uses left"));
}

TEST(restore_caps_at_max)
{
  Lenient(true);
  Feature *feat = ListState();
  EvalAs(feat, "2 \"uses\" ^Spend _");
  CHECK_EQ(EvalAs(feat, "1 \"uses\" ^Restore \"uses\" ^Remaining"), 1);
  CHECK_EQ(EvalAs(feat, "5 \"uses\" ^Restore \"uses\" ^Remaining"), 2);
}

// ^Send: the card's message runs as it, with the args; 0 when the card isn't
// held or has no such message
TEST(send_runs_a_message)
{
  CHECK_EQ(EvalCode("\"Messenger\" \"has\" {} ^Send"), 0);  // not held
  LoadTestCard("messenger");
  Grant("Messenger");
  CHECK_EQ(EvalCode("\"Messenger\" \"add\" {3} ^Send"), 3);
  CHECK_EQ(EvalCode("\"Messenger\" \"add\" {4} ^Send"), 7);
  CHECK_EQ(EvalCode("\"Messenger\" \"has\" {} ^Send"), 7);
  CHECK_EQ(EvalCode("\"Messenger\" \"capped\" {} ^Send"), 5);  // a guard returns
  CHECK_EQ(EvalCode("\"Messenger\" \"nope\" {} ^Send"), 0);
}

// Human's long rest gains Heroic Inspiration by message; holding it already,
// nothing happens, quietly
TEST(human_gains_heroic_inspiration_by_message)
{
  Lenient(true);
  Grant("Heroic Inspiration");
  Grant("Human");
  CHECK_EQ(EvalCode("\"Heroic Inspiration\" \"has\" {} ^Send"), 0);
  FireHook("longrest.end");
  CHECK_EQ(EvalCode("\"Heroic Inspiration\" \"has\" {} ^Send"), 1);
  FireHook("longrest.end");
  CHECK_EQ(EvalCode("\"Heroic Inspiration\" \"has\" {} ^Send"), 1);
  CHECK(!Transcript("ally"));
}

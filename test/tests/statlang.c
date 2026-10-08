#include "harness.h"
#include "stats.h"

TEST(divide_by_zero_is_zero)
{
  CHECK_EQ(EvalCode("7 0 /"), 0);
  CHECK_EQ(EvalCode("7 0 %"), 0);
  CHECK_EQ(EvalCode("7 2 /"), 3);
}

TEST(brackets_in_strings_are_text)
{
  CHECK_EQ(EvalCode("[ \"]\" _ 5 ] ."), 5);
  CHECK_EQ(EvalCode("1 [ \"[\" _ 6 ] ? 0"), 6);
}

TEST(recursion_skips_strings)
{
  // counts 3 down to 0 with a "[" string inside the recursive quote
  CHECK_EQ(EvalCode("3 [ \"[x\" _ : 0 = [ ] ? 1 - $ ] ."), 0);
}

#include <string.h>

static void Run(void *code) { EvalCode(code); }

// a refusal: the code stops with this assert instead of running on
static void CheckRefused(char *code, char *message)
{
  char *msg = Isolated(Run, code);
  if (!msg || !strstr(msg, message)) {
    Fail(__FILE__, __LINE__, "%s: expected \"%s\", got %s", code, message,
        msg ? msg : "no failure");
  }
}

TEST(calling_a_non_quote_is_refused)
{
  CheckRefused("5 .", "not a quote");
  CheckRefused("1 5 ?", "not a quote");
}

TEST(unterminated_string_is_refused)
{
  CheckRefused("\"abc", "unterminated string");
}

TEST(ability_modifiers)
{
  // (score / 2) - 5, rounding down
  CHECK_EQ(EvalCode("8 2 / 5 -"), -1);
  CHECK_EQ(StatOf("ModINT"), StatOf("INT") / 2 - 5);
}

// changing a stat recalculates everything downstream, in order
TEST(stat_propagation)
{
  UpdateStat(GetStat("SpellAbility"), (i32)HashStr("INT"));
  i32 pb = StatOf("PB");
  i32 dc = StatOf("SpellSaveDC");
  i32 mod = StatOf("ModINT");
  UpdateStat(GetStat("INTBase"), StatOf("INTBase") + 4);
  CHECK_EQ(StatOf("ModINT"), mod + 2);
  CHECK_EQ(StatOf("SpellSaveDC"), dc + 2);
  UpdateStat(GetStat("Level"), StatOf("Level") + 4);
  CHECK_EQ(StatOf("PB"), (StatOf("Level") - 1) / 4 + 2);
  CHECK(StatOf("PB") >= pb);
  CHECK_EQ(StatOf("SpellSaveDC"), 8 + StatOf("ModINT") + StatOf("PB"));
}

// the aux stack carries a value into nested braces (Mirror Image's
// `( { { ) 6 0 } }`)
TEST(aux_stack_into_nested_lists)
{
  CHECK_EQ(EvalCode("3 ( { { ) 6 0 } } 0 @ 0 @"), 3);
  CHECK_EQ(EvalCode("3 ( { { ) 6 0 } } 0 @ #"), 3);
}

#include "harness.h"
#include "calc.h"
#include "sprite.h"
#include "views.h"
#include <stdio.h>
#include <string.h>

/*
The loop, math, UI and widget traps (guide §H.12–H.14). The UI traps run
against the harness's scripted dialogs; the widget traps run as a viewdef
through BuildWidgetRow (what a feature row is built from), and each test
checks the view the trap pushed and its binding, without drawing.
*/

/* §H.12 Loops and math */

TEST(min_the_smaller)
{
  CHECK_EQ(EvalCode("3 7 ^Min"), 3);
  CHECK_EQ(EvalCode("7 3 ^Min"), 3);
  CHECK_EQ(EvalCode("0 5 - 2 ^Min"), -5);
}

TEST(max_the_larger)
{
  CHECK_EQ(EvalCode("3 7 ^Max"), 7);
  CHECK_EQ(EvalCode("7 3 ^Max"), 7);
  CHECK_EQ(EvalCode("0 5 - 0 ^Max"), 0);  // clamp at 0
}

TEST(contains_numbers_and_strings)
{
  CHECK_EQ(EvalCode("2 {1 2 3} ^Contains"), 1);
  CHECK_EQ(EvalCode("4 {1 2 3} ^Contains"), 0);
  CHECK_EQ(EvalCode("\"WIS\" {\"INT\" \"WIS\"} ^Contains"), 1);
  CHECK_EQ(EvalCode("\"CHA\" {\"INT\" \"WIS\"} ^Contains"), 0);
  CHECK_EQ(EvalCode("0 {} ^Contains"), 0);
}

TEST(each_calls_once_per_element)
{
  CHECK_EQ(EvalCode("0 {1 2 3} [ + ] ^Each"), 6);
  CHECK_EQ(EvalCode("5 {} [ + ] ^Each"), 5);
  // what the quote pushes inside a list lands in the list
  CHECK_EQ(EvalCode("{ {1 2 3} [ 10 * ] ^Each } 2 @"), 30);
}

// a guard inside the quote ends only that iteration
TEST(each_guard_exits_one_iteration)
{
  CHECK_EQ(EvalCode("0 {1 2 3} [ : 2 = [ _ ] ? + ] ^Each"), 4);
}

// the quote may build lists (growing the list table) while ^Each walks one
TEST(each_survives_lists_built_by_the_quote)
{
  CHECK_EQ(EvalCode("0 {1 2 3} [ + 20 [ _ { 1 } _ ] ^Times ] ^Each"), 6);
}

TEST(times_pushes_each_index)
{
  CHECK_EQ(EvalCode("0 4 [ + ] ^Times"), 6);  // 0+1+2+3
  CHECK_EQ(EvalCode("{ 3 [ ] ^Times } #"), 3);
  CHECK_EQ(EvalCode("{ 3 [ ] ^Times } 2 @"), 2);
  CHECK_EQ(EvalCode("7 0 [ _ 99 ] ^Times"), 7);
  CHECK_EQ(EvalCode("0 4 [ : 1 = [ _ ] ? + ] ^Times"), 5);  // guard skips 1
}

TEST(filter_keeps_passing_elements_in_order)
{
  CHECK_EQ(EvalCode("{1 5 2 8} [ 3 > ] ^Filter #"), 2);
  CHECK_EQ(EvalCode("{1 5 2 8} [ 3 > ] ^Filter 0 @"), 5);
  CHECK_EQ(EvalCode("{1 5 2 8} [ 3 > ] ^Filter 1 @"), 8);
  CHECK_EQ(EvalCode("{1 2} [ _ 0 ] ^Filter #"), 0);
  CHECK_EQ(EvalCode("{} [ _ 1 ] ^Filter #"), 0);
  CHECK_EQ(EvalCode("{\"INT\" \"WIS\" \"CHA\"} [ \"WIS\" = 0 = ] ^Filter 1 @ \"CHA\" ="), 1);
}

/* §H.13 UI */

TEST(alert_fills_placeholders_in_push_order)
{
  CHECK_EQ(EvalCode("42 3 15 \"Up to %d creatures, DC %d\" ^Alert"), 42);  // args consumed
  CHECK(Transcript("alert: Up to 3 creatures, DC 15"));
  EvalCode("2 0 1 - \"Fire\" \"%+d and %+d %s\" ^Alert");
  CHECK(Transcript("alert: +2 and -1 Fire"));
  EvalCode("\"No placeholders\" ^Alert");
  CHECK(Transcript("alert: No placeholders"));
}

TEST(confirm_answers_one_or_zero)
{
  Answer(1);
  CHECK_EQ(EvalCode("5 \"Heal %d HP?\" \"Drink\" \"Keep\" ^Confirm"), 1);
  CHECK(Transcript("confirm: Heal 5 HP?"));
  Answer(0);
  CHECK_EQ(EvalCode("\"Sure?\" \"Yes\" \"No\" ^Confirm"), 0);
  Answer(1);
  CHECK_EQ(EvalCode("9 \"Sure?\" \"Yes\" \"No\" ^Confirm _"), 9);  // nothing else consumed
}

TEST(menu_returns_chosen_index)
{
  Answer(2);
  CHECK_EQ(EvalCode("\"Light\" {\"Bright\" \"Dim\" \"Dark\"} ^Menu"), 2);
  CHECK(Transcript("[Bright] [Dim] [Dark]"));
  Answer(-1);
  CHECK_EQ(EvalCode("0 {\"Bright\" \"Dim\"} ^Menu"), -1);
}

TEST(abilitybumps_returns_base_stat_pairs)
{
  Answer(2);  // STR
  Answer(0);  // DEX: left out of the pairs
  Answer(1);  // CON
  char *code = "{\"STR\" \"DEX\" \"CON\"} 3 2 20 0 ^AbilityBumps";
  char buf[200];
  snprintf(buf, sizeof buf, "%s #", code);
  CHECK_EQ(EvalCode(buf), 4);
  CHECK(Transcript("bumps: Ability Scores"));
  Answer(2); Answer(0); Answer(1);
  snprintf(buf, sizeof buf, "%s : 0 @ \"STRBase\" = \\ 1 @ 2 = &", code);
  CHECK_EQ(EvalCode(buf), 1);
  Answer(2); Answer(0); Answer(1);
  snprintf(buf, sizeof buf, "%s : 2 @ \"CONBase\" = \\ 3 @ 1 = &", code);
  CHECK_EQ(EvalCode(buf), 1);
}

TEST(abilitybumps_cancel_returns_current)
{
  Answer(-1);
  CHECK_EQ(EvalCode("{\"STR\" \"DEX\"} 2 1 20 {\"DEXBase\" 1} ^AbilityBumps 0 @ \"DEXBase\" ="), 1);
  Answer(-1);
  CHECK_EQ(EvalCode("{\"STR\" \"DEX\"} 2 1 20 0 ^AbilityBumps"), 0);
}

TEST(asknumber_returns_the_number)
{
  Answer(4);
  CHECK_EQ(EvalCode("\"How many dice?\" 1 6 ^AskNumber"), 4);
  CHECK(Transcript("number: How many dice?"));
  Lenient(true);  // the prompt starts at min
  CHECK_EQ(EvalCode("\"How many dice?\" 2 6 ^AskNumber"), 2);
}

TEST(format_builds_a_string)
{
  CHECK_EQ(EvalCode("3 \"PB %d\" ^Format \"PB 3\" ="), 1);
  CHECK_EQ(EvalCode("2 \"%+d\" ^Format \"+2\" ="), 1);
  CHECK_EQ(EvalCode("0 2 - \"%+d\" ^Format \"-2\" ="), 1);
  CHECK_EQ(EvalCode("\"Fire\" \"%s damage\" ^Format \"Fire damage\" ="), 1);
  CHECK_EQ(EvalCode("\"plain\" ^Format \"plain\" ="), 1);
  CHECK_EQ(EvalCode("7 1 \"%d\" ^Format _"), 7);  // consumes only its args
  // usable anywhere a string is
  EvalCode("5 \"x%d\" ^Format \"got %s\" ^Alert");
  CHECK(Transcript("alert: got x5"));
}

/* §H.14 Widgets: each trap pushes one view; the row collects them */

static HStack *Row(char *viewDef)
{
  return BuildWidgetRow(nil, viewDef);
}

// the row's one widget, after the spacer that right-aligns it
static View *Only(HStack *row)
{
  CHECK_EQ(VecCount(row->children), 2);
  return row->children[1];
}

// the same kind of widget: views of one kind share a draw function
static bool SameKind(View *a, View *b) { return a->draw == b->draw; }

TEST(label_shows_its_text)
{
  LabelView *l = (LabelView*)Only(Row("\"Ward\" ^Label"));
  CHECK(strcmp(l->text, "Ward") == 0);
  CHECK(SameKind((View*)l, (View*)NewLabelView("x")));
  l = (LabelView*)Only(Row("0 ^Label"));  // an unset hash: an empty label
  CHECK(strcmp(l->text, "") == 0);
  l = (LabelView*)Only(Row("4 \"Range %d\" ^Format ^Label"));
  CHECK(strcmp(l->text, "Range 4") == 0);
}

TEST(spacing_absorbs_leftover_width)
{
  View *s = Only(Row("^Spacing"));
  CHECK_EQ(s->layoutPriority, -1);
  Point p = {0, 40};
  CHECK_EQ(LayoutView(s, p).h, 40);
}

TEST(value_binds_a_quote)
{
  View *v = Only(Row("[ 2 3 + ] ^Value"));
  CHECK(SameKind(v, (View*)NewValueView(0)));
  CHECK_EQ(EvalQuote(((ValueView*)v)->binding), 5);
}

TEST(check_binds_a_quote)
{
  u8 dummy[] = "[ 0 ]";
  View *v = Only(Row("[ 1 ] ^Check"));
  CHECK(SameKind(v, (View*)NewCheckboxView(dummy)));
  CHECK_EQ(EvalQuote(((CheckboxView*)v)->binding), 1);
}

TEST(charges_binds_total_and_used)
{
  ChargesView *c = (ChargesView*)Only(Row("[ 3 1 ] ^Charges"));
  CHECK(c->binding && !c->pool);
  i32 total, used;
  EvalQuote2(c->binding, &total, &used);
  CHECK_EQ(total, 3);
  CHECK_EQ(used, 1);
}

TEST(spent_binds_value_and_used)
{
  View *v = Only(Row("[ 17 1 ] ^Spent"));
  u8 dummy[] = "[ 0 0 ]";
  CHECK(SameKind(v, (View*)NewSpentView(dummy)));
  i32 value, used;
  EvalQuote2(((SpentView*)v)->binding, &value, &used);
  CHECK_EQ(value, 17);
  CHECK_EQ(used, 1);
}

TEST(fraction_binds_total_and_used)
{
  View *v = Only(Row("[ 15 3 ] ^Fraction"));
  i32 total, used;
  EvalQuote2(((FractionView*)v)->binding, &total, &used);
  CHECK_EQ(total, 15);
  CHECK_EQ(used, 3);
  // sized for the widest it gets, "15/15"
  CHECK_EQ(v->bounds.right - v->bounds.left, (i32)TextWidth("15/15") + 8);
}

// the labels outlive the build context that held their list
TEST(options_keeps_labels_and_binding)
{
  OptionsView *o = (OptionsView*)Only(Row("{\"Off\" \"Blindsight\"} [ 1 ] ^Options"));
  CHECK_EQ(VecCount(o->labels), 2);
  CHECK_EQ(o->labels[0], HashStr("Off"));
  CHECK_EQ(o->labels[1], HashStr("Blindsight"));
  CHECK_EQ(EvalQuote(o->binding), 1);
}

// the number counts from the sheet's first tile
TEST(tile_from_the_sprite_sheet)
{
  TileView *t = (TileView*)Only(Row("3 ^Tile"));
  CHECK_EQ(t->tile, SHEET_TILE_BASE + 3);
  CHECK_EQ(t->asView.bounds.right - t->asView.bounds.left, 8);
  CHECK_EQ(t->asView.bounds.bottom - t->asView.bounds.top, 8);
  CHECK_EQ(((TileView*)Only(Row("0 ^Tile")))->tile, SHEET_TILE_BASE);
}

// a row's widgets come in push order, after the label and a gap
TEST(widgets_row_in_push_order)
{
  HStack *row = BuildWidgetRow("Luck", "\"a\" ^Label ^Spacing [ 1 ] ^Check 2 ^Tile");
  CHECK_EQ(VecCount(row->children), 6);
  CHECK(strcmp(((LabelView*)row->children[0])->text, "Luck") == 0);
  CHECK_EQ(row->children[1]->layoutPriority, -1);
  CHECK(strcmp(((LabelView*)row->children[2])->text, "a") == 0);
  CHECK_EQ(row->children[3]->layoutPriority, -1);
  CHECK_EQ(EvalQuote(((CheckboxView*)row->children[4])->binding), 1);
  CHECK_EQ(((TileView*)row->children[5])->tile, SHEET_TILE_BASE + 2);
}

// a {label enabled} pair in ^Menu shows dimmed and can't be picked; the
// index still counts it. ^Choose's {value label 0} can't be toggled
TEST(menu_and_choose_dim_entries)
{
  Answer(1);  // the dimmed Druid
  CHECK_EQ(EvalCode("0 {\"Cleric\" {\"Druid\" 0} \"Wizard\"} ^Menu"), -1);
  CHECK(Transcript("[Cleric] [Druid] [Wizard]"));
  Answer(2);
  CHECK_EQ(EvalCode("0 {\"Cleric\" {\"Druid\" 0} {\"Wizard\" 1}} ^Menu"), 2);
  Answer(3);  // both bits: Arcana's is refused
  CHECK_EQ(EvalCode("\"Skills\" { {\"Arcana\" \"Arcana\" 0} {\"History\" \"History\"} } 2 0 ^Choose #"), 1);
}

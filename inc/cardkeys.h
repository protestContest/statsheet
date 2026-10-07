#pragma once

/*
The card format's closed vocabularies ("card format.md", "Encoding the source
keys"): every attribute key and hook name has a fixed number, and a packed
card stores the number in one byte. Shared by the packer (tools/rmake), the
loader (src/card.c) and external tools, which read the lines below:

  ATTR(number, "key", TYPE)
  HOOK(number, "name")

Types: CODE (statlang), STRING (a string value), INT (a number), FLAGS (a
per-kind word list folded to a bitmask), POLICY (`unique` 0 or `many` 1),
LIST (a braced list of integers and strings), TEXT (text the engine
parses), and SHAPE (an integer when it looks like one, else a string).

Numbers 200 and up are today's keys and hooks that later stages replace
("plan.md"); they go when no card uses them. Numbers may change until the
migration ends (plan stage 13); after that the lists are append-only.
*/

#define CARD_ATTRS(ATTR) \
  ATTR(1, "onadd", CODE) \
  ATTR(2, "onremove", CODE) \
  ATTR(3, "onequip", CODE) \
  ATTR(4, "onunequip", CODE) \
  ATTR(5, "onattune", CODE) \
  ATTR(6, "onunattune", CODE) \
  ATTR(7, "onuse", CODE) \
  ATTR(8, "onedit", CODE) \
  ATTR(9, "viewdef", CODE) \
  ATTR(10, "prereq", CODE) \
  ATTR(11, "category", STRING) \
  ATTR(12, "policy", POLICY) \
  ATTR(13, "variants", LIST) \
  ATTR(14, "class", STRING) \
  ATTR(15, "subclass", STRING) \
  ATTR(16, "level", INT) \
  ATTR(17, "pinned", INT) \
  ATTR(18, "abilities", CODE) \
  ATTR(19, "school", STRING) \
  ATTR(20, "time", STRING) \
  ATTR(21, "range", STRING) \
  ATTR(22, "duration", STRING) \
  ATTR(23, "material", STRING) \
  ATTR(24, "flags", FLAGS) \
  ATTR(25, "price", INT) \
  ATTR(26, "bonus", INT) \
  ATTR(27, "contains", TEXT) \
  ATTR(31, "variant", STRING) \
  ATTR(200, "featoffers", CODE) \
  ATTR(201, "onunconcentrate", CODE) \
  ATTR(202, "onlevelup", CODE) \
  ATTR(203, "onshortrest", CODE) \
  ATTR(204, "onlongrest", CODE) \
  ATTR(205, "type", STRING) \
  ATTR(206, "gold", INT) \
  ATTR(207, "viewpriority", INT) \
  ATTR(209, "universal", INT) \
  ATTR(210, "repeatlevels", SHAPE) \
  ATTR(211, "background", STRING) \
  ATTR(212, "species", STRING)

#define CARD_HOOKS(HOOK) \
  HOOK(1, "roll.before") \
  HOOK(2, "roll.after") \
  HOOK(3, "roll.actions") \
  HOOK(4, "cast.before") \
  HOOK(5, "cast.after") \
  HOOK(6, "cast.methods") \
  HOOK(7, "damage.before") \
  HOOK(8, "damage.absorb") \
  HOOK(9, "damage.zero") \
  HOOK(10, "damage.after") \
  HOOK(11, "heal.before") \
  HOOK(12, "heal.after") \
  HOOK(13, "effect.before") \
  HOOK(14, "effect.after") \
  HOOK(15, "equip.before") \
  HOOK(16, "equip.after") \
  HOOK(17, "turn.start") \
  HOOK(18, "turn.end") \
  HOOK(19, "turn.rows") \
  HOOK(20, "combat.start") \
  HOOK(21, "combat.end") \
  HOOK(22, "attack.list") \
  HOOK(23, "action.list") \
  HOOK(24, "bonusaction.list") \
  HOOK(25, "reaction.list") \
  HOOK(26, "shortrest.start") \
  HOOK(27, "shortrest.end") \
  HOOK(28, "shortrest.rows") \
  HOOK(29, "longrest.start") \
  HOOK(30, "longrest.end") \
  HOOK(31, "longrest.rows") \
  HOOK(32, "levelup.before") \
  HOOK(33, "levelup.after") \
  HOOK(34, "setup") \
  HOOK(35, "spells.prepared") \
  HOOK(200, "preroll") \
  HOOK(201, "postroll") \
  HOOK(202, "listattacks") \
  HOOK(203, "castoffers") \
  HOOK(204, "spellcast") \
  HOOK(205, "damage") \
  HOOK(206, "predamage") \
  HOOK(208, "preparedspells") \
  HOOK(209, "levelupactions") \
  HOOK(210, "editactions") \
  HOOK(211, "shortrestactions") \
  HOOK(212, "longrestactions")

// attribute and slot value types (the record's type byte)
enum {
  VALUE_INT = 0,
  VALUE_STRING = 1,
  VALUE_CODE = 2,
  VALUE_LIST = 3,
  VALUE_POOL = 4,
  VALUE_TEXT = 5,
};

// symbol table entry kinds ("card format.md", "The symbol table")
enum {
  SYMBOL_TRAP = 1,
  SYMBOL_STAT = 2,
  SYMBOL_STRING = 3,
};

// packed-code references: '\'' then two characters of this alphabet
#define REF_ALPHABET "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
#define REF_MAX 4096

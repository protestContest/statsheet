# Card Authoring

Everything you need to write the mechanical part of a card: given a card's title and
its rules text (D&D 2024 Player's Handbook), produce the attributes and code that make
the app implement it, assist with it, or at least track it.

Part I explains how to think about a card. Part II is the complete reference: every
key, hook, trap, context field and data structure, with exact formats. Part III is
worked patterns.

The game model is described in support/model.md.

---

# Part I. How to author a card

## 1. What a card must achieve

The app is a D&D 5e (2024) character sheet for one character, of any class, on a Game
Boy Advance. The player uses it instead of a paper sheet and runs game interactions
(rolls, attacks, casting, damage, rests) through it.

- **Automate and remind.** Make the right thing happen automatically when the app has
  the information; otherwise remind the player at the moment it matters.
- **Everything is editable, and the player judges.** Never force an outcome. Suggest
  verdicts, confirm table calls, let the player override.

Each card reaches the highest **tier** its rules text allows:

| Tier | Meaning | Example |
|---|---|---|
| **Automate** | the app performs the mechanic | Bless adds 1d4 to your attack rolls and saves |
| **Assist** | the app computes, rolls or prompts; the table decides | Fireball shows your save DC and rolls 8d6 Fire |
| **Track** | the app leaves a visible row or reminder | Arcane Lock leaves a "Spell (Arcane Lock)" row |

**Every card reaches at least Track.** Anything lasting must leave a row, including a
buff you cast on an ally (it gets a generic "Spell (Name)" row). An instantaneous
spell with nothing to remember meets Track by itself.

### What the app does not model

Leave these as prose, a reminder, or the table's call:

- **Other creatures:** enemies, allies, summons, familiars. For effects on others, the
  app shows your DC, rolls your attack and damage, and reminds. A rider on a creature
  you marked (Hex, Hunter's Mark) is an offer on your rolls, which the player picks
  when the roll is against it.
- **Time and durations:** rows last until removed (by hand, a rest, a turn event, or
  Concentration ending). See the expiry idioms (§K.2).
- **Positioning, movement, range, line of sight, area of effect.**
- **Free text** (a Contingency's trigger, a Glyph's location).
- **Class-gated item rules** (attunement "by a cleric", an item property keyed to a
  class feature).
- **Ammunition, weight, carrying capacity, crafting, alignment.**

## 2. The authoring process

1. **List every mechanical sentence** in the rules text.
2. **Pick a tier for each:** automate if the app has the event and the information;
   otherwise assist (DC, roll) or remind (`^Alert`/`^Confirm` at the right moment);
   otherwise track (a row).
3. **Pick the hook** (Part II §G) by *when* the rule applies, and gate it on context
   (§F).
4. **Mandatory → automatic; optional ("you can") → an offer.** Optional but always
   beneficial (Elemental Adept's 1s → 2s) → automatic. Mandatory but only the table
   knows if it applies (a Map "if accurate", Frightened "while the source is in
   sight") → an offer when it's broad, a `^Confirm` when it's narrow.
5. **Use deltas and counters for stats;** reverse everything in `onremove`.
6. **Use pools for limited uses, `setup` rows for picks.** Never put a menu in `onadd`.
7. **Check every stack contract on every path,** including every guard.
8. **Use the shared effect cards** (§J) instead of inventing duplicates. You may add
   companion cards in the same file when a spell, item or feature needs its own
   effect; give each a unique name.

---

# Part II. Reference

## A. The card file

```
=S Fireball
level: 3
school: Evocation
time: Action
range: 150 ft
duration: Inst
flags: VS
material: a tiny ball of bat guano and sulfur
classes: Sorcerer Wizard
onuse: ( SpellSaveDC "DEX save DC %d; half damage on a success" ^Alert
  ) 5 + 6 0 "Fire" ^DamageRoll _

A bright streak flashes from you to a point you choose within range…
```

| Rule | |
|---|---|
| **Header** | `=K Name`. K is `S` spell, `F` feature, `E` effect, `I` item. **Identity is (kind, name),** unique across the whole ROM |
| **Attributes** | `key: value` lines right after the header. A value continues on following lines that start with at least one space |
| **Hook scope** | `key, scope: value` (§G.1) |
| **Description** | after the attribute block, a **blank line**, then the rules text up to the next `=` header. Description lines may look like `Key: value` ("Ability: Dexterity"); the blank line is what separates them |
| **Companions** | a file may hold several cards; each starts with its own header |

## B. Statlang

Every value is a 32-bit integer: a number, a string's hash, a quote's address, a list
id, or an instance id. **String hashes can be negative:** test "is set" with
`0 = 0 =`, never `0 >`.

### B.1 Elements

| Element | Meaning |
|---|---|
| `12` | push a non-negative number (negatives: `0 5 -`) |
| `Name` | push a **stat**'s value (§I). An unknown name is an error |
| `"text"` | push the string's hash. Strings compare with `=` |
| `^Trap` | call a host verb (§H) |
| `[ … ]` | push a **quote** (code address) without running it |
| `{ … }` | evaluate the items, push a **list** id |

### B.2 Ops

Top of stack is on the right; `a b -- c` pops b, then a, and pushes c.

| Op | Effect | Op | Effect |
|---|---|---|---|
| `+` `-` `*` `/` `%` | `a b -- a∘b` (integer division) | `:` | `a -- a a` |
| `&` `\|` `~` | bitwise and, or, not | `_` | `a --` |
| `=` `<` `>` | `a b -- 0/1` | `\` | `a b -- b a` |
| `?` | `cond quote --` guard | `;` | `a b c -- b c a` |
| `.` | `quote --` call | `(` `)` | move top to / from the aux stack |
| `#` | `list -- length` | `$` | restart the enclosing quote (loop) |
| `@` | `list i -- value` | `!` | `list i value --` (an existing element) |

There is no "not" op: use `0 =`.

### B.3 Guards and control flow

`cond [ … ] ?` runs the quote if cond is nonzero; when the quote ends, it **abandons
the rest of the current call**: at the top level, the rest of the attribute; inside a
called quote, the rest of that quote.

```
"Kind" ^Context "Save" = [ 1 4 0 0 ^AddDice ] ?
```
adds 1d4 only on saves.

- **If-else:** a guard that returns early, then the else code after it.
- **Mid-expression:** wrap the guard in a quote and call it, so it only exits that
  quote: `[ : 0 < [ _ 0 ] ? ] .  5 +` (clamp at 0, then add 5).
- **Leave exactly the contract's outputs on every path,** including inside each guard
  (the guard's quote abandons, so it must leave the final outputs itself).
- **Loops:** prefer `^Each` and `^Times` (§H.12). `$` restarts the *innermost*
  enclosing quote, which inside a guard's quote is the guard's quote.
- **The aux stack** holds values across a computation: `(` parks, `)` retrieves.
  Every code path must leave the aux stack as it found it.

### B.4 Idioms

| Need | Code |
|---|---|
| max(a, b), min(a, b) (`a b -- m`) | `^Max`, `^Min` (§H.12) |
| clamp at 0 (`a -- a'`) | `0 ^Max` |
| is a hash set? (`h -- 0/1`) | `0 = 0 =` |
| value by index from a list (`i -- v`) | `{ … } \ @` |
| `^Choose` options from values labelled by their own name (`list -- options`) | `( { ) [ ( { ) : } ] ^Each }`: the aux stack carries a value past `{`, so it lands inside the list |
| keep the list items that pass a test | `{"INT" "WIS" "CHA"} [ ^GetStat 12 > ] ^Filter` |
| a list built conditionally | `{ [ Level 4 < [ "INT" ] ? ] . "WIS" }`: a list collects whatever the code between its braces pushes, so a called guard adds an item or nothing |
| a stat by computed name | `"L3Slots" ^GetStat` |
| a cast level with a fallback for hand-added effects | `"CastLevel" ^Context [ : 0 = [ _ 3 ] ? ] .` (3 = the spell's base level) |

### B.5 Text

- `^Alert`, `^Confirm` and `^Format` take a format string with `%d` (a number), `%+d`
  (a signed number, "+3") and `%s` (a string hash). **Arguments fill placeholders in push order:** the first value
  pushed fills the first placeholder.
  ```
  PB SpellSaveDC "Up to %d creatures, DC %d" ^Alert
  ```
  shows "Up to 3 creatures, DC 15".
- Any string you write becomes displayable automatically.

## C. Attribute keys

### C.1 All cards

| Key | Value | Meaning |
|---|---|---|
| `category` | word(s) | grouping in pickers and the detail header. Items: `Weapons`, `Armor`, `Adventuring Gear`, `Tools`, `Consumable`, `Containers`, `Magical`. Features: `Class`, `Background`, `Species` (these drive the creation pickers); a class's features, the class's name (`Wizard`); `Origin Feats`, `General Feats`, `Epic Boons`. Effects: `Conditions`, `Combat` (cover, Dodging, Hidden, Concentration), `Senses` (Darkvision, Blindsight, Tremorsense, Truesight), `Spell Effects`, `Feature Effects`, `Item Effects` (what a spell, feature or item puts on the character; these are companions of that card), `Other`. Spells: none |
| `policy` | `unique` / `many` | what happens when the card is added while an instance exists; for items, stacking (§D.2) |
| `variants` | list of strings | the variants a picker offers: `{"Drow" "High Elf" "Wood Elf"}`. Code may add any variant |
| `variant` | string | a preselected variant, one of the card's `variants`: the instance takes it when this card itself is assigned, with no picker. A tag the DM hands out as "Resistance (Fire)" is the Resistance card with `variant: Fire` |
| `viewdef` | code `-- views…` | the instance's widget row (§H.14). Most cards need none |
| `state` | `{ name: type, … }` | private slots (§D.1) |

### C.2 Code attributes (all kinds)

| Key | Runs | Contract |
|---|---|---|
| `onadd` | the instance is created | `--` |
| `onremove` | the instance is removed. **Its last word:** nothing else of the card runs afterward | `--` |
| `onuse` | the card's verb (Use) | feature, effect: `--`. Item: `-- consumed` (1 = one unit used up: a stack loses one, a single item is removed). Spell: `level --`, the cast resolving at its effective level; a spell with no `onuse` still casts and pays (the description is the reminder). `onuse` takes no scope: an item that needs holding checks `^Equipped` itself |
| `onedit` | the player corrects the card (Edit) | `--` |
| `onequip` / `onunequip` | an item is equipped / unequipped | `--` |
| `onattune` / `onunattune` | the attuned window opens / closes (§G.1) | `--` |
| `prereq` | feats: may the character take it? (pickers dim feats that fail) | `-- 0/1` |

- `onuse` gives the card a **Use** entry: on a feature's row, an effect's row menu
  (labelled **Trigger**), an item's menu, and for a spell it is the cast. An effect's Use is the place
  for anything the player triggers later: recurring damage on other creatures' turns,
  "detonate", "roll the save".
- `onedit` gives an **Edit** entry. Pools and `setup` rows appear in Edit
  automatically.
- Inside `onunequip` / `onunattune`, `^Equipped` / `^Attuned` already read 0.

### C.3 Spells

| Key | Value |
|---|---|
| `level` | 0–9 (0 = cantrip) |
| `school` | `Abjuration` `Conjuration` `Divination` `Enchantment` `Evocation` `Illusion` `Necromancy` `Transmutation` |
| `time` | `Action`, `Bonus Action`, `Reaction`, or a duration: `1 min`, `10 min`, `1 hr`, `8 hr`, `12 hr`, `24 hr` |
| `classes` | class names: `Cleric Wizard` (the class spell lists it's on) |
| `range` | `Self`, `Touch`, `Sight`, `Unlimited`, `Special`, or a distance: `30 ft`, `1 mile` |
| `duration` | `Inst`, `1 round`, `6 rounds`, `1 min`, `10 min`, `1 hr`, `2 hr`, `8 hr`, `24 hr`, `7 days`, `10 days`, `30 days`, `Until dispelled`, `Until dispelled or triggered`, `Special` |
| `flags` | letters: `V` verbal, `S` somatic, `C` concentration, `R` ritual, `E` leaves the generic Spell row. `M` (material) isn't written: the packer sets it from `material` |
| `material` | the material component, as text, costly or not: `material: a bit of fleece`, `material: a diamond worth 300+ GP, which the spell consumes`. It sets the `M` flag. A component priced in GP makes casting confirm "Requires …" first; the rest only show on the card |

- **`time`** puts the spell in the turn's Action, Bonus Action or React lists
  automatically.
- **`E`:** at resolve, the engine adds the generic `Spell` row with the spell as its
  variant ("Spell (Arcane Lock)"). Set it for a lasting spell with no effect card of
  its own. A spell **with** its own effect card adds it in `onuse`
  (`_ 0 "Shield" ^AddDependent`) and doesn't set E; the effect's name is free.
- **Concentration:** everything a concentration spell adds belongs to its
  Concentration instance (its Source). Ending the Concentration removes it all, and
  removing any of it by hand ends the Concentration.

### C.4 Features

| Key | Value |
|---|---|
| `levels` | the levels it's granted at: one number (`levels: 2`), or a list for a choice that recurs (`levels: 4 8 12 16`). Granting it gives one instance per listed level the character has reached, each recording that level, so a list card is `policy: many`. Whether the character has it at all is up to the card that grants it (§H.6 `^GrantFeature`). Without `levels`, a feature is granted once, at its parent's level (a feat on the level-8 Feat row is a level-8 feature) |
| `pinned` | `1`: pinned to the top of the Features page by default (features used outright) |
| `abilities` | class cards: the standard-array seed `{STR DEX CON INT WIS CHA}` |
| `prereq` | §C.2 |

Species and backgrounds are features (`category: Species` / `Background`). Their
traits are code on that card, or features/effects it grants.

### C.5 Items

| Key | Value |
|---|---|
| `flags` | words: `wearable` (armor, shields, clothing, jewelry: must be equipped to work), `holdable` (used while held: wands, staffs, holy symbols), `attunable`, `container`. Stacking is `policy: many` (§D.2); a `container` is never `many` |
| `time` | `Action` (default), `Bonus Action`, `Reaction`: which turn list shows the item's Use, and what it spends |
| `price` | whole Gold, or a list matching `variants` (`price: 2 30 35`) when the variants cost different amounts (a plain copy costs the first listed price); leave it out for an item that isn't sold (Goodberry). Under 1 GP: round to the nearest GP, minimum 1. Magic items: the 2024 rarity price (common 100, uncommon 400, rare 4000, very rare 40000, legendary 200000; consumables half) |
| `contains` | `{ "Name" n "Name" … }`: a container's starting contents, or a pack's items (added in its place, the rest going into the first container it lists). A count after a name is its quantity (default 1): `"Oil" 2`. `"Gold" n` adds Gold. Names must be existing item card names |
| `weapon` | §E.6 |
| `armor` | §E.7 |
| `tool` | §E.8 |

- **Weapons** need no flags: every carried weapon appears in the attack list.
- **`container`:** other items can be put inside (Put item in / Take out).

## D. State, policy, variants

### D.1 State slot types

`state: { name: <type>, … }`. Only your card reads or writes its slots (`^GetState`,
`^SetState`). Slot names are case-sensitive identifiers.

| Type | Syntax | Holds | `^GetState` returns |
|---|---|---|---|
| plain | `ward: 0` (an initial number, `"string"` or list `{}`) | one integer or a list | the value |
| pool | `luck: pool [max] reset [regain]` | uses spent | remaining (max less spent) |

- **pool:** `max` is a quote evaluated live (`[PB]`, `[1]`, `[ModCHA 1 ^Max]`). The
  slot stores the uses spent, so what remains follows the max: when the max grows (a
  use unlocked at level 3, PB rising), the new uses are there at once; when it shrinks,
  so do they. A new instance's pools fill after its `onadd`,
  so a max can read state `onadd` set (a cast's `SpellMod` copied in). `regain` runs as
  the instance, at the rest.
  `reset` is `turn` (refilled at each `turn.start` and `combat.end`), `short`
  (refilled by short and long rests), `long`, or `never`. `regain` (optional) is a
  quote returning how many come back (default all): `[6 ^Rand 1 +]`. "Recharges at
  dawn" means `long`. Verbs: §H.4.
- **A plain slot can hold a list:** a stored spell `{spell level}`, a captured cast
  (§F.3), picks.
- **Picks** (skills, tools, ability scores, damage types) live in a plain slot as a
  list, made by a `setup` row (§G.9) with `^Choose` or `^AbilityBumps` (§H.13). Stat
  changes from picks are applied with `^ApplyStats` and undone with `^RevertStats`
  (§H.2). Pattern: §III, "Picks".
- **Plain state the player may need to fix needs an `onedit`** (scratch values set and
  cleared within one hook don't).

### D.2 Policy

| Policy | Keyed by | Behavior | Use for |
|---|---|---|---|
| `unique` (default) | name | one instance; adding again ends the old one (`onremove`, dependents) and adds the new one, any variant | features, singleton effects, Concentration, Cover, Contingency, recast buffs (Aid, Armor of Agathys) |
| `many` | — | every add is a new instance | anything several sources can impose: **conditions**, Bless, Resistance and senses, Exhaustion (one per level), Glyph of Warding, repeatable feats |

**Items:** policy is about stacking. A `unique` item (the default) gets its own row
each time it's added; a `many` item stacks into one row with a count (ammunition,
torches, potions) and can't declare `state`. A stack is one name and variant: Arrows and
Bolts stack apart.

**Only one instance of a (name, variant) group reacts.** Among several instances of
the same effect (two Bless casters, Incapacitated from Paralyzed and from Stunned), the
oldest one's hooks fire; the rest are inert until it goes (a feature's level is part
of its group, so each level of a `levels` card reacts). The reacting instance is
picked once per firing, so when it removes itself (Exhaustion's `longrest.end`), the
next doesn't also fire in that sweep. Only instances whose scope is open count (the
oldest *equipped* Shield). Lifecycle code
(`onadd`/`onremove`) still runs per instance, so stat changes on `many` effects must
use counters. The Effects page stacks the group into one row with a count
("Exhaustion ×3"); `name ^HasEffect` returns the count.

### D.3 Variants

A variant is a string naming which version an instance is: `Resistance (Fire)`,
`Elf (Wood Elf)`, `Feat (Level 4)`. Variant 0 means none (on Resistance, Immunity and
Vulnerability, all damage). Read it with `^Variant`;
pick it in a `setup` row with `^SetVariant`; add a variant with
`"Fire" "Resistance" ^AddEffect`. It is the main way to pass one value from the code
that adds an effect to the effect (a cast-time choice; more values go through the cast's
context, §F.3):

```
onuse: _ {"Enlarge" "Reduce"} ^Menu : 0 < [ _ ] ?
  {"Enlarge" "Reduce"} \ @ "Enlarge/Reduce" ^AddDependent
```

## E. Data structures

### E.1 Lists

`{ a b c }` is a list. Lists can nest. Read with `@`, length with `#`. Lists are
temporary; `^SetState` stores a copy of a list's values.

### E.2 Offers

Every list hook (§G) returns a **list of offers**, possibly `{}`, except `turn.rows`
and `spells.prepared`, whose shapes are in their rows:

```
{ label action detail enabled }
```

| Field | Value |
|---|---|
| `label` | button or menu text: a string (a literal or a `^Format` result). **Same-label offers collapse** to one, so give companion offers labels distinct from their spell ("Witch Bolt: arc", not "Witch Bolt") |
| `action` | a quote run when picked; its contract depends on the hook (§G). In `attack.list` it may instead be an attack record (§E.5) |
| `detail` | dim right-column text (a string), or 0 |
| `enabled` | optional, default 1; 0 shows the offer dimmed and unselectable |

### E.3 Checklist rows

`setup`, `shortrest.rows` and `longrest.rows` return rows: an offer with
a fifth field, the **slots** the row remembers its answer in:

```
{ label action detail enabled {"slot" …} }
```

- The action's contract is `-- done` (1 completed, 0 cancelled). It writes its slots
  with `^SetState`.
- **A row is checked when all its slots are set** (nonzero, or a non-empty list). A row with `{}` slots is checked
  once its action returns 1.
- `detail` may be a quote `-- text` producing the row's value column; 0 (nothing
  picked yet) shows nothing.
- Slots in `shortrest.rows` / `longrest.rows` are cleared at each `.start`.

### E.4 Roll groups

| Builder | Group format |
|---|---|
| `^AddDice` | `num die mod type` on the stack |
| `^RollPool` | a list of `{num die mod}` |

- `num` 0 is a **flat modifier** (`0 0 0 2 - 0 ^AddDice` subtracts 2). A negative `num`
  subtracts dice (`0 1 - 4 0 0 ^AddDice` is −1d4; a roll's own dice, as ^DamageRoll's
  `num`, are never fewer than 0). `type` is a damage type hash, or 0.
- **Damage types are per group:** one damage roll can mix them, and the roll itself
  has none. A spell of several types opens one roll with a group per type
  (`^DamageRolls`).
- **Crit doubles every damage group with dice,** including rider dice. A rider that
  adds "one extra die on a crit" checks `"Crit" ^HasFlag` and rolls that die
  privately into a flat group, which isn't doubled: `0 0 8 ^Rand type ^AddDice`.

### E.5 Attack records

| Record | Format | Used by |
|---|---|---|
| weapon | `{"weapon" item ability kind {num die type} …}` | `^PickAttack` returns it; edit and pass to `^Attack` |
| attack | `{"attack" name kind toHit {num die mod type} …}` | any other attack: natural weapons, a spell effect's repeat attack, an item's special attack |
| spell | `{"spell" "Name"}` | an `attack.list` offer that casts the spell (its `onuse` makes the attack) |

- `item` is the weapon's instance (0 for none); `ability` `"STR"`…`"CHA"`; `kind`
  `"melee"` or `"ranged"`; damage groups list the weapon's dice (the ability modifier
  and the magic bonus are added by the engine for weapon records).
- To change a weapon attack (True Strike, Shillelagh), copy the record into a new list
  with the fields you change (True Strike):
  `{ "weapon" item "Ability" ^Context kind {1 8 "Radiant"} }`. Never
  modify the record `^PickAttack` returned.
- Hit/Miss is the player's verdict; a nat 20 suggests Hit and Crit.

### E.6 `weapon:` grammar

```
weapon: <dice> <type> <simple|martial|improvised> [properties…]
weapon: 1d8 Slashing martial versatile(1d10)
weapon: 1d4 Piercing simple finesse light thrown(20/60)
weapon: 1 Piercing martial ranged(25/100) loading
```

| Part | Values |
|---|---|
| dice | `NdM`, or a flat number (`1`: no die; the ability modifier still adds) |
| type | a damage type |
| category | `simple`, `martial`, `improvised` (proficient only with `ImprovisedWeaponProf`, which Tavern Brawler gives) |
| properties | `finesse`, `light`, `heavy`, `two-handed`, `reach`, `loading`, `ammunition`, `versatile(NdM)`, `thrown(N/M)`, `ranged(N/M)`. A ranged weapon you throw (Dart) is `ranged(20/60) thrown`: no melee entry, and `"thrown" ^ItemInfo` reads its range |

The engine builds the attack-list entries (one per grip for `versatile`, a ranged
entry for `thrown`) and applies: proficiency (PB only if proficient), the default
ability (STR melee, thrown melee weapons too; DEX ranged; the better for finesse), `heavy`
(Disadvantage with STR or DEX under 13), the magic bonus, and the attack context fields.
Mastery, `light`'s bonus attack, `two-handed`, `loading`, `reach` and ammunition stay
prose. One suit of armor and one shield at a time are the engine's: equipping a
second is refused. Cards
read a weapon's data with `item field ^ItemInfo` (§H.11); an attack's weapon is
`"Weapon" ^Context`.

**Magic weapons and armor** are variants of the base card: the variant `+1`, `+2` or
`+3` is the magic bonus (to attack and damage rolls for weapons, to AC for armor and
shields). A Quarterstaff +1 is the Quarterstaff card with `variant: +1`, so `"name"`
reads "Quarterstaff" and the row reads "Quarterstaff (+1)". Add Item asks for a
variant when a card has them, the plain item first. `price` is the plain
item's; a `+N` variant's price comes from its rarity (weapons and shields +1
uncommon, +2 rare, +3 very rare; armor one step rarer). A named magic item with
its own rules (Flame Tongue) is its own card.

### E.7 `armor:` grammar

```
armor: light 11
armor: medium 14 stealth
armor: heavy 18 str 15 stealth
armor: shield 2
```

Light adds full DEX, medium caps DEX at 2, heavy adds none. While the item is
equipped, the engine maintains `ArmorBase`, `ArmorDexCap` (or `ACBonus` for shields),
`ArmorType` (0 none, 1 light, 2 medium, 3 heavy) / `WieldingShield`, Stealth Disadvantage, the Speed −10 under the STR
score, and the untrained-armor effect. Armor and shields also take `flags: wearable`.

### E.8 `tool:` grammar

```
tool: DEX {"Write text with impressive flourishes" 15} {"Forge a document" 20}
```

The ability, then Utilize entries `{label DC}`. The engine gives the item a Use that
offers the entries and rolls the check (PB if the character has the tool's `…Prof`).
A tool with variants (Gaming Set: Dice, Dragonchess Set, Playing Cards, Three-Dragon
Ante Set; Musical Instrument: Lute, …) reads the `…Prof` of its variant's name
(`LuteProf`), and its check's `Skill` field is the variant's name (`"Dice"`). Owning
the tool is enough to use it; tools aren't `holdable`. Ammunition is one card with variants (Arrows, Bolts, Firearm Bullets,
Needles, Sling Bullets), `policy: many`, so each kind stacks; one unit is the bundle
it's sold in. Magic ammunition is its own card with the same variants (Ammunition +1),
a reminder: the attack doesn't add its bonus.

### E.9 Spell references

A spell is referred to by its **name hash** (`"Fire Bolt"`). Spell ids and name hashes
are the same thing.

## F. Context

### F.1 Reading

`"Key" ^Context` reads the current execution context: the frame the engine is running,
chained to the flows that are open (a damage roll inside a cast sees the spell). Unset
keys read 0. **Self** is the instance whose code runs; `^GetState`, `^Variant`, the pool
verbs, `^Equipped` and `^Attuned` act on it.

### F.2 Keys

| Key | Set by | Values |
|---|---|---|
| `Kind` | rolls | `"Check"` `"Save"` `"Attack"` `"Damage"` `"Heal"` `"DeathSave"` `"Generic"` |
| `Ability` | checks, saves, attacks; casts (the spell's spellcasting ability) | `"STR"` `"DEX"` `"CON"` `"INT"` `"WIS"` `"CHA"` |
| `Skill` | checks | the skill's name (`"Sleight of Hand"`), `"Initiative"`, a tool's name (its variant's, for a tool with variants), or 0 (a plain check) |
| `DC` | rolls with a DC | number (10 on a `DeathSave`) |
| `Attack` | attacks and their damage rolls | the attack's name hash |
| `AttackKind` | attacks and their damage | `"melee"` `"ranged"` (a spell attack's comes from `^SpellAttack`) |
| `AttackType` | attacks and their damage | `"weapon"` `"spell"` `"unarmed"` `"other"` |
| `Weapon` | weapon attacks and their damage | the item instance (compare with `^Self`) |
| `DamageType` | taking damage | type hash, or 0 for untyped; read it with `"DamageType" ^Ask`, which asks when the caller didn't know it (§G.3). A damage roll has no type of its own: its dice do (`"type" ^DieInfo`) |
| `Target` | heal rolls | `"You"` `"Other"` `"Both"` |
| `HealSource` | heals | set by what started the heal: a cast `"Spell"`, an item's Use `"Item"`, a Hit Die `"HitDie"` (`^SpendHitDie`, rests), anything else `"Feat"` |
| `Spell` | casts, and everything inside them | the spell |
| `CastLevel` | casts | the effective cast level (0 for cantrips) |
| `Stored` | `^Resolve` | 1 |
| `Source` | rolls, casts | the instance that started the roll or cast |
| `Rest` | rests | `"Short"` `"Long"` |
| `Combat` | always | 1 in combat mode, else 0 |
| `ReliesOn` `SaveSource` `SaveCondition` | shared questions | the answers (§G.3) |

### F.3 Writing

Cards don't write the flows' fields. They can:
- set **marks** (`"key" ^SetApplied`, read with `"key" ^Applied`), which last as long
  as the innermost open roll or cast frame (including one pushed by `^WithContext`);
- answer **shared questions** (`"ReliesOn" ^Ask`);
- **capture and replay a cast:** `^CaptureContext` (in `onadd`) returns the
  **enclosing cast's** fields as a list `{key value …}` (Spell, CastLevel, Ability, Source;
  never roll or attack fields), stored in a plain slot. `"origin" ^GetState [ … ]
  ^WithContext` runs the quote with that frame pushed, sharing the data stack. Use it when an effect makes rolls later that must
  still count as the spell (so Elemental Adept applies to Cloudkill's later damage).
- **cast with an item's own numbers** (a Spell Scroll's DC and attack bonus): wrap the
  cast in a context holding `SpellSaveDC` and `SpellAttackMod`; inside it those stats
  read the given values. A scroll consumes no material, so it sets the `NoMaterial`
  mark first: `{"SpellSaveDC" 13 "SpellAttackMod" 5} [ "NoMaterial" ^SetApplied
  ^Variant : "level" ^SpellInfo ^CastAt _ ] ^WithContext`.
- To remember one fact, copy it into plain state: `"CastLevel" ^Context "lvl" ^SetState`.
- **hand an effect what the spell asked:** the spell asks (effects never ask in
  `onadd`), passes one choice as the variant, and sets anything else on its cast
  frame with `value key ^SetContext` (its own key names, never a §F.2 key). The
  effect's `onadd` reads them with `^Context` and copies them into its state. Any code
  running inside the cast reads them the same way, so a feature's roll offer can hand
  the spell a value (Potent Cantrip's `PotentMiss`). They end with the cast and aren't
  captured. Added by hand, the effect reads 0 and keeps its
  defaults.

## G. Hooks

Hooks are named `flow.stage`. A hook runs with Self = your instance and the flow's
context. Every `before` stage has an `after`; every `start` an `end`.

### G.1 Scopes

`key, scope: code`. A hook only runs while its scope's window is open.

| Scope | Window | Default for |
|---|---|---|
| `assigned` | the whole time the instance exists | features, effects, items |
| `equipped` | item equipped | — |
| `attuned` | item attuned (and equipped, if `wearable` or `holdable`) | — |
| `prepared` | spell prepared (cantrips always count as prepared), and during the spell's own cast however it's cast (a scroll, a wand) | spells |

A spell's own `cast.before` gate (Wish: "lost the ability to cast it") checks the
`spell` input against its own name. Bookkeeping that must run while the spell is
known but not prepared takes `assigned` (Divination's `longrest.end, assigned:`).

A spell you cast without knowing it (a scroll, a wand) runs as a temporary instance:
its state starts at its defaults, and it's gone when the cast ends.

### G.2 Rolls

| Hook | When | Contract | For |
|---|---|---|---|
| `roll.before` | once, when a roll opens | `--` | **mandatory** modifiers, reminders that can end the roll, shared questions |
| `roll.actions` | collected whenever the dialog changes | `-- offers`; action `--` | **optional** choices: Portent, Lucky, Heroic Inspiration |
| `roll.after` | after **every** roll step | `--` | automatic fixes on **fresh** dice |

- `roll.before` runs once; no double-application guard is needed. `^Prevent` there
  cancels the roll (as if dismissed); `verdict ^EndRoll` ends it with that verdict
  before any dice roll.
- `roll.actions` is pure: build offers, change nothing. **One button per card**: several
  options go in one offer whose action opens a `^Menu`. Gate each offer on the state of
  the dice it touches (`"value" ^DieInfo` 0 = unrolled).
- `roll.after`: act only on dice whose `"fresh" ^DieInfo` is 1 (dice the player typed in
  are fresh too). A reroll inside `roll.after` is private: `size ^Rand`, then `^SetDie`.
  Dice it adds and rolls (`^AddDice ^RollDice`) don't fire `roll.after` again, so an
  exploding die loops in the card.
- An offer action that **changes this roll** uses roll verbs (§H.8). A **separate test**
  the rules call for may open a nested roll.
- The roll flow: the roll opens → `roll.before` → the player edits and picks an action
  ("Roll" or an offer) → dice roll → `roll.after` → the player picks a verdict or an
  offer → close.

### G.3 Shared questions

Use these instead of your own confirm when the question is on this list; the player
answers once per roll, or once per damage you take. An answer anywhere up the chain
counts, so a caller that knows it sets it and nobody asks: the Concentration save is
`{"SaveCondition" 0} [ ^SaveRoll ] ^WithContext`.

| `^Ask` key | Asked in | Answers |
|---|---|---|
| `"ReliesOn"` | checks | `"Sight"` `"Hearing"` `"Both"` `"Neither"` |
| `"SaveSource"` | saves | `"Spell"` `"Magic"` `"Nonmagical"` |
| `"SaveCondition"` | saves | a condition name being imposed or ended, or 0 |
| `"DamageType"` | taking damage (`damage.*` hooks); set up front when the caller knows | a damage type, or 0 (untyped) |
| `"DamageSource"` | taking damage | `"Spell"` `"Magic"` `"Nonmagical"` |
| `"DamageAttack"` | taking damage | `"Melee"` `"Ranged"`, or 0 (not an attack) |

### G.4 Attacks

| Hook | Contract | For |
|---|---|---|
| `attack.list` | `-- offers`; action `--` (runs the attack), or an attack record | attacks: attack spells (`attack.list, prepared:` with `{"spell" "Name"}`), special item attacks, an effect's repeat attack |

An attack: attack roll → Hit/Miss → damage roll (a child of the attack's context) →
total read to the table. Damage you deal is never applied.

### G.5 Casting

| Hook | Contract | For |
|---|---|---|
| `cast.methods` | `spell -- offers`; action `spell -- level` (pay and return the cast level, or -1 to cancel) | other ways to cast: a feature's free cast, a wand's charges |
| `cast.before` | `spell level --`; `^Prevent` cancels the cast | gates and reminders; setting the `NoConcentration` mark |
| `cast.after` | `spell slotLevel --` (0 when no slot was spent) | reacting to casts: Arcane Ward, Wish Stress |

**Resolve order:** `cast.after` → Concentration and the generic row (E) are installed →
the spell's `onuse` runs. So `onuse` can find its Concentration.

What the engine does for every spell: slot offers and upcasting, ritual casting, the
Concentration replacement confirm,
unprepared-spell and armor-training gates, and the effect row. Effects your `onuse`
adds with `^AddDependent` belong to the Concentration for concentration spells, and to
the spell otherwise.

### G.6 Damage and healing (to you)

The damage pipeline: enter → `damage.before` → `damage.absorb` → temporary HP → apply →
`damage.zero` → consequences → `damage.after`.

| Hook | Contract | For |
|---|---|---|
| `damage.before` | `amount -- delta`: a signed adjustment, 0 for none; the deltas sum. May call `type ^Resist`, `^Vulnerable`, `^Immune` | resistances, flat reductions |
| `damage.absorb` | `amount -- absorbed` | damage pools (Arcane Ward) |
| `damage.zero` | `leftover -- saved` (1 = drop to 1 HP instead) | Death Ward, Relentless Endurance |
| `damage.after` | `taken --` | Concentration saves, "when you take damage" reactions, effects ending at 0 HP |
| `heal.before` | `amount -- delta`; `^Prevent` blocks the heal | Chill Touch, Boon of Fortitude |
| `heal.after` | `healed --` | reacting to being healed |

- **Modify:** after the deltas, Immune makes the damage 0, Resist halves it (rounding
  down), Vulnerable doubles it. Each mark counts once however many cards set it.
- **Absorb:** card pools take damage before temporary HP, and always see it after
  Resistance.
- **`damage.zero`:** `leftover` is the damage past 0 HP. The first card answering 1
  keeps you at 1 HP and stops the rest. A card that applies only when you aren't
  killed outright compares it with your max HP: `MaxHP <`.
- **Consequences** at 0 HP: Concentration ends and death saves begin (or instant
  death). The app doesn't add Unconscious: the death-save screen stands in for it.
- **`damage.after`** receives the amount after Modify, before Absorb. It doesn't fire
  when Modify leaves 0.
- **Damage that rolls against you** (a trap, Wish's stress): roll it with `^RollPool`,
  which no rider touches, then take it with `^Damage`.
- **HP never exceeds `MaxHP`:** when `MaxHP` drops (Aid ending), HP drops with it.

Resistance: `damage.before: _ "Fire" ^Resist 0` (drop the amount, mark, return a delta
of 0). The type isn't an input: Take Damage from the menu leaves it unknown, and
`^Resist` asks it only when a typed resistance is in play.

### G.7 Effects and equipment

| Hook | Contract | For |
|---|---|---|
| `effect.before` | `name variant --`; `^Prevent` vetoes | condition immunity: confirm first |
| `effect.after` | `name variant --` | reacting to any effect landing on you |
| `equip.before` | `item equipping --` (1 equip, 0 unequip); `^Prevent` vetoes | "You're not trained with Plate. Equip anyway?" |
| `equip.after` | `item equipped --` | Mage Armor ending when armor is donned |

### G.8 Combat and turns

| Hook | Contract | For |
|---|---|---|
| `combat.start` / `combat.end` | `--` | Initiative riders; offering to remove combat-only effects |
| `turn.start` / `turn.end` | `--` | expiry, repeated saves on your turn, per-turn rolls (Blink) |
| `action.list` | `-- offers`; action `--` | things that take your Action (not spells: they come from `time:`) |
| `bonusaction.list` | `-- offers`; action `--` | Bonus Action uses (Arcane Ward's recharge, Spiritual Weapon's attack) |
| `reaction.list` | `-- offers`; action `--` | reactions not triggered by a hook, including those to being attacked (Parry: show the new AC; Uncanny Dodge: add a one-off effect that halves the next damage) |
| `turn.rows` | `-- rows`, each `{label {allowed}}`; `allowed` lists standard action names (`"Attack"` `"Dash"` `"Disengage"` `"Dodge"` `"Help"` `"Hide"` `"Influence"` `"Magic"` `"Ready"` `"Search"` `"Study"` `"Utilize"`) | extra actions (Haste) |

**What an entry spends is the list it's chosen from:** an Action-list entry spends the
Action, a Bonus Action entry the Bonus Action, a React entry the reaction, whatever
the entry does (a Bonus Action offer that casts an Action spell spends the Bonus
Action). An empty action (`[]`) just spends (moving Hex). A feature's own Use, from its
row, spends nothing: put things that take an action in the lists. A cast no entry
started (a hook's `^Cast`, an item's Use that casts, the spellbook in combat mode)
spends its spell's casting time: a Reaction spell cast from `damage.after` sets
`ReactionUsed`. Nothing is refused for being spent; the tracker only records it. The
lists are part of combat mode; outside it, use the card's Use or the spellbook.

At your turn's start the engine clears `ReactionUsed` and `BonusActionUsed`, then runs
`turn.start` (so a card there can spend them: Slow), then the death save if you're
dying.

Turn hooks only fire when the player uses Take Turn in combat mode. **Things that
happen on other creatures' turns** belong in the effect's Use (`onuse`), labelled
**Trigger**, which the player presses when it happens.

### G.9 Rests, levels and setup

| Hook | Contract | For |
|---|---|---|
| `shortrest.start` / `longrest.start` | `--` | rarely needed |
| `shortrest.end` / `longrest.end` | `--` | "until you finish a long rest" expiry; resets that aren't pools |
| `shortrest.rows` / `longrest.rows` | `-- rows` (§E.3) | rest choices (Arcane Recovery) |
| `levelup.before` / `levelup.after` | `--` | per-level automatic work (Tough's +2 HP); a parent granting what the new level brings (`^GrantFeature` again) |
| `setup` | `-- rows` | a card's first-grant choices (Magic Initiate's list and picks) |

- **Level-up order:** `levelup.before` → Level +1 → `levelup.after` (parents grant;
  the engine adds the new level's instance of a `levels` feature no card granted) →
  the level's checklist (the features granted at that level, with their `setup` rows).
- **Granting a card's children:** grant the whole list in `onadd` and in
  `levelup.after`; `^GrantFeature` is idempotent and each child's `levels` decides
  when it arrives. The Wizard card grants Arcane Recovery, Scholar (`levels: 2`), the
  Feat slot (`levels: 4 8 12 16`), Wizard Subclass (`levels: 3`) and the rest; Wizard
  Subclass grants the picked subclass's features (revoking the old pick's first).
- **Recurring choices** ("at each level, learn two spells") are a feature with a level
  `levels` list and `policy: many` (§C.4): each level gets a new instance with its own
  `setup` rows and state, recording its level, so lowering the level removes its picks.
- **`setup`** runs at grant (on the creation or level-up checklist), when the player
  adds the card (Add Item, Add Effect, a scan), and again from the card's Edit. A card
  added from code waits on the open flow's checklist. Picks are `setup` rows (§D.1).
- **A short rest's benefits from a card** (Prayer of Healing): alert the player to take
  one; cards don't run rests.
- Long rests already restore HP, Hit Dice and slots, end Exhaustion levels via the
  Exhaustion card, and refill pools; don't write rest code for those.
- **Rest order:** `…rest.start`, the rest's rows, then the rest's own work (a long rest
  clears temporary HP, restores HP, Hit Dice and slots, and refills pools), then
  `…rest.end`. Temporary HP a card grants in `longrest.end` (Inspiring Leader) stay.

### G.10 Spells prepared

| Hook | Contract |
|---|---|
| `spells.prepared` | `-- list` of spells that are always prepared (features that grant spells) |

## H. Traps

`a b -- c`: consumes a and b, pushes c. Self is the running instance.

### H.1 Context and marks
| Trap | Effect |
|---|---|
| `key ^Context` | `-- value` |
| `^Self` | `-- instance` |
| `key ^SetApplied` | set a mark on the innermost open roll or cast |
| `value key ^SetContext` | set a field on the innermost cast's frame, for the effects it adds (§F.3). A value is a number or a string; a list doesn't outlive the code that built it, so pass two keys. Outside a cast it does nothing |
| `key ^Applied` | `-- 0/1`, looking through the enclosing rolls and casts too (a smite cast from an attack's damage roll sees the attack's marks) |
| `key ^Ask` | `-- answer` (a shared question, asked once per roll); an answer already set up the chain, 0 included, is returned without asking |
| `^CaptureContext` | `-- {key value …}`: the enclosing cast's fields |
| `context quote ^WithContext` | run quote with the captured frame (`{key value …}`) pushed; shares the stack. A context of 0 pushes no fields (the quote still gets its own frame for marks) |

### H.2 Stats
| Trap | Effect |
|---|---|
| `value name ^SetStat` | set a stat (use deltas on an input: `ACBonus 2 + "ACBonus" ^SetStat`; §I) |
| `name ^GetStat` | `-- value` by computed name |
| `{stat n …} ^ApplyStats` | add each `n` to its stat (a flat list of stat/count pairs) |
| `{stat n …} ^RevertStats` | subtract them |

### H.3 Instance state
| Trap | Effect |
|---|---|
| `name ^GetState` | `-- value` (§D.1 for typed slots) |
| `value name ^SetState` | plain slots only (a number or a list); 0 empties a list slot |
| `^Variant` | `-- variant` |
| `variant ^SetVariant` | re-variant Self (refused with an alert if that (name, variant) exists) |
| `^Equipped` / `^Attuned` | `-- 0/1` (items) |
| `^RemoveSelf` | remove Self (and its children). The running callback finishes: its return value and marks still count |
| `^UseSelf` | run Self's `onuse` (an effect's Trigger, a feature's Use), so an offer can share it |

### H.4 Pools
| Trap | Effect |
|---|---|
| `name ^Remaining` | `-- n` |
| `n name ^Spend` | `-- 1/0`: spend n uses; refused (0, with an alert) if fewer remain |
| `n name ^Restore` | add n back, capped at max |

### H.5 Effects
| Trap | Effect |
|---|---|
| `variant name ^AddEffect` | add an effect as a plain fact (no Source: survives Self) |
| `variant name ^AddDependent` | add an effect owned by Self (removed with Self) |
| `n name ^RemoveEffect` | remove up to n instances of the effect, newest first (`"Poisoned" ^HasEffect "Poisoned" ^RemoveEffect` ends the condition; `1 "Exhaustion" ^RemoveEffect` one level) |
| `name ^RemoveDependent` | remove Self's own instance of the effect |
| `name ^HasEffect` | `-- count` (0 if absent) |
| `^EndSpell` | end the spell Self came from: the Concentration that is Self's Source, with everything it added; Self alone when there's none (added by hand). In the spell's own `onuse`, the cast's Concentration ends once `onuse` returns |
| `^Prevent` | in `effect.before`, `heal.before`, `cast.before`, `equip.before` or `roll.before`: veto the proposed thing |

### H.6 Features
| Trap | Effect |
|---|---|
| `variant name ^GrantFeature` | grant a feature owned by Self (variant 0 for none): one instance per level its `levels` lists that the character has reached, or once at Self's level without `levels`. Idempotent: what Self already granted (card, variant, level) isn't granted again, so a parent grants its list in both `onadd` and `levelup.after`. An unknown name alerts |
| `^RevokeGrants` | revoke everything Self granted: features, the effects it added and the spells it learned |
| `variant name ^Granted` | `-- 0/1` |
| `title category current ^ChooseFeat` | `-- feat`: a picker over feat cards (category 0 = every feat category; dims feats whose `prereq` fails and held non-repeatable feats); 0 when dismissed |

### H.7 Spells
| Trap | Effect |
|---|---|
| `^Spells` | `-- list`: every spell, by level then name. Narrow it with `^Filter` and `^SpellInfo` |
| `ability list ^LearnSpells` / `list ^ForgetSpells` | learn (owned by Self, with `ability` — `"INT"`…, 0 = the class's `SpellAbility` — as each spell's variant) / forget the ones Self learned (another source's copy stays); known spells are no-ops to learn |
| `list ^PrepareSpells` / `list ^UnprepareSpells` | add to / remove from your prepared list; spells you don't know are skipped |
| `spell field ^SpellInfo` | fields: `"level"` (0–9), `"school"` (hash), `"time"` (hash), `"flags"` (V 1, S 2, C 4, R 8, E 16, M 32), `"classes"` (a list of class names), `"duration"` (hash of the `duration` text), `"known"`, `"prepared"` (in your prepared list or always prepared), `"castable"` (prepared, or always prepared, with an unspent slot of its level or higher; cantrips always) |

Spell pickers are `^Choose` over a filtered `^Spells` list (§B.4 for options):
```
"Choose a cantrip" { ^Spells [ : "level" ^SpellInfo 0 = \ "known" ^SpellInfo 0 = & ] ^Filter
  [ ( { ) : } ] ^Each } 1 "pick" ^GetState ^Choose
```

### H.8 Rolls
With no roll open, ^RollValue and ^HasFlag give 0 and ^Dice `{}`; the roll verbs (^AddDice,
^SetDie, …) alert and do nothing.

| Trap | Effect |
|---|---|
| `ability dc info ^SaveRoll` | `-- verdict` (1 pass, 0 fail, -1 dismissed). `info` is a string or 0. With dc 0 the roll isn't judged: `-- total` (also ^CheckRoll) |
| `skill dc info ^CheckRoll` | `-- verdict`. `skill` a skill stat name or an ability (`"STR"`) |
| `num die mod type ^DamageRoll` | `-- total` (-1 dismissed): a damage roll of one type |
| `{ {num die mod type} … } ^DamageRolls` | `-- total` (-1 dismissed): one damage roll of several types, a group per record (Ice Storm) |
| `num die mod target ^HealRoll` | `-- total` (-1 dismissed). `target` `"You"`, `"Other"`, `"Both"` or 0 to ask; You and Both heal you |
| `groups title ^RollPool` | `-- total` (-1 dismissed): generic dice, no riders |
| `name kind num die mod type ^SpellAttack` | `-- verdict` (2 crit, 1 hit, 0 miss, -1 dismissed). On a hit it rolls the damage (num 0 = no damage roll). `name` is the attack's name (the roll's title, the Attack field): usually the spell's, but an effect's own attack names itself (Alter Self's Natural Weapons). `kind` is `"melee"` or `"ranged"` (`AttackKind`). To act on the damage (Vampiric Touch heals half), offer on the damage roll and read `^RollValue` |
| `record ^Attack` | `-- verdict` |
| `"weapon" ^PickAttack` | `-- record` or 0 |
| `num die mod type ^AddDice` | add a group to the open roll (§E.4); its dice start unrolled |
| `die value ^SetDie` | set a die's value, clamped to 1..size |
| `die ^UnrollDie` | mark a die unrolled |
| `flag ^SetFlag` | `"Advantage"`, `"Disadvantage"`, `"Crit"` (set-only) |
| `^RollDice` | roll every unrolled die |
| `verdict ^EndRoll` | close the innermost roll: 1 pass/hit, 0 fail/miss |
| `^PickDie` | `-- die` (-1 cancelled) |
| `^Dice` | `-- list` of every die index (dice are indexed from 0) |
| `die field ^DieInfo` | `-- value`. Fields: `"value"` (0 = unrolled), `"size"`, `"fresh"` (0/1), `"group"`, `"source"` (the instance that added its group), `"type"` (its group's damage type, 0 for none), `"test"` (0/1: a test d20) |
| `^TestDice` | `-- list` of the test d20s (empty for pools); short for `^Dice [ "test" ^DieInfo ] ^Filter` |
| `flag ^HasFlag` | `-- 0/1` |
| `^RollValue` | `-- the interpreted total` |
| `n ^Rand` | `-- 1..n` |

### H.9 Casting
An unknown spell name alerts; ^Cast, ^CastAt and ^Prepay give -1.

| Trap | Effect |
|---|---|
| `spell ^Cast` | the full cast; `-- level` (-1 cancelled) |
| `spell level ^CastAt` | cast without choosing or paying (scrolls, wands); `-- level`, -1 when the gate cancels. The gate runs the cards' `cast.before` and the Concentration and material confirms; the unprepared check is only for slot casts |
| `spell maxLevel ^Prepay` | choose, gate, pay, announce; `-- level` (-1 cancelled). Store it, resolve later |
| `spell level ^Resolve` | resolve only, as Stored: the spell takes effect on you (Contingency); `--`. A stored spell aimed at someone else (Glyph of Warding) replays with `^CastAt`, as does Wish's duplicate |
| `level ^ExpendSlot` | `-- 1/0`: spend a slot without casting |
| `rows budget info ^PickSlots` | `-- counts confirmed`: the slot-recovery dialog. `rows` a list of `{label total used cost}`; rows with no slots (total 0) aren't shown. It changes nothing: `counts` has one entry per row in `rows` order (0 for rows not shown), the slots recovered from each, which the card applies (Arcane Recovery lowers the `L1SlotsUsed`… stats) |

### H.10 Damage and HP (to you)
| Trap | Effect |
|---|---|
| `amount type flags ^Damage` | take damage through the pipeline (§G.6). Flags: 1 can't be reduced or prevented (skips `damage.before`, absorbers and temporary HP), 2 ignores resistance and immunity (skips Resist and Immune; Vulnerable still applies) |
| `amount ^Heal` | regain HP through the pipeline |
| `amount ^GainTempHP` | temporary HP; keeps the larger. When temporary HP a card gave vanish (Polymorph ending), it sets `TmpHP` to 0 directly |
| `^SpendHitDie` | `-- healed` (-1 when none are left or dismissed): spend a Hit Die and roll it, as a short rest does (Durable) |
| `type ^Resist` / `^Vulnerable` / `^Immune` | in `damage.before`: mark, if `type` matches the damage being taken, asking the damage type if it isn't known yet (0 = any type, never asks; so guard a pick that may be unset) |
| `^Die` | you die: the death-save screen, dead |

### H.11 Items
| Trap | Effect |
|---|---|
| `variant n name ^AddItem` | `-- entry` (0 if unknown, with an alert); variant 0 for none (`"Arrows" 1 "Ammunition" ^AddItem`: one bundle). A pack (`contains:` and not a container) adds its contents and gives 0 |
| `name ^HasItem` | `-- count`: how many of the item you carry, any variant ("if you have a Poisoner's Kit") |
| `entry container ^PutItemIn` | move an item into a container (0 = top level) |
| `variant n name ^RemoveItem` | remove up to n of an item (variant 0: any, the plain copies first). Self's own instance goes first when it's that item (a thrown flask), then the newest; removing the last unit is safe |
| `amount ^Pay` | `-- 1/0`: spend Gold after a confirm; alerts when short |
| `item field ^ItemInfo` | `-- value` from the item's card data: `"name"`; `"category"` (`"simple"` `"martial"` `"improvised"`, or `"light"` `"medium"` `"heavy"` `"shield"`); each `weapon:` property (`"heavy"` → 0/1; `"versatile"` → its die size; `"thrown"`, `"ranged"` → the normal range); `"damage"` (the weapon's damage type); `"bonus"` (the `+N` of a magic variant, else 0); `"ac"` (armor's base AC, a shield's bonus, with any `+N`). Item 0 reads 0 |

### H.12 Loops and math
| Trap | Effect |
|---|---|
| `a b ^Min` / `^Max` | `-- the smaller / the larger` |
| `x list ^Contains` | `-- 0/1`: is `x` an element of `list` |
| `list quote ^Each` | call quote once per element, with the element pushed (`x --`) |
| `n quote ^Times` | call quote n times, with the index 0…n−1 pushed (`i --`) |
| `list quote ^Filter` | `-- list'`: the elements for which quote (`x -- 0/1`) returns nonzero, in order |

A guard inside the quote exits only that iteration.

### H.13 UI
| Trap | Effect |
|---|---|
| `args… text ^Alert` | show a message (§B.5) |
| `args… text yes no ^Confirm` | `-- 1/0`; "no" is the pre-selected safe choice |
| `labels ^Menu` | `-- index` (-1 dismissed) |
| `title {{value label} …} max current ^Choose` | `-- {value …}`: pick up to `max` options, with the values in `current` pre-checked. Cancel returns `current`. Leave out options that don't apply (`^Filter`) |
| `abilities points perAbility cap current ^AbilityBumps` | `-- {stat n …}`: the ability-increase dialog. Distributes `points` among `abilities` (`"STR"`…), at most `perAbility` on one, no base score above `cap`, starting from `current` (stat/count pairs). The pairs name the base stats (`{"STRBase" 1}`). Cancel returns `current` |
| `title min max ^AskNumber` | `-- n` (-1 dismissed) |
| `args… text ^Format` | `-- string`: the formatted text, usable anywhere a string is |

### H.14 Widgets (`viewdef`)
| Trap | Effect |
|---|---|
| `text ^Label` | a label |
| `^Spacing` | a flexible gap |
| `[ -- value ] ^Value` | a number bound to a quote |
| `[ -- 0/1 ] ^Check` | a checkbox |
| `[ -- total used ] ^Charges` | pips |
| `[ -- value used ] ^Spent` | a number, dimmed when used |
| `[ -- total used ] ^Fraction` | "used/total" |
| `labels [ -- index ] ^Options` | one label from a list |
| `n ^Tile` | an 8×8 tile from the sprite sheet (0 = its first tile) |

Pools get a charges widget automatically.

## I. Stats

Read a stat by name; change it only with deltas (`^SetStat`) that `onremove` reverses.
A stat computed from others (`AC`, `Speed`, the abilities and their modifiers, saves,
skills, `Initiative`, `MaxHP`, the spell numbers) takes no deltas: change its inputs
(`ACBonus`, `SpeedBonus`, `SaveBonus`, a base or floor, a counter). A bonus on only
some rolls is a `roll.before` group (Pass without Trace's +10 to Stealth checks).

Proficiency, expertise and training stats (`…Prof`, `…Exp`, `…Training`) count their
sources: each source adds 1 (`{"ArcanaProf" 1} ^ApplyStats`) and takes it back, and
any count above 0 means proficient, so two sources of one skill never double it.

| Group | Stats |
|---|---|
| Level | `Level`, `PB`, `Class`, `Subclass`, `Species`, `Background` |
| HP | `HP` (without temporary HP), `MaxHP` (from `HitDieType`, `Level`, `ModCON`, `MaxHPPerLevel`: a per-level bonus cards add to, Dwarven Toughness 1, Tough 2, so lowering the level takes it back, and `MaxHPBonus`: a flat bonus, Aid's 5 per slot level, Boon of Fortitude's 40), `TmpHP`, `NumHitDie` (remaining), `HitDieType` (set by the class card) |
| Abilities | `STR` `DEX` `CON` `INT` `WIS` `CHA` (each the larger of its base score and its floor); `STRBase` … `CHABase` (the score: creation and increases add here); `STRFloor` … `CHAFloor` (0, or an item's "your score is N"); `ModSTR` … `ModCHA` |
| Saves | `SaveSTR` … `SaveCHA`; `SaveBonus` (added to every save, death saves too: Cloak of Protection); counters `SaveSTRProf` …, `SaveSTRExp` … |
| Skills | `Acrobatics` `AnimalHandling` `Arcana` `Athletics` `Deception` `History` `Insight` `Intimidation` `Investigation` `Medicine` `Nature` `Perception` `Performance` `Persuasion` `Religion` `SleightOfHand` `Stealth` `Survival`; counters `<Skill>Prof`, `<Skill>Exp` |
| Tools | one per tool: its name with spaces, apostrophes and hyphens removed, plus `Prof`: `AlchemistsSuppliesProf`, `BagpipesProf`, `BrewersSuppliesProf`, `CalligraphersSuppliesProf`, `CarpentersToolsProf`, `CartographersToolsProf`, `CobblersToolsProf`, `CooksUtensilsProf`, `DiceProf`, `DisguiseKitProf`, `DragonchessSetProf`, `DrumProf`, `DulcimerProf`, `FluteProf`, `ForgeryKitProf`, `GlassblowersToolsProf`, `HerbalismKitProf`, `HornProf`, `JewelersToolsProf`, `LeatherworkersToolsProf`, `LuteProf`, `LyreProf`, `MasonsToolsProf`, `NavigatorsToolsProf`, `PaintersSuppliesProf`, `PanFluteProf`, `PlayingCardsProf`, `PoisonersKitProf`, `PottersToolsProf`, `ShawmProf`, `SmithsToolsProf`, `ThievesToolsProf`, `ThreeDragonAnteSetProf`, `TinkersToolsProf`, `ViolProf`, `WeaversToolsProf`, `WoodcarversToolsProf` |
| Weapons, armor | `SimpleWeaponProf`, `MartialWeaponProf`, `ImprovisedWeaponProf`, `LightArmorTraining`, `MediumArmorTraining`, `HeavyArmorTraining`, `ShieldTraining` |
| AC | `AC` = `max(ArmorBase + min(ModDEX, ArmorDexCap) + ACBonus, ACFloor)`; `ArmorBase` (10 unarmored), `ArmorDexCap`, `ACBonus`, `ACFloor`; `ArmorType` (the worn armor: 0 none, 1 light, 2 medium, 3 heavy) |
| Movement | `Speed` (30 plus `SpeedBonus`, never below 0); `SpeedBonus` (Exhaustion −5 a level, Speedy +10); `FlySpeed`, `ClimbSpeed`, `SwimSpeed` (0 = none); counter `CantWalk` (only the Can't Move effect changes it; while it's above 0, every speed shows 0) |
| Combat | `Initiative` (adds PB while the `InitiativeProf` counter is above 0: Alert), `PasvPercep`, `GrappleDC`, `ShoveDC`, `MeleeAttackMod`, `RangeAttackMod`, `FinesseMod`, `FinesseAttackMod` |
| Spellcasting | `SpellAbility` (the class's spellcasting ability, `"INT"`…, set by the class card), `SpellAttackMod`, `SpellSaveDC`, `SpellMod` (from `SpellAbility`; inside a cast, from the cast's Ability), `KnownCantrips`, `PreparedSpells`, `CantripBonus` (1/2/3/4 at levels 1/5/11/17), `MaxSpellLevel` (the highest level you have slots of; 0 for no slots), `L1Slots`…`L9Slots`, `L1SlotsUsed`…`L9SlotsUsed` |
| Counters | `CantWalk`, `WieldingShield` (positive = imposed) |
| Resources | `Gold`, `MaxAttuned`, `HeroicInspiration` |
| Turn | `ReactionUsed`, `BonusActionUsed` (1 once spent: the turn tracker sets them, a card spending one from a hook sets it, and your turn's start clears them) |
| Languages | `LangCommon` `LangCommonSign` `LangDraconic` `LangDwarvish` `LangElvish` `LangGiant` `LangGnomish` `LangGoblin` `LangHalfling` `LangOrc` |
| Death | `DeathFails`, `DeathPasses` (the tallies, which death-save riders read), `Dying` |

- **Deltas, not sets.** `onadd` adds, `onremove` subtracts the same amount.
- **Can't move, speak or cast** are shared effects (§J), not stats: add `Can't Move`,
  `Can't Speak` or `Can't Cast` with `^AddDependent`, and they go when your card does.
- **AC:** flat bonuses (Shield spell, Ring of Protection) add to `ACBonus`; "AC can't
  be less than N" raises `ACFloor` (remember the old value in state, restore it); Mage
  Armor adds 3 to `ArmorBase` while `ArmorType` is 0. A rule that holds while wearing
  some armor (Defense, Speedy) applies in `onadd`, re-checks in `equip.after` and
  reverts in `onremove`.
- **Fly, climb and swim speeds** don't add up: a card raises one to its value while it
  works and lowers it after, as with an ability floor ("equal to your Speed" raises it
  to `Speed`).
- **Class cards** apply their numbers with `^ApplyStats` in `onadd` and revert them in
  `onremove`: `{"HitDieType" 6 "SpellAbility" "INT"}`. Starting equipment is a `setup`
  row offering the choices (^Menu), then `^AddItem` for each item, or Gold.
- **Ability scores:** increases go on the base (`^AbilityBumps` does it). An item that
  sets a score ("your Constitution is 19") raises the floor to N while it works:
  `onattune: 19 CONFloor - 0 ^Max : "d" ^SetState CONFloor + "CONFloor" ^SetStat`, and
  `onunattune` takes `"d"` back off. The score stays right if the base changes
  meanwhile.
- **Resources** (`HeroicInspiration`, `Gold`) are values the player spends: set them
  directly. Cards change `HP` and `TmpHP` only through `^Damage`, `^Heal` and
  `^GainTempHP` (§H.10), except that temporary HP a card gave can be set to 0 when
  they vanish, and a card whose text replaces your temporary HP (Polymorph's form) sets
  `TmpHP` to 0 before its `^GainTempHP`.

## J. Shared effect cards

These exist ROM-wide. Add them by name; never define a card with the same name.

One shared feature card goes with them: **`Character`** (`=F Character`), the root.
The engine grants it once at creation, before the Class, Background and Species
picks; its `onadd` grants what every character has (Heroic Inspiration). It shows no
row on the Features page.

| Card | Variant | Notes |
|---|---|---|
| Conditions: `Blinded`, `Charmed`, `Deafened`, `Frightened`, `Grappled`, `Incapacitated`, `Invisible`, `Paralyzed`, `Petrified`, `Poisoned`, `Prone`, `Restrained`, `Stunned`, `Unconscious` | — | `many`; add with `^AddDependent` when your card imposes them |
| `Can't Move`, `Can't Speak`, `Can't Cast` | — | `many`; add with `^AddDependent`. Can't Move keeps every speed at 0. The cast gate reads the other two: with Can't Cast it confirms any spell; otherwise, with Can't Speak, a Verbal spell, unless the cast carries the `NoVerbal` mark (a card's `cast.before` sets it for a cast without Verbal: Subtle Spell). Each can be cast anyway |
| `Exhaustion` | — | `many`: add it once per level; `"Exhaustion" ^HasEffect` is the level |
| `Concentration` | the spell | installed by the engine; its save sets the `Concentration` mark, so a rider can tell it from other CON saves (War Caster) |
| `Untrained Armor` | — | installed by the engine while you wear armor you aren't trained with: Disadvantage on D20 Tests with STR or DEX (`roll.before`); the cast gate confirms any spell |
| `Spell` | the spell | `many`; the generic "Spell (Name)" row |
| `Resistance`, `Immunity`, `Vulnerability` | damage type, 0 = all | `many`; `"Fire" "Resistance" ^AddDependent` |
| `Cover` | `"Half"` / `"Three-Quarters"` | `unique`: one variant replaces the other |
| `Darkvision`, `Blindsight`, `Tremorsense`, `Truesight` | range (`"60 ft"`) | `many`; `"120 ft" "Darkvision" ^AddDependent` |
| `Bless` | — | `many` |
| `Burning` | — | the hazard: 1d4 Fire at the start of each of your turns until you put it out (Alchemist's Fire, Fire Bolt on objects) |
| `Dodging`, `Hidden`, `Greater Comprehension` | — | Hidden adds `Invisible` |

A spell's own effect card can have any name (`=E Resistance (Cantrip)`): the spell
adds it in `onuse`. An item and the effect it causes may share a name (the Caltrops
item and effect); an effect a hazard or a creature puts on you is named for what it
does to you (Chained, Netted), and needs nothing that adds it: you add it by hand.

From the Add Effect menu, a card with `variants` asks which; a state that needs no
variant is one of them too (Manacled's `"Unchained"`). A `many` effect already active
gets another instance, a `unique` one opens its row's menu.

## K. Conventions

### K.1 Effects you add

- `^AddDependent` for effects your card causes (they go when your card goes); `^AddEffect`
  for facts that outlast it (Unconscious leaving you Prone).
- **Buffs that can target an ally** ("a creature you touch"): ask
  `"Cast on yourself?" "You" "Other" ^Confirm`; on You add the spell's effect card, on
  Other the generic row (`"Name" "Spell" ^AddDependent`). Don't set E. Skip the
  question when `"Stored" ^Context` is set: a stored spell takes effect on you.
- **Self-only buffs** (range Self): put the mechanics in an effect card and add it in
  `onuse`.
- **Hand-added effects** (from the Effects page) see `CastLevel` 0: use the fallback
  idiom (§B.4).
- **Ending a spell from code:** `^EndSpell` ("on a success, the spell ends"). Removing
  a row from code (`^RemoveSelf`, `^RemoveDependent`, `^RemoveEffect`) never ends the
  Concentration it came from, so Invisible can end on you alone when you attack; the
  player removing it by hand does.
- **The E flag** gives a spell without its own effect card the generic Spell row. A
  non-Concentration spell's effects take that row as their Source, so a shared effect
  for a time (Darkvision's 8 hours) goes when the row does. Instantaneous and 1-round
  spells don't set E, and a Concentration spell needs no row beyond its Concentration
  (Entangle).
- **Effects someone else cast on you** (Bane, Heroism from an ally) are hand-added
  cards. A number they need (the caster's modifier) is a `setup` row with
  `^AskNumber`: setup rows open when the player adds the card.

### K.2 Expiry idioms

| Rules text | Idiom |
|---|---|
| "until the start of your next turn", "1 round" | `turn.start: ^RemoveSelf`, and `combat.end` too, so it can't outlast a combat you took no turn in |
| "until the end of your next turn" | a flag set at `turn.start`; `turn.end` removes when the flag is set |
| "1 minute" (not concentration) | `combat.end` offers removal: `"Remove X?" "Remove" "Keep" ^Confirm [ ^RemoveSelf ] ?` |
| "10 minutes", "1 hour" | removed at the next rest (`shortrest.end` and `longrest.end: ^RemoveSelf`), or by hand |
| "8 hours", "24 hours" | removed at the next long rest (`longrest.end: ^RemoveSelf`), or by hand |
| longer ("Until dispelled", days) | by hand |
| a `many` group that all ends at once | the oldest removes the group: `"X" ^HasEffect "X" ^RemoveEffect` |
| "until you finish a long/short rest" | `longrest.end` / `shortrest.end` |
| "once per turn" | a `turn` pool: `used: pool [1] turn`. It refills when your turn starts and when combat ends; on other creatures' turns, or out of combat, the player corrects it by Edit |

The generic Spell row follows this table by its spell's `duration`, by itself: the
card's own `duration`. A spell that lasts longer when upcast (Magic Circle, Planar
Binding) leaves `E` off and adds its own row, expiring by the duration its cast level
gives. Concentration ends at the long rest's end.

### K.3 Things to avoid

- Duplicating a shared effect card.
- Menus or questions in `onadd`.
- Absolute stat sets without restoring.
- Giving an offer the same label as an engine entry in the same list (two "Fire
  Bolt" rows in the Magic list). Offers with the same label collapse to one; an attack
  offer named for its spell sits in a different list, so it's fine.
- Rolling your own crit doubling: the engine doubles damage dice on a crit.

---

# Part III. Patterns

Each pattern below is checked against its stack contract.

**Spell attack cantrip (Fire Bolt):**
```
=S Fire Bolt
level: 0
school: Evocation
time: Action
range: 120 ft
duration: Inst
flags: VS
attack.list, prepared: { { "Fire Bolt" {"spell" "Fire Bolt"} 0 1 } }
onuse: _ "Fire Bolt" "ranged" CantripBonus 10 0 "Fire" ^SpellAttack _
```

**Save-for-half spell (Fireball):** see §A.

**Self buff with its own effect (Shield):**
```
=S Shield
level: 1
school: Abjuration
time: Reaction
range: Self
duration: 1 round
flags: VS
onuse: _ 0 "Shield" ^AddDependent

<description>

=E Shield
onadd: ACBonus 5 + "ACBonus" ^SetStat
onremove: ACBonus 5 - "ACBonus" ^SetStat
turn.start: ^RemoveSelf
combat.end: ^RemoveSelf
damage.before: "DamageType" ^Ask "Force" = [ _ "Shield: is this Magic Missile?" "Yes" "No"
  ^Confirm [ 0 ^Immune 0 ] ? 0 ] ? _ 0

You have +5 AC until the start of your next turn, and take no damage from Magic Missile.
```

**Ally-targetable buff (Mage Armor).** The target question goes in `onuse`, since
the slot is spent whatever the target. A question whose answer can cancel the cast
goes in `cast.before` instead, and hands its answer on with `^SetContext`. A buff on
several targets (Bless, Aid) asks "Are you one of the targets?" the same way: yes adds
its effect, no adds the generic Spell row.
```
=S Mage Armor
level: 1
school: Abjuration
time: Action
range: Touch
duration: 8 hr
flags: VS
material: a piece of cured leather
classes: Sorcerer Wizard
onuse: _ "Cast on yourself?" "You" "Other" ^Confirm
  0 = [ "Mage Armor" "Spell" ^AddDependent ] ?
  0 "Mage Armor" ^AddDependent

=E Mage Armor
state: { on: 0 }
onadd: ArmorType 0 = [ ArmorBase 3 + "ArmorBase" ^SetStat 1 "on" ^SetState ] ?
onremove: "on" ^GetState [ ArmorBase 3 - "ArmorBase" ^SetStat ] ?
equip.after: _ _ ArmorType 0 > [ ^RemoveSelf ] ?
longrest.end: ^RemoveSelf
```

**Mandatory roll buff (Bless):**
```
=E Bless
policy: many
roll.before: "Kind" ^Context : "Attack" = \ : "Save" = \ "DeathSave" = | |
  [ 1 4 0 0 ^AddDice ] ?
```

**Condition with a dependent and Disadvantage (Restrained):**
```
=E Restrained
category: Conditions
policy: many
onadd: 0 "Can't Move" ^AddDependent
roll.before: "Kind" ^Context "Attack" =
  "Kind" ^Context "Save" = "Ability" ^Context "DEX" = & |
  [ "Disadvantage" ^SetFlag ] ?
```

**Auto-fail reminder (Paralyzed):**
```
onadd: 0 "Incapacitated" ^AddDependent  0 "Can't Move" ^AddDependent
roll.before: "Kind" ^Context "Save" =
  "Ability" ^Context : "STR" = \ "DEX" = | &
  [ "Paralyzed: STR and DEX saves fail automatically" "Roll anyway" "Fail" ^Confirm
    0 = [ 0 ^EndRoll ] ? ] ?
```

**Condition immunity:**
```
effect.before: _ "Poisoned" = [ "Immune to Poisoned. Add anyway?" "Add" "Immune"
  ^Confirm 0 = [ ^Prevent ] ? ] ?
```

**Resistance from a card (all variants):**
```
damage.before: _ ^Variant ^Resist 0
```

**Feature with uses and a Use:**
```
state: { uses: pool [PB] long }
onuse: 1 "uses" ^Spend 0 = [] ?
  SpellSaveDC "DEX save DC %d; half damage on a success" ^Alert
  CantripBonus 10 0 "Fire" ^DamageRoll _
```

**Optional offer (Lucky):**
```
state: { luck: pool [PB] long }
roll.actions: ^TestDice : # 0 = [ _ {} ] ?
  0 @ "value" ^DieInfo 0 = [ {} ] ?
  "luck" ^Remaining 1 < [ {} ] ?
  "Advantage" ^HasFlag [ {} ] ?
  { { "Lucky" [ 1 "luck" ^Spend _ "Advantage" ^SetFlag ^RollDice ] 0 1 } }
```

**One button, a menu inside (Portent):**
```
state: { d1: 0, d2: 0 }
onadd: 20 ^Rand "d1" ^SetState  20 ^Rand "d2" ^SetState
longrest.end: 20 ^Rand "d1" ^SetState  20 ^Rand "d2" ^SetState
roll.actions: ^TestDice : # 0 = [ _ {} ] ?
  0 @ "value" ^DieInfo 0 > [ {} ] ?
  "d1" ^GetState "d2" ^GetState + 0 = [ {} ] ?
  { { "Portent" [
    { "d1" ^GetState "%d" ^Format  "d2" ^GetState "%d" ^Format } ^Menu
    : 0 < [ _ ] ?
    { "d1" "d2" } \ @
    : ^GetState : 0 = [ _ _ "That foretelling roll is used" ^Alert ] ?
    ( 0 \ ^SetState
    ^TestDice [ ) : ( ^SetDie ] ^Each
    ) _ ^RollDice ] 0 1 } }
```
(A used die reads 0; picking it alerts. The foretold value stays on the aux stack
while `^Each` sets every test d20 to it.)

**Automatic fix on fresh dice (Elemental Adept, the damage type as its variant):**
```
roll.after: "Kind" ^Context "Damage" = "Spell" ^Context 0 = 0 = & 0 = [] ?
  ^Dice [ : "fresh" ^DieInfo \ : "value" ^DieInfo 1 = \ "type" ^DieInfo ^Variant = & & ]
  ^Filter [ 2 ^SetDie ] ^Each
```
A rider on one type checks the dice, since a roll can mix types: "this roll deals
Piercing" is `^Dice [ "type" ^DieInfo "Piercing" = ] ^Filter # 0 >`.

**Recurring damage on other creatures' turns (Cloudkill):**
```
=S Cloudkill
…
flags: VSC
onuse: ( SpellSaveDC "CON save DC %d; half damage on a success" ^Alert
  ) 8 0 "Poison" ^DamageRoll _  0 "Cloudkill" ^AddDependent

=E Cloudkill
state: { origin: {} }
onadd: ^CaptureContext "origin" ^SetState
onuse: "origin" ^GetState [ "CastLevel" ^Context [ : 0 = [ _ 5 ] ? ] .
  SpellSaveDC "CON save DC %d" ^Alert 8 0 "Poison" ^DamageRoll _ ] ^WithContext
```

**Smite cast after a hit (Searing Smite):**
```
roll.actions, prepared: "Kind" ^Context "Damage" = "AttackKind" ^Context "melee" = &
  "Searing Smite" ^Applied 0 = & 0 = [ {} ] ?
  { { "Searing Smite" [ "Searing Smite" ^Cast 0 < [] ? "Searing Smite" ^SetApplied ]
    0 1 } }
onuse: ( "Kind" ^Context "Damage" = [ ) 6 0 "Fire" ^AddDice ] ?
  ) 6 0 "Fire" ^DamageRoll _
```

**Reaction to taking damage (Hellish Rebuke):**
```
damage.after, prepared: _ "Combat" ^Context 0 = [] ?
  "Cast Hellish Rebuke at the attacker?" "Cast" "No" ^Confirm 0 = [] ?
  "Hellish Rebuke" ^Cast _
```

**Picks (a background):** the slot holds the picked values; the row reverts the old
stats, asks again with the old picks checked, stores the answer and applies it.
```
state: { skills: {}, asi: {} }
setup: {
  { "Skills" [
      { "skills" ^GetState [1] ^Each } ^RevertStats
      { "Choose Skills" {{"ArcanaProf" "Arcana"} {"HistoryProf" "History"}} 2 "skills" ^GetState ^Choose
        : "skills" ^SetState [1] ^Each } ^ApplyStats 1
    ] 0 1 {"skills"} }
  { "Ability Scores" [
      "asi" ^GetState ^RevertStats
      {"CON" "INT" "WIS"} 3 2 20 "asi" ^GetState ^AbilityBumps
      : "asi" ^SetState ^ApplyStats 1
    ] 0 1 {"asi"} } }
onremove: { "skills" ^GetState [1] ^Each } ^RevertStats  "asi" ^GetState ^RevertStats
```
Fixed proficiencies need no row: `onadd: {"CalligraphersSuppliesProf" 1} ^ApplyStats`,
reverted the same way in `onremove`.

**Ability increase feat:** `{"STR" "DEX"} 1 1 20 "asi" ^GetState ^AbilityBumps`. Ability
Score Improvement: `{"STR" "DEX" "CON" "INT" "WIS" "CHA"} 2 2 20`. Epic Boons: cap 30.
Options that depend on current scores are filtered first:
`{"INT" "WIS" "CHA"} [ ^GetStat 12 > ] ^Filter` (13 or higher).

**Weapon, armor, potion:**
```
=I Longsword
category: Weapons
weapon: 1d8 Slashing martial versatile(1d10)
price: 15

=I Chain Mail
category: Armor
flags: wearable
armor: heavy 16 str 13 stealth
price: 75

=I Potion of Healing
category: Magical
policy: many
price: 50
time: Bonus Action
onuse: 2 4 2 0 ^HealRoll 0 < [ 0 ] ? 1
```

**Magic weapon with a special attack, gated on "this weapon":**
```
roll.actions, attuned: "Kind" ^Context "Damage" = "Weapon" ^Context ^Self = &
  0 = [ {} ] ?
  { { "Vampiric Strike" [ … ] 0 1 } }
```

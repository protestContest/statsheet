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

**Play the scene out first.** What does the DM say, what is the player thinking, what
do they open? A player meets a rule in one of two mindsets:

- **Instructed:** the DM says do something ("make a DEX save", "take 14 fire"). The
  player opens that flow and nothing else, so everything that applies must surface in
  it: a modifier, a question, a reminder at the right step.
- **Looking for options:** "Does a 14 hit you?", "it's your turn", "you took damage".
  The player looks where options gather: Defend, the turn's Action, Bonus Action and
  React lists, a roll's offers. Put your option there.

**Count the presses.** A prompt must usually matter when it appears. Skip it when the
next step is obvious to the player (removing Paralyzed after passing its save), or
when the card's own effect keeps the player from starting the flow at all (whoever cast
Feather Fall never enters falling damage). Prefer what costs nothing: an automatic
change, a line or offer in the dialog already open, an entry in a list, a widget.

**Any alert should be earned.** An alert or confirm is never there for something
obvious.

- **What earns one:** something the player must act on now and can't see elsewhere.
  That is a DC or number to tell the DM, or a rule the table must apply right now that
  the sheet doesn't track.
- **Never narrate a visible change** ("You gain X", "X ends", "your Concentration
  ends"), restate the card just used, or confirm the choice just made.
- **Prevent errors rather than alerting after them.** Dim the entry (`enabled` 0, or a
  dimmed `^Menu` or `^Choose` entry) rather than showing "You have no Hit Point Dice
  left". A card's own Use can't be dimmed: when it can't run, it alerts why, tersely,
  rather than doing nothing.
- **No confirm on visible, reversible state.** Heroic Inspiration's Use just toggles
  its checkbox.
- **What stays is terse:** fragments rather than sentences ("CON save DC 15; fail:
  Blinded"), within the room its surface has (§E.10).
- **No alerts during a level-up or a rest** (`levelup.*`, `…rest.start`, `…rest.end`)
  unless the player must act on it right then. What a rest or level does goes in its
  checklist: an info row (`enabled` 0) under Passive effects, or a row to choose from.
  A gain that can't happen (Heroic Inspiration you already hold) just doesn't.

Each card reaches the highest **tier** its rules text allows:

| Tier | Meaning | Example |
|---|---|---|
| **Automate** | the app performs the mechanic | Bless adds 1d4 to your attack rolls and saves |
| **Assist** | the app computes, rolls or prompts; the table decides | Fireball asks for the save, rolls 8d6 Fire and gives both results |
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
3. **Pick the hook** (Part II §G) by *when* the rule applies at the table, and gate it
   on context (§F). "When you're hit" is Defend (`defend.list`), not damage; "when you
   pass the save" is the verdict (`roll.verdict`); "when you take damage" is
   `damage.before` if it changes the damage, `damage.after` if it responds to it.
4. **Mandatory → automatic; optional ("you can") → an offer.** Optional but always
   beneficial (Elemental Adept's 1s → 2s) → automatic. Mandatory but only the table
   knows if it applies: a **penalty** (Frightened "while the source is in sight",
   Grappled "a target other than the grappler") → a question at that moment
   (`^Confirm`, or a shared question), never an offer, since an optional button for a
   penalty gets forgotten; a **benefit** → applied automatically when it nearly always
   holds (Invisible's Advantage: the player unticks it against the rare foe who sees
   them, "Set by" says why), or an offer on the roll it applies to when only the table
   knows (Hunter's Mark's d6 "against your quarry", Vex's Advantage).
   - **A "can't" the engine doesn't enforce** (Slow's "can't take Reactions", "an
     action or a Bonus Action, not both") stays in the effect's text on the Effects
     page, never a row in Defend or the turn lists, and never faked by spending a
     resource.
   - **A rule acting on what the sheet doesn't hold** (the turn order, another
     creature's numbers: Alert's Initiative swap) is a reminder at that moment (a note
     in the initiative roll's info line, `^RollNote`), not a simulation the player types numbers into.
   - **A benefit on saves against a condition** (Dwarf's Advantage against Poisoned):
     automatic when the save's `SaveCondition` is already set up the chain (a repeat
     save sets it), otherwise an offer on the save; no question on every save.
   - **"Once per turn" that applies on other creatures' turns too** (Portent) can't be
     tracked, since the app sees only your turns: say it in the offer's detail. A `turn`
     pool is for limits within your own turn.
   - **"While X"** is checked in each hook (`Speed 0 >`): the card skips applying
     while X doesn't hold, and stays, since X can hold again.
   - **"You lose this if X"** ends the card: each hook checks X, and when it holds the
     card removes itself (`^RemoveSelf`) instead of applying (Dodging's DEX-save hook
     finding you Incapacitated). A list hook (`defend.list`) just returns `{}`: lists
     are built, not acted on. Nothing fires when a stat like Speed changes, so the hooks
     are where X gets noticed.
5. **Use deltas and counters for stats;** reverse everything in `onremove`.
6. **Use pools for limited uses, `setup` rows for picks.** Never put a menu in `onadd`.
7. **Check every stack contract on every path,** including every guard.
8. **Use the shared effect cards** (§J) instead of inventing duplicates. You may add
   companion cards in the same file when a spell, item or feature needs its own
   effect; give each a unique name.
9. **Play each prompt out** against the two mindsets above: does it appear where the
   player is, and does it usually matter when it does?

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
classes: Sorcerer Wizard
onuse: "DEX" SpellSaveDC ^SaveNote 5 + 6 0 "Fire" ^DamageRoll
  : 0 < [ _ ] ?
  : 2 / "DC Fail: %d damage\n\nDC Pass: %d damage" ^Alert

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
| `+` `-` `*` `/` `%` | `a b -- a∘b` (integer division; by zero gives 0) | `:` | `a -- a a` |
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
| the indices of a value in a list (`-- {i …}`) | `{ 10 [] ^Times } [ {"Cantrip" "Level 1" …} \ @ ^Variant = ] ^Filter`: the indices whose element matches |
| values on the stack inside `{ … }` | code inside a list's braces can't see what was pushed before the `{`: carry it with the aux stack (the next row) |
| `^Choose` options from values labelled by their own name (`list -- options`) | `( { ) [ ( { ) : } ] ^Each }`: the aux stack carries a value past `{`, so it lands inside the list |
| keep the list items that pass a test | `{"INT" "WIS" "CHA"} [ ^GetStat 12 > ] ^Filter` |
| a list built conditionally | `{ [ Level 4 < [ "INT" ] ? ] . "WIS" }`: a list collects whatever the code between its braces pushes, so a called guard adds an item or nothing |
| a stat by computed name | pick it from a list of literal names: `{"SaveSTR" "SaveDEX" "SaveCON" "SaveINT" "SaveWIS" "SaveCHA"} i @ ^GetStat`. Never build a stat name with `^Format`; spell slots have their own verbs (§H.9) |
| the slot levels with a slot left (`-- list`) | `{ MaxSpellLevel [ 1 + ] ^Times } [ ^SlotsLeft 0 > ] ^Filter` |
| a cast level with a fallback for hand-added effects | `"CastLevel" ^Context [ : 0 = [ _ 3 ] ? ] .` (3 = the spell's base level) |

### B.5 Text

- `^Alert`, `^Remind`, `^Confirm` and `^Format` take a format string with `%d` (a number), `%+d`
  (a signed number, "+3") and `%s` (a string hash). **Arguments fill placeholders in push order:** the first value
  pushed fills the first placeholder.
  ```
  PB SpellSaveDC "Up to %d creatures, DC %d" ^Alert
  ```
  shows "Up to 3 creatures, DC 15".
- `\n` in a format string is a line break.
- Any string you write becomes displayable automatically.

## C. Attribute keys

### C.1 All cards

| Key | Value | Meaning |
|---|---|---|
| `category` | word(s) | grouping in pickers and the detail header. Items: `Weapons`, `Armor`, `Adventuring Gear`, `Tools`, `Consumable`, `Containers`, `Magical`, `Treasure` (gems, art objects, trade goods: they sell at full price, everything else at half). Features: `Class`, `Background`, `Species` (these drive the creation pickers); a class's features, the class's name (`Wizard`); `Origin Feats`, `General Feats`, `Epic Boons`; `Rules` (a core rule every character has, never displayed: it acts only inside the flows). Effects: `Conditions`, `Combat` (cover, Dodging, Hidden, Concentration), `Senses` (Darkvision, Blindsight, Tremorsense, Truesight), `Spell Effects`, `Feature Effects`, `Item Effects` (what a spell, feature or item puts on the character; these are companions of that card), `Other`. Spells: none |
| `policy` | `unique` / `many` | what happens when the card is added while an instance exists; features and effects only (items stack by their state, §D.2) |
| `variants` | list of strings | the variants a picker offers: `{"Drow" "High Elf" "Wood Elf"}`. Code may add any variant |
| `variant` | string | a preselected variant, one of the card's `variants`: the instance takes it when this card itself is assigned, with no picker. A tag the DM hands out as "Resistance (Fire)" is the Resistance card with `variant: Fire` |
| `viewdef` | code `-- views…` | the instance's widget row (§H.14), built when the row is and again whenever the instance's state changes, so a `^Label` of a state value stays current. Most cards need none |
| `state` | `{ name: type, … }` | private slots (§D.1) |

### C.2 Code attributes (all kinds)

| Key | Runs | Contract |
|---|---|---|
| `onadd` | the instance is created | `--` |
| `onremove` | the instance is removed. **Its last word:** nothing else of the card runs afterward | `--` |
| `onuse` | the card's verb (Use) | feature, effect: `-- done` (1 went ahead, 0 backed out). Item: `-- consumed` (1 = one unit used up: a stack loses one, a single item is removed; 0 used, kept; -1 backed out, which spends nothing). Spell: `level --`, the cast resolving at its effective level; a spell with no `onuse` still casts and pays (the description is the reminder). `onuse` takes no scope: an item that needs holding checks `^Equipped` itself |
| `onedit` | the player corrects the card (Edit) | `--` |
| `onequip` / `onunequip` | an item is equipped / unequipped | `--` |
| `onattune` / `onunattune` | the attuned window opens / closes (§G.1) | `--` |

Removing an item closes its windows first (`onunattune`, then `onunequip`), then runs
`onremove`, so what a window added comes off in that window's closing hook alone. A
bonus while attuned:
```
onattune: ACBonus 1 + "ACBonus" ^SetStat  SaveBonus 1 + "SaveBonus" ^SetStat
onunattune: ACBonus 1 - "ACBonus" ^SetStat  SaveBonus 1 - "SaveBonus" ^SetStat
```
| `prereq` | feats: may the character take it? (pickers dim feats that fail; Add Feature lets the player take one anyway, after a confirm) | `-- 0/1` |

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
| `time` | a time (below): `Action`, `Bonus`, `React`, or a length: `1 min`, `10 min`, `1 hr`, `8 hr`, `12 hr`, `24 hr`. A Reaction's trigger is prose in the description |
| `classes` | class names: `Cleric Wizard` (the class spell lists it's on) |
| `range` | `Self`, `Touch`, `Sight`, `Inf` (any distance the description allows: Sending, Telepathy, Dream), or an integer and a unit, `in`, `ft` or `mi`: `30 ft`, `1 mi`, `500 mi`. The packer refuses anything else; the app shows it as written |
| `duration` | a time (below): `Inst` (instantaneous), `Inf` (until dispelled, or a duration the rules leave special, Creation's), or a length: `1 rnd`, `6 rnd`, `1 min`, `10 min`, `1 hr`, `8 hr`, `24 hr`, `7 day` |

**A time** (`time` and `duration` alike) is one of the keywords `Action`, `Bonus`,
`React`, `Inst`, `Inf`, or **a length**: a positive integer, a space and one unit:
`sec`, `rnd` (a round, 6 seconds; below a minute only: `6 rnd`, never `10 rnd`),
`min`, `hr`, `day`, never plural (`7 min`, `3 hr`, `10 day`). The packer refuses anything else. A card passes the same keywords
to verbs and compares them in context fields (`"Bonus" ^SpendTime`). `text ^Rounds` reads any length in rounds (§H.7); it's how a card compares
lengths, since the expiry rules go by length (§K.2), not by the exact text.
| `flags` | letters: `V` verbal, `S` somatic, `C` concentration, `R` ritual (the engine offers a ritual cast while prepared, out of combat), `E` leaves the generic Spell row. `M` isn't written: the packer sets it from `material`, so only a spell with a priced material shows it |
| `material` | the priced material components, those worth 1 GP or more (a component with no cost isn't written): each `name price [consumed]`. `name` is an item name or tag (`Holy Symbol`, `Diamond`); `price` the least GP it must be worth; `consumed` when the spell uses it up. Parts separated by commas are all needed, each its own item (`Diamond 300 consumed, Ruby Dust 100`; Warding Bond's two rings: `Platinum Ring 50, Platinum Ring 50`); `or` separates a part's alternatives (`Jewel 1000 or Pearl 1000`). `material: Holy Symbol 5`, `material: Diamond 300 consumed`. It sets the `M` flag, and the detail shows it ("Material: Diamond worth 300+ GP (consumed)"). A name (no article: `Holy Symbol`, not `a Holy Symbol`) runs up to its number and matches item names and tags whatever their case. Checked when casting (below), ritual casts included |

- **`time`** puts the spell in the turn's Action, Bonus Action or React lists
  automatically.
- **`material`** is checked by the casting gate. An item qualifies for a part when
  its name or one of its `tags` matches one of the part's alternatives and its price
  is at least that alternative's; each part needs its own item. Parts with nothing
  carried are listed in one confirm ("No Holy Symbol worth 5+ GP. Cast anyway?").
  Consumed: a menu of the qualifying items you carry, with their prices, plus [Skip];
  picking one removes it once the cast is paid. Not consumed: carrying one casts with
  no prompt. Either can be skipped, and the `NoMaterial` mark (a scroll) skips both. Every costly component has an item card (Diamond,
  Pearl…), and each form a spell names has one or is a tag ("Diamond Dust"): name the
  item the player would carry, the priced part of a compound ("salt and powdered silver
  worth 100+ GP": `Powdered Silver 100 consumed`).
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
| `level` | the level it's granted at, one number (`level: 2`): it arrives when the character reaches it. Whether the character has it at all is up to the card that grants it (§H.6 `^GrantFeature`). Without `level`, a feature is granted at its parent's level (a feat picked at level 8 is a level-8 feature). A choice that recurs at several levels is the card's own `levelup.rows` row, not a feature granted at each (§G.9) |
| `pinned` | `1`: pinned to the top of the Features page by default (features used outright) |
| `abilities` | class cards: the standard-array seed `{STR DEX CON INT WIS CHA}` |
| `prereq` | §C.2 |

Species and backgrounds are features (`category: Species` / `Background`). Their
traits are code on that card, or features/effects it grants.

### C.5 Items

| Key | Value |
|---|---|
| `flags` | words: `wearable` (armor, shields, clothing, jewelry: must be equipped to work), `holdable` (used while held: wands, staffs, holy symbols), `attunable`, `container`. Stacking is `policy: many` (§D.2); a `container` is never `many` |
| `time` | `Action` (default), `Bonus`, `React` (any other value is `Action`): which turn list shows the item's Use, and what it spends in combat, from whichever list or menu it's used. **Each item instance keeps its own,** set from this when added; `time ^SetTime` changes Self's (a Spell Scroll's setup row: `"spell" ^GetState "time" ^SpellInfo ^SetTime`, so a Healing Word scroll is a Bonus Action item) |
| `price` | the default price in whole Gold: one number, or a list with one per entry of `variants`, in order (`variants: {"Bagpipes" "Drum" "Lute"}`, `price: 30 6 35`), when the variants cost different amounts; a plain copy costs the first listed price. **Each item instance keeps its own price**, set from this when added and editable (a 50 GP diamond and a 300 GP one), read with `"price" ^ItemInfo`; leave it out for an item that isn't sold (Goodberry). Under 1 GP: round to the nearest GP, minimum 1. Magic items: the 2024 rarity price (common 100, uncommon 400, rare 4000, very rare 40000, legendary 200000; consumables half) |
| `tags` | `{"Holy Symbol"}`: what else the item counts as, for a spell's `material` (an Amulet, Emblem or Reliquary is a Holy Symbol; so is the Holy Symbol of Ravenkind) |
| `contains` | `{ "Name" n "Name" … }`: a container's starting contents, or a pack's items (added in its place, the rest going into the first container it lists). A count after a name is its quantity (default 1): `"Oil" 2`. `"Gold" n` adds Gold. Names must be existing item card names |
| `weapon` | §E.6 |
| `armor` | §E.7 |
| `tool` | §E.8 |

- **Weapons** need no flags: every carried weapon appears in the attack list (carrying is enough; holding is the table's). Identical weapons stack into one row (two Daggers: "Dagger ×2"); a variant stacks apart (§D.2). A weapon without `ranged(N/M)` is melee.
- **`container`:** other items can be put inside (Put item in / Take out).

### C.6 Effects

| Key | Value |
|---|---|
| `duration` | a time (§C.3): how long the effect lasts. It sets the effect's ttl, which counts down in combat and at rests and ends it (model.md "Durations"), and the row shows the time left on the right when the card has no `viewdef`. A spell's own effects take the cast's duration instead (an upcast's) |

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
  (§H.2); proficiency picks are granted with `^GainProf` and taken back with
  `^LoseProf` (§I.1). Pattern: §III, "Picks".
- **Expendable values are remembered, not zeroed.** A card that keeps specific values
  to spend (Portent's foretelling rolls) keeps each value and a used flag beside it
  (`state: { d1: 0, d1used: 0, … }`), shows it with `^Spent` (struck through once
  used), and clears both when they renew. Spending sets the flag; the number stays,
  so the player can still read what it was.
- **Plain state the player may need to fix needs an `onedit`** (scratch values set and
  cleared within one hook don't).
- **A `setup` slot holding 0 counts as unset.** A value that can be 0 (a caster's
  modifier) goes in as a one-element list, `{n}`, read back with `0 @`.
- **The item you're wearing or holding** isn't a trap: a card that needs it (Shield
  Master's shield) stores it in `equip.after` (`item equipped --`) when
  `"category" ^ItemInfo` matches, and reads it with `^ItemInfo` later.

### D.2 Policy

| Policy | Keyed by | Behavior | Use for |
|---|---|---|---|
| `unique` (default) | name | one instance; adding again ends the old one (`onremove`, dependents) and adds the new one, any variant | features, singleton effects, Concentration, Cover, Contingency, recast buffs (Aid, Armor of Agathys) |
| `many` | — | every add is a new instance | anything several sources can impose: **conditions**, Bless, Bane, Resistance and senses, Glyph of Warding, repeatable feats. Not a count of one thing: Exhaustion is one `unique` instance holding its level |

**Items take no `policy`:** stacking comes from the card. An item with no `state`
and no `onadd`/`onremove` stacks with its identical copies into one row with a count
(daggers, ammunition, torches, potions, empty containers); one with state (a wand's
charges) gets its own row each time. A stack is one name and variant: Arrows and Bolts
stack apart, and so do a Dagger and a Dagger +1 (model.md "Items stack").

**Only one instance of a (name, variant) group reacts to the rules hooks** (rolls,
damage, casting, effects, equipment, the lists). Among several instances of the same
effect (two Bless casters, Incapacitated from Paralyzed and from Stunned), the oldest
one's hooks fire; the rest are inert until it goes. The reacting instance is picked once
per firing. Only instances whose scope is open count (the oldest *equipped* Shield).
**Time-based hooks run for every instance** (`turn.start`, `turn.end`, `combat.start`,
`combat.end`, `shortrest.start`/`.end`, `longrest.start`/`.end`), as lifecycle code
(`onadd`/`onremove`) does: each Bane from two casters counts down its own minute. So
stat changes on `many` effects use counters, and a reminder in a time-based hook is a
`^Remind` (once per card per firing). The Effects page stacks the group into one row
with a count ("Poisoned ×2"); `name ^HasEffect` returns the count.

### D.3 Variants

A variant is a string naming which version an instance is: `Resistance (Fire)`,
`Elf (Wood Elf)`. Variant 0 means none (on Resistance, Immunity and
Vulnerability, all damage). Read it with `^Variant`;
pick it in a `setup` row with `^SetVariant`; add a variant with
`"Fire" "Resistance" ^AddEffect`. It is the main way to pass one value from the code
that adds an effect to the effect (a cast-time choice; more values go through the cast's
context, §F.3):

```
onuse: _ "Enlarge or Reduce?" {"Enlarge" "Reduce"} ^Menu : 0 < [ _ ] ?
  {"Enlarge" "Reduce"} \ @ "Enlarge/Reduce" ^AddDependent
```

## E. Data structures

### E.1 Lists

`{ a b c }` is a list. Lists can nest. Read with `@`, length with `#`. Lists are
temporary; `^SetState` stores a copy of a list's values.

### E.2 Offers

Every list hook (§G) returns a **list of offers**, possibly `{}`, except `turn.rows`
and the `spells.` hooks, whose shapes are in their rows:

```
{ label action detail enabled }
```

| Field | Value |
|---|---|
| `label` | button or menu text: a string (a literal or a `^Format` result), as short as its surface needs (§E.10). **Same-label offers collapse** to one, so give companion offers labels distinct from their spell ("Witch Bolt: arc", not "Witch Bolt") |
| `action` | a quote run when picked; its contract depends on the hook (§G). In `attack.list` it may instead be an attack record (§E.5) |
| `detail` | dim right-column text (a string), or 0 |
| `enabled` | optional, default 1; 0 shows the offer dimmed and unselectable: an entry that can't be taken right now (a Luck Point with none left). Rows are never reminders, except a rest's **info rows** (§E.3) |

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
  picked yet) shows nothing. **A detail is a value, as short as it can be, never a
  sentence:** the pick
  ("INT", "Fire"), a count ("1/2"), or nothing. What a row can do or why it's dimmed
  belongs in its dialog or its card detail, not "Up to 1 slot levels" or "Used until a
  Long Rest".
- Slots in `shortrest.rows` / `longrest.rows` are cleared at each `.start`; `levelup.rows`' never are (each level has its own). A row's slots
  are declared in `state`. A row gated on what it spends (Arcane Recovery's use) keeps a
  slot set, so it stays shown, checked; a one-time benefit a row arms uses values (1
  ready, 2 used) so the row stays checked.
- **A rest row acts at once:** backing out of the rest keeps what it did. Card rows come
  before the engine's (Spend Hit Dice), so a meal cooked first counts for the dice.
- **Made during a long rest, lasting until the next** (Chef's treats): a slot set by the
  row; `longrest.end` removes the old ones only when the slot isn't set.
- **Info rows in a rest** (`enabled` 0, `{}` slots) go under the rest checklist's
  **Passive effects** node, beside the engine's own lines (HP and Hit Dice, slots,
  temporary HP, uses coming back). A card whose `…rest.end` ends or changes something
  says so there: `longrest.rows: { { "Concentration (Bless) ends" [ 0 ] 0 0 {} } }`. The
  engine can't tell what your `…rest.end` code will do, so the card states it.
  **Keep the label short:** what happens, in a few words, with no feature name or rule
  in front of it ("Gain Heroic Inspiration", not "Resourceful: you gain Heroic
  Inspiration"; "New Portent rolls"). The row's card detail ([Select]) has the rest.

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
| weapon | `{"weapon" item ability kind {num die type} …}` | `^PickAttack` returns it; edit and pass to `^Attack`. A stored item that has left the inventory reads 0 from `^ItemInfo`: check before building a record from it |
| attack | `{"attack" name kind toHit {num die mod type} …}` | any other attack: natural weapons, a spell effect's repeat attack, an item's special attack |
| spell | `{"spell" "Name"}` | an `attack.list` offer that casts the spell as the spellbook does (slot menu and all; its `onuse` makes the attack) |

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
weapon: 1d4 Piercing simple finesse light thrown(20/60) mastery(nick)
```

| Part | Values |
|---|---|
| dice | `NdM`, or a flat number (`1`: no die; the ability modifier still adds) |
| type | a damage type |
| category | `simple`, `martial`, `improvised`: proficiency is the weapon's own `Weapon` row or its category's (`"Simple Weapons"`, `"Martial Weapons"`, `"Improvised Weapons"`, which Tavern Brawler gives; §I.1) |
| properties | `finesse`, `light`, `heavy`, `two-handed`, `reach`, `loading`, `ammunition`, `versatile(NdM)`, `thrown(N/M)`, `ranged(N/M)`. A ranged weapon you throw (Dart) is `ranged(20/60) thrown`: no melee entry, and `"thrown" ^ItemInfo` reads its range |
| mastery | `mastery(name)`: the weapon's mastery property, one of `cleave` `graze` `nick` `push` `sap` `slow` `topple` `vex` (any case; `"mastery" ^ItemInfo` reads it capitalized, `"Nick"`) |

The engine builds the attack-list entries (one per grip for `versatile`, a ranged
entry for `thrown`) and applies: proficiency (PB only if proficient), the default
ability (STR melee, thrown melee weapons too; DEX ranged; the better for finesse), `heavy`
(Disadvantage with STR or DEX under 13), the magic bonus, and the attack context fields.
**Core weapon rules beyond that are cards** that `Character` grants (§J): the Light
property's extra attack and the mastery properties. They read the attack's weapon
(`"Weapon" ^Context`), its data (`"light"`, `"mastery"`, `"mastered"` `^ItemInfo`),
and act on the verdict (`roll.verdict`). `two-handed`,
`loading`, `reach` and ammunition stay prose. One suit of armor and one shield at a
time are the engine's: equipping a second is refused. Cards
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
score, and the untrained-armor effect. Equipping armor you aren't trained with, or
whose STR you lack, confirms first and says what it costs ("Plate: not trained
(Disadvantage on STR and DEX tests; casting warns). Needs STR 15 (−10 Speed). Equip
anyway?"). Armor and shields also take `flags: wearable`.

### E.8 `tool:` grammar

```
tool: DEX {"Write text with impressive flourishes" 15} {"Forge a document" 20}
```

The ability, then Utilize entries `{label DC}`. The engine gives the item a Use that
offers the entries and rolls the check (PB with the tool's `Tool` row, §I.1). A tool
with variants (Gaming Set: Dice, Dragonchess Set, Playing Cards, Three-Dragon Ante
Set; Musical Instrument: Lute, …) reads its variant's row (`"Lute"`, or the card's,
`"Musical Instrument"`: the fixed parent), and its check's `Skill` field is the
variant's name (`"Dice"`). Owning
the tool is enough to use it; tools aren't `holdable`. Ammunition is one card with variants (Arrows, Bolts, Firearm Bullets,
Needles, Sling Bullets), stateless, so each kind stacks; one unit is the bundle
it's sold in. Magic ammunition is its own card with the same variants (Ammunition +1),
a reminder: the attack doesn't add its bonus.

### E.9 Spell references

A spell is referred to by its **name hash** (`"Fire Bolt"`). Spell ids and name hashes
are the same thing.

### E.10 Where text shows

The screen is 240 px wide, in Geneva: 4.8 px a character on average (lowercase 5, `i l`
and space 3, digits 6, `m w M W` 8). "Chars" below is that average; plan on fewer for
capitals and digits. Every surface has one job: a **button** or **menu item** is
something to press, a **row** is something to pick or a state to read, and **rules to
read** go in the roll's info line, the effect's text (Effects page) or the card detail
([Select]).

| Surface | Shape | Room | Chars | Past it |
|---|---|---|---|---|
| Roll dialog title | title bar | 234 px | 48 | runs over the frame |
| Roll info line (`^RollNote`, the DC) | wrapped text under the title | 220 px a line: **1 line** on a check, save or attack (", DC 15" included), 3 on the others | 45 a line | the last line that fits ends in "..." |
| Roll buttons (`roll.actions`) | buttons in one row, 8 px apart, 222 px in all | each `max(44, label + 14)` px; beside Pass and Fail (96 px) one button fits a 104 px label, two fit 41 px each; beside Roll or OK (44 px), one 156 px, two 67 px each | 21 alone, 8 for two | **every** offer collapses into one "Use Feature" button that opens a menu |
| Roll, OK, Pass, Fail, Hit, Miss | buttons | 44 px | — | — |
| Menus: Defend, the Action, Bonus Action and React lists, the attack list, `cast.methods`, `^Menu`, "Use Feature" | menu items: label, then the detail right-aligned | label + 10 + detail ≤ 199 px (194 when it scrolls) | 36 together | the label ends in "..." (at most 36 characters show); the **detail is never cut**, so a long one squeezes the label |
| Menu title | title bar | 199 px | 40 | the box widens to 224 px, then runs over |
| Combat page rail: the turn's rows, `turn.rows` | rows: label, then the value | the rail is fitted to its widest row, at most 130 px | 23 for a `turn.rows` label | the label ends in "..." |
| Combat page lists: Action, Bonus Action, Defend, React beside the rail | rows: label, then the detail right-aligned | label + 10 + detail ≤ about 105 px (the screen less the rail) | 21 together | the label ends in "..."; the detail is never cut |
| Checklists: `setup`, rest and level rows, Passive effects, `^Choose` | rows: label, then the value column right-aligned | label + 10 + value ≤ 185 px (180 when it scrolls), less 6 px a nesting level: a card's rows under its feature have 179 | 37 together | the label ends in "..."; the value is never cut |
| Checklist title | title bar | 208 px | 43 | — |
| Features page row | label, then the `viewdef` widgets | 217 px in all: a checkbox 10, a number 20, a pool `9 × uses + 5`, a fraction or label its text + 8 | 45 less the widgets (a 5-use pool leaves 34) | the label is never cut: it pushes the widgets off the right edge |
| `^Alert` | wrapped text | 200 px a line, 7 lines, 255 characters | 41 a line | lines past 7 are dropped |
| `^Confirm` | wrapped text | 216 px a line, 255 characters | 44 a line | the rest is dropped |

Rules of thumb:
- **A roll button's label is a name, a word or two** ("Lucky", "Portent"): longer
  labels push every offer into "Use Feature".
- **A detail or value is a few characters** ("2/3", "INT", "1d8+3"): it's never cut,
  so a long one hides its label.
- **A note on a check, save or attack shares one line with the DC:** about 35
  characters for all of a roll's notes ("Topple: DC 13 CON save").
- **`enabled` 0 dims something pressable** that can't be pressed now; it is never a way
  to show text (§E.2).

## F. Context

### F.1 Reading

`"Key" ^Context` reads the current execution context: the frame the engine is running,
chained to the flows that are open (a damage roll inside a cast sees the spell). Unset
keys read 0. **Self** is the instance whose code runs; `^GetState`, `^Variant`, the pool
verbs, `^Equipped` and `^Attuned` act on it.

### F.2 Keys

| Key | Set by | Values |
|---|---|---|
| `Kind` | rolls | `"Check"` `"Save"` `"Attack"` `"Damage"` `"Heal"` `"DeathSave"` `"Generic"`; initiative is a `"Check"` with `Skill` `"Initiative"`. A damage roll after an attack is a child of it, so it reads the attack's fields (`Weapon`, `Ability`, `AttackFrom`) and marks |
| `Ability` | checks, saves, attacks; casts (the spell's spellcasting ability) | `"STR"` `"DEX"` `"CON"` `"INT"` `"WIS"` `"CHA"` |
| `Skill` | checks | the skill's name (`"Sleight of Hand"`), `"Initiative"`, a tool's name (its variant's, for a tool with variants), or 0 (a plain check) |
| `DC` | rolls whose DC the app knows | number (10 on a `DeathSave`); 0 when unknown (the DM's) |
| `Attack` | attacks and their damage rolls | the attack's name hash |
| `AttackKind` | attacks and their damage | `"melee"` `"ranged"` (a spell attack's comes from `^SpellAttack`) |
| `AttackType` | attacks and their damage | `"weapon"` `"spell"` `"unarmed"` `"other"` |
| `Weapon` | weapon attacks and their damage | the item instance (compare with `^Self`) |
| `AttackFrom` | attacks and their damage | what the attack is part of: `"Attack"` (the Attack action: the Action list's Attack, Combat → Attack), `"Opportunity"` (React's Opportunity Attack), `"Bonus"` (an entry in the Bonus Action list), or 0 (a card's own attack, a spell) |
| `DamageType` | taking damage | type hash, or 0 for untyped; read it with `"DamageType" ^Ask`, which asks when the caller didn't know it (§G.3). A damage roll has no type of its own: its dice do (`"type" ^DieInfo`) |
| `Target` | heal rolls | `"You"` `"Other"` `"Both"` |
| `HealSource` | heals | set by what started the heal: a cast `"Spell"`, an item's Use `"Item"`, a Hit Die `"HitDie"` (`^SpendHitDie`, rests), anything else `"Feat"` |
| `Spell` | casts, and everything inside them | the spell |
| `CastLevel` | casts | the effective cast level (0 for cantrips) |
| `Duration` | a spell's own `cast.before` | the duration its cast level gives, when longer than its `duration`: any `"N min"` or `"N hr"` (`"4 hr"`); Concentration and the generic Spell row read it when installed, else the spell's `duration` |
| `Stored` | `^Resolve` | 1 |
| `Source` | rolls, casts | the instance that started the roll or cast |
| `Rest` | rests | `"Short"` `"Long"` |
| `Combat` | always | 1 in combat mode, else 0 |
| `ReliesOn` `SaveSource` `SaveCondition` | shared questions | the answers (§G.3) |

### F.3 Writing

Cards don't write the flows' fields, except a spell's `Duration` (§K.2). They can:
- set **marks** (`"key" ^SetApplied`, read with `"key" ^Applied`), which last as long
  as the innermost open roll or cast frame (including one pushed by `^WithContext`);
- answer **shared questions** (`"ReliesOn" ^Ask`);
- **capture and replay a cast:** `^CaptureContext` (in `onadd`) returns the
  **enclosing cast's** fields as a list `{key value …}` (Spell, CastLevel, Ability, Source;
  never roll or attack fields), stored in a plain slot. `"origin" ^GetState [ … ]
  ^WithContext` runs the quote with that frame pushed, sharing the data stack. Use it when an effect makes rolls later that must
  still count as the spell (so Elemental Adept applies to Cloudkill's later damage);
  inside it, `SpellSaveDC`, `SpellAttackMod` and `SpellMod` use the cast's ability.
- **cast with an item's own numbers** (a Spell Scroll's DC and attack bonus): wrap the
  cast in a context holding `SpellSaveDC` and `SpellAttackMod`; inside it those stats
  read the given values. A scroll consumes no material, so it sets the `NoMaterial`
  mark first: `{"SpellSaveDC" 13 "SpellAttackMod" 5} [ "NoMaterial" ^SetApplied
  "spell" ^GetState "level" ^GetState ^CastAt _ ] ^WithContext` (the scroll's level is
  its variant, which its price follows; a setup row picks the spell into state).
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
context. Every `before` stage has an `after`; every `start` an `end`. `roll.verdict`
and `setup` stand alone. Within one firing, cards run oldest first (by when the
instance was added), so a later card sees what an earlier one set (a flag, a mark); an
instance removed earlier in the firing doesn't run, and one added during it waits for
the next.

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
its state starts at its defaults, and it's gone when the cast ends; what it added stays
(its effects have no parent then, and end by their own expiry). A learned spell's state
carries over from cast to cast, so a spell can remember a choice (Spirit Guardians'
damage type), with `onedit` to change it.

For a `holdable` item, **equipped means held**: the `equipped` scope and `^Equipped`.

### G.2 Rolls

| Hook | When | Contract | For |
|---|---|---|---|
| `roll.before` | once, when a roll opens | `--` | **mandatory** modifiers, rules to read (`^RollNote`), reminders that can end the roll, shared questions |
| `roll.actions` | collected whenever the dialog changes | `-- offers`; action `--` | **optional** choices: Portent, Lucky, Heroic Inspiration |
| `roll.after` | after **every** roll step | `--` | automatic fixes on **fresh** dice |
| `save.actions` | another creature saves against you: in `^TargetSave`'s question, and beside `roll.actions` in a damage roll after `^SaveNote` (§K.4) | `-- offers`; action `--` | **optional** choices about their save: Portent replaces its d20 |
| `roll.verdict` | the player picks a verdict | `verdict --` (2 crit, 1 pass or hit, 0 fail or miss) | rules that apply on a pass, a fail, a hit or a miss: a reminder (Circle of Power), state for later (the Light property's extra attack, Vex), a follow-up (Graze's damage on a miss) |

- **Every check and save ends with Pass or Fail,** whether or not the app knows the
  DC: the DM rules, the player presses. A known DC only pre-selects the likely
  verdict. Attacks end with Hit or Miss; initiative and pools (damage, heal, generic)
  end with OK.
- `roll.before` runs once; no double-application guard is needed. `^Prevent` there
  cancels the roll (as if dismissed); `verdict ^EndRoll` ends it with that verdict
  before any dice roll.
- `roll.verdict` runs in the roll's context (Kind, Weapon, Ability…) once the verdict
  is picked, through a reminder's [Fail] (`0 ^EndRoll`) too; not when the roll is
  dismissed or ends with OK. The roll is closing: no roll verbs.
- **A rule to read is a note, not a button:** `"Topple: DC 13 CON save" ^RollNote` in
  `roll.before` adds it to the info line under the title. Keep it short; the line wraps.
- `roll.actions` is pure: build offers, change nothing. Its buttons are always things to
  press, never dimmed reminders. **One button per card**: several
  options go in one offer whose action opens a `^Menu`. Gate each offer on the state of
  the dice it touches (`"value" ^DieInfo` 0 = unrolled).
- `roll.after`: act only on dice whose `"fresh" ^DieInfo` is 1 (dice the player typed in
  are fresh too). A reroll inside `roll.after` is private: `size ^Rand`, then `^SetDie`.
  Dice it adds and rolls (`^AddDice ^RollDice`) and dice it sets (`^SetDie`) don't fire
  `roll.after` again, so an exploding die loops in the card.
- An offer action that **changes this roll** uses roll verbs (§H.8). A **separate test**
  the rules call for may open a nested roll.
- `verdict ^EndRoll` from any roll hook or offer closes the roll with that verdict.
- Advantage and Disadvantage from different cards cancel (no second d20), as the rules say.
- `flag ^SetFlag` records your card as a source of the flag: [Select] on the checkbox
  shows "Set by: Bless". The player can still untick it.
- The roll flow: the roll opens → `roll.before` → the player edits and picks an action
  ("Roll" or an offer) → dice roll → `roll.after` → the player picks a verdict
  (`roll.verdict`) or an offer → close.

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
| `"DamageAttack"` | taking damage | `"Melee"` `"Ranged"` (capitalized, unlike `AttackKind`'s `"melee"`), or 0 (not an attack) |

### G.4 Attacks

| Hook | Contract | For |
|---|---|---|
| `attack.list` | `-- offers`; action `-- done` (runs the attack: 1 went ahead, 0 backed out), or an attack record | attacks: attack spells (`attack.list, prepared:` with `{"spell" "Name"}`), special item attacks, an effect's repeat attack |

An attack: attack roll → Hit/Miss (`roll.verdict`) → damage roll (a child of the
attack's context) → total read to the table. Damage you deal is never applied.

- **The Attack action holds `Attacks` attacks** (§I; Extra Attack raises it). The
  first spends the Action; the rest don't warn until the count is used; the turn's
  Action row shows "Attack 1/2". Grapple and Shove use one. Attacks made this way have
  `AttackFrom` "Attack".
- **An extra attack a rule grants on top** ("one extra attack as a Bonus Action", Nick,
  Thirsting Blade's pact weapon) is the granting card's offer, gated on what it
  recorded at `roll.verdict`: the Light property's card stores the Light weapon an
  `AttackFrom` "Attack" attack used (in combat: `"Combat" ^Context`, so a hit outside a fight
  leaves nothing behind), clears it at `turn.start` and `combat.end`, and while it's
  set offers "Off-hand attack" in `bonusaction.list` (or `attack.list` with Nick)
  with the other Light weapons, the ability modifier left off the damage unless it's
  negative: a mark around the attack, and in `roll.before` on its damage a flat group
  subtracting the modifier when it's positive (a flat group isn't doubled on a crit).
- **What a card's `attack.list` entry is decides how it counts.** A weapon record (a
  reshaped weapon: Shillelagh, True Strike's weapon) or an attack record (Alter Self's
  natural weapons, a thrown flask) is an attack like the engine's own: it uses one of
  the Attack action's `Attacks`, and its `AttackFrom` follows how the attack list was
  opened ("Attack" from the Action list, "Opportunity" from React). A spell record or
  code isn't, and its attacks have `AttackFrom` 0 (Fire Bolt is the Magic action;
  Nick's extra attack is on top). A thrown flask's rider (Alchemist's Fire's Burning)
  acts on its attack's verdict (`roll.verdict`, checking `"Attack" ^Context`).
- **"In place of one of your attacks" without an attack roll** (Breath Weapon) is a
  code entry that calls `^UseAttack` (§H.8): it counts as one of the Attack action's
  attacks, warning as an attack does when it would need the spent Action.

### G.5 Casting

| Hook | Contract | For |
|---|---|---|
| `cast.methods` | `spell -- offers`; action `spell -- level` (pay and return the cast level, or -1 to cancel) | other ways to cast: a feature's free cast, a wand's charges |
| `cast.before` | `spell level --`; `^Prevent` cancels the cast | gates and reminders; setting the `NoConcentration` mark, which (anywhere up the chain) skips installing Concentration and its replacement confirm (a stored spell, Bestow Curse at level 5+) |
| `cast.after` | `spell slotLevel --` (0 when no slot was spent) | reacting to casts: Arcane Ward, Wish Stress |

**Resolve order:** `cast.after` → Concentration and the generic row (E) are installed →
the spell's `onuse` runs. So `onuse` can find its Concentration.

What the engine does for every spell: slot offers and upcasting, ritual casting (out
of combat only; a card's own ritual offer gates on `"Combat" ^Context 0 =` too), the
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
| `damage.after` | `taken --` | Concentration saves, reactions to having been damaged, effects ending at 0 HP |
| `heal.before` | `amount -- delta`; `^Prevent` blocks the heal | Chill Touch, Boon of Fortitude |
| `heal.after` | `healed --` | reacting to being healed |

- **Modify:** after the deltas, Immune makes the damage 0, Resist halves it (rounding
  down), Vulnerable doubles it. Each mark counts once however many cards set it.
- **The player confirms what the cards changed.** When the amount changed, Take Damage
  ends Modify with one confirm listing each change by the card that made it
  ("Resistance (Fire): damage halved", "Heavy Armor Master: −3"), [Take 14][Take 7],
  the changed amount pre-selected. The engine writes those lines; you write nothing.
  A change from a hook that asked its own question (a `^Confirm`, `^Menu` or roll; not
  a shared `^Ask`) counts as confirmed already and isn't listed.
- **Reactions around damage, by when they happen:** one that changes the damage
  (Stone's Endurance) asks in `damage.before`; one to being hit (Shield, Parry) is a
  Defend entry (`defend.list`, §G.8), not a damage hook; one that responds to having
  been damaged (Hellish Rebuke) asks in `damage.after`. Ask only when it could be used:
  in combat, `ReactionUsed` 0, a use or slot left. Spend the reaction with
  `"React" ^SpendTime` (a Reaction spell's `^Cast` spends it already).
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
| `effect.before` | `name variant --`; `^Prevent` vetoes | condition immunity: confirm first. A `unique` effect that accumulates catches its own re-adding here: `_ "Exhaustion" = 0 = [] ?` raise its level, then `^Prevent` (so a second Exhaustion from code, a scan or Add Effect adds a level instead of replacing it) |
| `effect.after` | `name variant --` | reacting to any effect landing on you |
| `equip.before` | `item equipping --` (1 equip, 0 unequip); `^Prevent` vetoes | "You're not trained with Plate. Equip anyway?" |
| `equip.after` | `item equipped --` (`ArmorType` and `WieldingShield` already updated) | Mage Armor ending when armor is donned; an attunable item's "while you wear no armor" (Bracers of Defense): apply in `onattune`, re-check here (scope `attuned`), revert in `onunattune` |

### G.8 Combat and turns

| Hook | Contract | For |
|---|---|---|
| `combat.start` / `combat.end` | `--` | Initiative riders (`combat.start` runs after Begin Combat has cleared the turn state); offering to remove combat-only effects |
| `turn.start` / `turn.end` | `--` | expiry, repeated saves on your turn, per-turn rolls (Blink) |
| `action.list` | `-- offers`; action `-- done` | things that take your Action (not spells: they come from `time:`) |
| `bonusaction.list` | `-- offers`; action `-- done` | Bonus Action uses (Arcane Ward's recharge, Spiritual Weapon's attack) |
| `reaction.list` | `-- offers`; action `-- done` | reactions the player starts (Sentinel's attack, War Caster's spell); the React list spends the reaction |
| `defend.list` | `-- offers`; action `-- done` | **Defend**, for "does a 14 hit you?": what changes whether you're hit, or a choice you make when hit. A consequence of being hit that changes neither (Armor of Agathys's Cold damage, Fire Shield) belongs in the damage flow the player opens next (Defend's own Take Damage, `damage.after`), not here. An always-on rule (Blur, Blade Ward) has no row: its effect is on the Effects page. An entry for a choice: a reaction (Shield, Parry: alert the new AC; Illusory Self), a non-reaction (Lucky's Luck Point, Mirror Image's roll). Defend spends nothing itself: a reaction entry spends with `"Reaction" ^SpendTime`. The same reaction may also answer `reaction.list`. Defend is on the Combat menu in and out of combat (an ambush before Begin Combat); the list is built when it opens, so a row can be gated (`Speed 0 >`) |
| `turn.rows` | `-- rows`, each `{label {allowed}}` (its Attack is one attack, whatever `Attacks` is); `allowed` lists standard action names (`"Attack"` `"Dash"` `"Disengage"` `"Dodge"` `"Help"` `"Hide"` `"Influence"` `"Magic"` `"Ready"` `"Search"` `"Study"` `"Utilize"`) | extra actions (Haste) |

**What an entry spends is the list it's chosen from:** an Action-list entry spends the
Action, a Bonus Action entry the Bonus Action, a React entry the reaction, whatever
the entry does (a Bonus Action offer that casts an Action spell spends the Bonus
Action). **An entry's action returns `done`:** 1 when it went ahead, 0 when the player
backed out (a dismissed roll, a cancelled cast: `^Cast 0 < 0 =`); the list spends only
on 1. An action that only spends returns 1 (`[ 1 ]`: moving Hex). A feature's own Use, from its
row, spends nothing: put things that take an action in the lists. A cast no entry
started (a hook's `^Cast`, an item's Use that casts, the spellbook in combat mode)
spends its spell's casting time: a Reaction spell cast from `damage.after` sets
`ReactionUsed`. A cast inside something that already paid (an entry, an item's Use)
doesn't spend again. An entry spends when it goes ahead: backing out spends nothing.
Nothing is refused for being spent: before a cast, an attack or an item's Use that
takes one already spent, the app asks, with a Perform anyway button (the DM may grant
another). A card spending one itself (a reaction from a hook) calls
`time ^SpendTime` (§H.2), never sets the stat. The lists are part of combat mode;
outside it, use the card's Use or the spellbook.

**Start Turn starts your turn** (`turn.start`) and End Turn ends it (`turn.end`), in
combat only (out of combat there are no turns); the
app can't tell otherwise when your turn begins. At the start the engine clears
`ReactionUsed` and `BonusActionUsed`, refills `turn` pools, then runs `turn.start` (so a
card there can spend them: Slow). Begin Combat clears them too. While you're dying, the
death-save screen's Roll is your turn: it ends the open turn, starts a new one (Regenerate's 1 HP may end dying there), then rolls if you're still dying.

**Things that happen on other creatures' turns** belong in the effect's Use (`onuse`),
labelled **Trigger**, which the player presses when it happens.

### G.9 Rests, levels and setup

| Hook | Contract | For |
|---|---|---|
| `shortrest.start` / `longrest.start` | `--` | rarely needed |
| `shortrest.end` / `longrest.end` | `--` | "until you finish a long rest" expiry; resets that aren't pools |
| `shortrest.rows` / `longrest.rows` | `-- rows` (§E.3) | rest choices (Arcane Recovery) |
| `levelup.rows` | `-- rows` (§E.3) | a card's own choice at each level after it was gained (Spellcasting's new spells, Magic Initiate's "Swap a spell"; the level it's gained at has its `setup` rows): on every such level's checklist (a level-up's, a level reopened from the Features page) under the card's heading, after that level's features. `"Level" ^Context` is the checklist's level: keep each level's picks in its own slot and name it in the row (`{ "Level" ^Context "spells%d" ^Format }`), so the check and the reopened level read that level's picks |
| `leveldown` | `level --` | the Level dropped past `level`: undo what the card chose there (forget `spells5`'s spells, clear the slot, `^RevokeFeature` its feat). It runs with `"Level" ^Context` = that level. Once per level lost, highest first, before the features above the new level go; a feature hears only the levels after it was gained |
| `levelup.before` / `levelup.after` | `--` | per-level automatic work that no stat covers (a stat that scales with `Level`, like Tough's `MaxHPPerLevel`, needs none); a parent granting what the new level brings (`^GrantFeature` again) |
| `setup` | `-- rows` | a card's first-grant choices (Magic Initiate's list and picks) |

- **Level-up order:** `levelup.before` → Level +1 → `levelup.after` (parents grant) → the level's
  checklist (the features granted at that level with their `setup` rows, then the
  cards' `levelup.rows`).
- **Granting a card's children:** grant the whole list in `onadd` and in
  `levelup.after`; `^GrantFeature` is idempotent and each child's `level` decides
  when it arrives. The Wizard card grants Arcane Recovery, Scholar (`level: 2`),
  Wizard Subclass (`level: 3`) and the rest; Wizard Subclass grants the picked
  subclass's features (revoking the old pick's first).
- **Recurring choices** ("at each level, learn two spells", a feat at 4, 8, 12, 16)
  are the card's own `levelup.rows`, each level's pick in its own slot, undone by
  `leveldown` (§G.9).
- **Feature pickers don't ask for a variant;** the card's own `setup` row picks it with
  `^SetVariant` (Add Effect is the one that asks, for effects). **One pick driving
  several benefits** (Resilient: +1 to an ability and its save proficiency): variants
  named by what code needs (`{"STR" "DEX" …}`), a row that `^Menu`s the options that
  apply, `^SetVariant`s the pick, and grants from it (`"Save" ^Variant 1 ^GainProf`).
- **A feature granted by a card goes when that card goes** (the Source cascade);
  `onremove` needs no `^RevokeGrants`, which is for re-picking.
- **A card added from code whose `setup` slots are already set** (Aid's amount copied
  from its cast) opens nothing.
- **`setup`** runs at grant (on the creation or level-up checklist), when the player
  adds the card (Add Item, Add Effect, a scan; Add Feature opens the current level's
  checklist on the new card), and again from the card's Edit. A card added from code
  waits on the open flow's checklist. Picks are `setup` rows (§D.1).
- **A short rest's benefits from a card** (Prayer of Healing): alert the player to take
  one; cards don't run rests.
- Long rests already restore HP, Hit Dice and slots, lower Exhaustion via the
  Exhaustion card, and refill pools; don't write rest code for those.
- **Rest order:** `…rest.start`, the rest's rows, then the rest's own work (a long rest
  clears temporary HP, restores HP, Hit Dice and slots, and refills pools), then
  `…rest.end`. Temporary HP a card grants in `longrest.end` (Inspiring Leader) stay.
- **Say what your rest hook does** with an info row (§E.3): the rest checklist's
  Passive effects node lists it before the player finishes.

### G.10 The spell list

| Hook | Contract |
|---|---|
| `spells.prepared` | `-- list` of spells that are always prepared (features that grant spells) |
| `spells.show` | `-- list` of spells to list with the prepared ones without preparing them (Ritual Adept: the rituals in the book). Their mark is hollow |
| `spells.hide` | `-- list` of spells to leave out of the prepared ones' list. It runs after every `spells.show`, so a spell in both is hidden |

### G.11 Messages

A card that introduces a system owns it: its state is private, and other cards ask it
to act by message rather than sharing a stat (model.md "Messages").

| Hook | Contract |
|---|---|
| `msg.<name>` | `args -- result`: what the card does when another card sends it `<name>` (`card name args ^Send`, §H.6). `args` is the sender's list; it runs as the card and leaves one value. A card has any number of them: `msg.gain`, `msg.has`, `msg.reduce` |

```
=F Heroic Inspiration
state: { inspired: 0 }
msg.gain: _ "inspired" ^GetState [ 0 ] ? 1 "inspired" ^SetState 1
msg.has: _ "inspired" ^GetState
```
Human's long rest then sends `"Heroic Inspiration" "gain" {} ^Send _`. Define a message
for what other cards need (gain, spend, regain a use, reduce), and keep the state
itself private.

## H. Traps

`a b -- c`: consumes a and b, pushes c. Self is the running instance.

### H.1 Context and marks
| Trap | Effect |
|---|---|
| `key ^Context` | `-- value` |
| `^Self` | `-- instance` |
| `key ^SetApplied` | set a mark on the innermost open roll or cast. A list action has neither: open a frame for the mark with `0 [ … ] ^WithContext`, and a roll inside it (and its `roll.verdict`) reads the mark with `^Applied` (Sentinel tagging its attack) |
| `value key ^SetContext` | set a field on the innermost cast's frame, for the effects it adds (§F.3). A value is a number or a string; a list doesn't outlive the code that built it, so pass two keys. Outside a cast it does nothing |
| `key ^Applied` | `-- 0/1`, looking through the enclosing rolls and casts too (a smite cast from an attack's damage roll sees the attack's marks) |
| `key ^Ask` | `-- answer` (a shared question, asked once per roll); an answer already set up the chain, 0 included, is returned without asking |
| `^CaptureContext` | `-- {key value …}`: the enclosing cast's fields |
| `context quote ^WithContext` | run quote with the captured frame (`{key value …}`) pushed; shares the stack. A context of 0 or `{}` (a hand-added effect captured nothing) pushes no fields; the quote still gets its own frame for marks |

### H.2 Stats
| Trap | Effect |
|---|---|
| `value name ^SetStat` | set a stat (use deltas on an input: `ACBonus 2 + "ACBonus" ^SetStat`; §I) |
| `name ^GetStat` | `-- value` by computed name |
| `{stat n …} ^ApplyStats` | add each `n` to its stat (a flat list of stat/count pairs) |
| `{stat n …} ^RevertStats` | subtract them |
| `kind name ^Prof` | `-- tier`: your proficiency (0 none, 1 proficient, 2 expertise; §I.1). `kind` is `"Skill"`, `"Save"`, `"Weapon"`, `"Armor"`, `"Tool"`, `"Language"` or `"Mastery"`. The row's tier, or its parent's when higher: a weapon's category (`"Longsword"` reads `"Martial Weapons"` too), an armor's type (`"Chain Mail"` reads `"Heavy Armor"`), a tool variant's card (`"Lute"` reads `"Musical Instrument"`) |
| `kind name tier ^GainProf` | one grant: tier 1 proficiency, 2 expertise. `onremove` (or a re-pick) takes it back with `^LoseProf` |
| `kind name tier ^LoseProf` | revert one `^GainProf` with the same arguments |
| `time ^SetDuration` | Self's (an effect's) duration from now: a time sets its ttl (model.md "Durations"), a keyword (`Inf`) clears it |
| `time ^SpendTime` | spend `"Action"`, `"Bonus"` or `"React"` in combat mode: warns when it's already spent, then marks it (out of combat it does nothing). A card spending a reaction from a hook uses this, never `^SetStat` |

### H.3 Instance state
| Trap | Effect |
|---|---|
| `name ^GetState` | `-- value` (§D.1 for typed slots) |
| `value name ^SetState` | plain slots only (a number or a list); 0 empties a list slot |
| `^Variant` | `-- variant` |
| `time ^SetTime` | set Self's own `time` (an item: `"Action"`, `"Bonus"`, `"React"`): the list its Use shows in and what it spends |
| `variant ^SetVariant` | re-variant Self (refused with an alert if another instance has that (name, variant); Self's own current variant is a harmless no-op) |
| `^Equipped` / `^Attuned` | `-- 0/1` (items) |
| `^RemoveSelf` | remove Self (and its children; for a stacked item, the whole stack). `onremove` runs at once; the running callback then finishes: its return value and marks still count |
| `^UseSelf` | run Self's `onuse` (an effect's Trigger, a feature's Use) and push its `done`, so a list entry can share it: `[ ^UseSelf ]`. It keeps the current context: from a roll offer it still sees the roll |

### H.4 Pools
| Trap | Effect |
|---|---|
| `name ^Remaining` | `-- n` |
| `n name ^Spend` | `-- 1/0`: spend n uses; refused (0, with an alert) if fewer remain; 0 uses is a harmless 1 |
| `n name ^Restore` | add n back, capped at max |

### H.5 Effects
| Trap | Effect |
|---|---|
| `variant name ^AddEffect` | add an effect as a plain fact (no Source: survives Self) |
| `variant name ^AddDependent` | add an effect owned by Self (removed with Self) |
| `n name ^RemoveEffect` | remove up to n instances of the effect, newest first (0 is harmless) (`"Poisoned" ^HasEffect "Poisoned" ^RemoveEffect` ends the condition) |
| `name ^RemoveDependent` | remove Self's own instance of the effect |
| `name ^HasEffect` | `-- count` (0 if absent) |
| `^EndSpell` | end the spell Self came from: the Concentration that is Self's Source, with everything it added; Self alone when there's none (added by hand). In the spell's own `onuse`, the cast's Concentration ends once `onuse` returns |
| `^Prevent` | in `effect.before`, `heal.before`, `cast.before`, `equip.before` or `roll.before`: veto the proposed thing |

### H.6 Features
| Trap | Effect |
|---|---|
| `card name args ^Send` | `-- result`: the card's `msg.<name>` (§G.11) runs as the card, with `args` (a list, `{}` for none), and its one value comes back: a number or a string, never a list. The oldest instance of that name that has the message answers (a feature, effect or item: the Arcane Ward effect, not the feature of the same name); 0 when none does |
| `variant name ^GrantFeature` | grant a feature owned by Self (variant 0 for none): at its `level` once the character has reached it, or at Self's level without one. Idempotent: what Self already granted (card, variant) isn't granted again, so a parent grants its list in both `onadd` and `levelup.after`. An unknown name alerts |
| `^RevokeGrants` | revoke everything Self granted: features, the effects it added and the spells it learned |
| `variant name ^RevokeFeature` | revoke the one feature Self granted with that name and variant at this level (`"Level" ^Context`: a level row's re-pick, a `leveldown`), or at any level without one; what it granted goes with it |
| `variant name ^Granted` | `-- 0/1`: the character has that feature and variant, from any source (Projected Ward: `0 "Arcane Ward" ^Granted`) |
| `title category current ^ChooseFeat` | `-- feat`: a picker over feat cards (category 0 = every feat category; dims feats whose `prereq` fails and held non-repeatable feats); 0 when dismissed |

### H.7 Spells
| Trap | Effect |
|---|---|
| `^Spells` | `-- list`: every spell, by level then name. Narrow it with `^SpellQuery`, or for a rule it can't say, `^Filter` and `^SpellInfo` |
| `query ^SpellQuery` | `-- list`: the spells matching a query, by level then name, checked without building a list per spell (a `^Filter` over `^Spells` builds one per spell for `"classes"` and every `^GetState`, which makes a picker slow). `query` is `{key value …}`: different keys must all match, a key given again matches any of its values (`"school" "Illusion" "school" "Necromancy"`). Keys: `level`, `minlevel`, `maxlevel` (numbers); `class` (on that class's list); `school`; `time` (`"Action"`…); `known`, `prepared`, `castable`, `ritual` (0 or 1); `also` (a list of spells included whatever the rest says: a picker's current picks). An unknown key alerts and is ignored; `{}` is every spell |
| `ability list ^LearnSpells` / `list ^ForgetSpells` | learn (owned by Self, with `ability` — `"INT"`…, 0 = the class's `SpellAbility` — as each spell's variant) / forget the ones Self learned (another source's copy stays); known spells are no-ops to learn. Spells an item's code learns belong to nobody, as when learned by hand, so they outlast the item (a scroll copied into a spellbook) |
| `list ^PrepareSpells` / `list ^UnprepareSpells` | add to / remove from your prepared list; spells you don't know are skipped |
| `text ^Rounds` | `-- n`: a length of time (§C.3) in rounds (`"1 min"` 10, `"8 hr"` 4800, `"30 sec"` 5), 0 for a keyword or anything else: `^Variant "duration" ^SpellInfo ^Rounds`, `"Duration" ^Context ^Rounds` |
| `spell field ^SpellInfo` | fields: `"level"` (0–9), `"school"` (hash), `"time"` (hash), `"flags"` (V 1, S 2, C 4, R 8, E 16, M 32), `"classes"` (a list of class names), `"duration"` (hash of the `duration` text), `"known"`, `"prepared"` (in your prepared list or always prepared), `"castable"` (prepared, or always prepared, with an unspent slot of its level or higher; a cantrip when known or always prepared) |

Spell pickers are `^Choose` over a `^SpellQuery` (§B.4 for options):
```
"Choose a Wizard cantrip" { { "level" 0 "class" "Wizard" "known" 0 "also" "pick" ^GetState }
  ^SpellQuery [ ( { ) : } ] ^Each } 1 "pick" ^GetState ^Choose
```
(`also` keeps the current pick listed, though it's known now.)

### H.8 Rolls
With no roll open, ^RollValue and ^HasFlag give 0 and ^Dice `{}`; the roll verbs (^AddDice,
^SetDie, …) alert and do nothing.

| Trap | Effect |
|---|---|
| `ability dc info ^SaveRoll` | `-- verdict` (1 pass, 0 fail, -1 dismissed). `info` is a string or 0. `dc` 0 when the DC is the DM's: the total against DC 10 pre-selects, and the player presses what the DM rules. Never ask the player for a DC just to judge a roll |
| `skill dc info ^CheckRoll` | `-- verdict`, as `^SaveRoll`. `skill` a skill stat name (`"SleightOfHand"`) or an ability (`"STR"`); the roll's `Skill` field holds the display name (`"Sleight of Hand"`) |
| `num die mod type ^DamageRoll` | `-- total` (-1 dismissed): a damage roll of one type, titled with Self's card name (a damage roll that opens by itself inside Take Damage says whose it is) |
| `{ {num die mod type} … } ^DamageRolls` | `-- total` (-1 dismissed): one damage roll of several types, a group per record (Ice Storm) |
| `num die mod target ^HealRoll` | `-- total` (-1 dismissed). `target` `"You"`, `"Other"`, `"Both"`, or 0 to ask "Are you a target?" (Yes is You, No is Other); You and Both heal you |
| `groups title ^RollPool` | `-- total` (-1 dismissed): generic dice, no riders. Keep titles short (they share a GBA line): "Blink (4-6: Ethereal)" |
| `groups title ^RollValues` | `-- {values}` (0 dismissed): the same roll, shown to the player, returning each die's value, for rules that read the dice ("if any d6 rolls 3 or higher": Mirror Image) |
| `name kind num die mod type ^SpellAttack` | `-- verdict` (2 crit, 1 hit, 0 miss, -1 dismissed). On a hit it rolls the damage (num 0 = no damage roll). `name` is the attack's name (the roll's title, the Attack field): usually the spell's, but an effect's own attack names itself (Alter Self's Natural Weapons). `kind` is `"melee"` or `"ranged"` (`AttackKind`). To act on the damage (Vampiric Touch heals half), offer on the damage roll and read `^RollValue` |
| `record ^Attack` | `-- verdict` (2 crit, 1 hit, 0 miss, -1 dismissed), once the damage roll after a hit is done |
| `^UseAttack` | count one of the Attack action's `Attacks` for a rule that replaces an attack with something else (Breath Weapon's save): in combat it warns when that needs the spent Action, then counts it |
| `item ^WeaponAttack` | `-- record`: the weapon record the attack list builds for that weapon (its first grip), to attack with a particular one ("the same weapon": Hew; "your other Light weapon"); 0 for an item that isn't a weapon |
| `filter ^PickAttack` | `-- record` or 0: a menu of your weapon entries as the attack list shows them (each grip, thrown; not Unarmed Strike). `filter` is 0 for every weapon, or a quote `item -- 0/1` choosing which: `[ : "light" ^ItemInfo \ "w" ^GetState = 0 = & ]` offers your other Light weapons. With a filter the menu lists each weapon once (its first grip). When only one qualifies it's picked without a menu; 0 when none does or the menu is dismissed |
| `num die mod type ^AddDice` | add a group to the open roll (§E.4); its dice start unrolled; a flat group (no dice) counts in the total at once |
| `die value ^SetDie` | set a die's value, clamped to 1..size; the die isn't made fresh (a foretold 1 isn't "rolled") |
| `die ^UnrollDie` | mark a die unrolled |
| `flag ^SetFlag` | `"Advantage"`, `"Disadvantage"`, `"Crit"` (set-only); records Self as a source the player sees on [Select]. On a test whose d20 has rolled, Advantage or Disadvantage adds a second, unrolled d20: `^RollDice` rolls it, and the kept die follows the flag (Lucky) |
| `^RollDice` | roll every unrolled die |
| `verdict ^EndRoll` | close the innermost roll: 1 pass/hit, 0 fail/miss (from any roll hook or offer) |
| `text ^RollNote` | append a rule to read to the innermost roll's info line, after ", " like its DC; the same text twice shows once. From `roll.before`: the dialog lays the line out as it opens |
| `ability dc ^TargetSave` | `-- result` (1 passed, 0 failed, -1 dismissed): ask for another creature's save ("Target: WIS save, DC 15") with Fail and Pass buttons, which the player reports, and the cards' `save.actions` (§K.4) |
| `ability dc ^SaveNote` | the next damage roll is for another creature's save: its info line asks for it ("Target: WIS save, DC 15"), and the cards' `save.actions` join its buttons (§K.4) |
| `filter ^PickDie` | `-- die` (-1 cancelled, or none qualifies): the player picks a rolled die. `filter` is 0 for every rolled die, or a quote `die -- 0/1`; the dice it rejects show dimmed and can't be picked. When only one qualifies it's picked without the picker |
| `^Dice` | `-- list` of every die index (dice are indexed from 0) |
| `die field ^DieInfo` | `-- value`. Fields: `"value"` (0 = unrolled), `"size"`, `"fresh"` (0/1), `"group"`, `"source"` (the instance that added its group), `"type"` (its group's damage type, 0 for none), `"test"` (0/1: a test d20) |
| `^TestDice` | `-- list` of the test d20s (available from `roll.before` on, so `^TestDice # 0 >` is the test for "a D20 Test"): checks (initiative too), saves, attacks and death saves, the D20 Tests; empty for pools. Short for `^Dice [ "test" ^DieInfo ] ^Filter` |
| `flag ^HasFlag` | `-- 0/1` |
| `^RollValue` | `-- the interpreted total` |
| `n ^Rand` | `-- 1..n` |

### H.9 Casting
An unknown spell name alerts; ^Cast, ^CastAt and ^Prepay give -1.

| Trap | Effect |
|---|---|
| `spell ^Cast` | the full cast; `-- level` (-1 cancelled) |
| `spell level ^CastAt` | cast without choosing or paying (scrolls, wands, a triggered glyph); `-- level`, -1 when the gate cancels. The gate runs the cards' `cast.before` and the Concentration and material confirms; the unprepared check is only for slot casts. It spends no time: whatever calls it pays (an item's Use spends the item's `time`; an effect's Trigger spends nothing) |
| `spell maxLevel ^Prepay` | pick the stored spell in `cast.before` (free to cancel), pay it here in `onuse`, after the casting gate (Contingency's own material check comes first). The ways to cast it (slot levels up to `maxLevel`), the gate, paying, the announcement; `-- level` (-1 cancelled, nothing spent). Store `{spell level}` and resolve later (`^Resolve`, or `^CastAt` for one aimed at someone else) |
| `spell level ^Resolve` | resolve only, as Stored: the spell takes effect on you (Contingency); `--`. What it adds belongs to the resolved spell (its Concentration or row), not to the effect that triggered it, so that effect can remove itself after. A stored spell aimed at someone else (Glyph of Warding) replays with `^CastAt`, as does Wish's duplicate |
| `level ^ExpendSlot` | `-- 1/0`: spend a slot without casting |
| `level ^SlotsLeft` | `-- n`: unspent slots of that level (the slot stats are still readable by their literal names, `L1SlotsUsed`) |
| `n level ^RestoreSlots` | regain n slots of that level, capped at the level's total (Arcane Recovery applies its `^PickSlots` counts this way) |
| `maxLevel budget info ^PickSlots` | `-- counts confirmed`: the slot-recovery dialog, one row per slot level from 1 to `maxLevel` with slots spent, each costing its level from `budget`, which it enforces; `info` is plain text. It changes nothing: `counts` has one entry per level (0 for none), the slots recovered at each, which the card applies with `^RestoreSlots` (Arcane Recovery: `5 budget info ^PickSlots`) |

### H.10 Damage and HP (to you)
| Trap | Effect |
|---|---|
| `amount type flags ^Damage` | take damage through the pipeline (§G.6). Flags: 1 can't be reduced or prevented (skips `damage.before`, absorbers and temporary HP), 2 ignores resistance and immunity (skips Resist and Immune; Vulnerable still applies) |
| `amount ^Heal` | regain HP through the pipeline. A higher max HP (Tough, Aid) doesn't heal by itself: a card whose text raises current HP too calls `^Heal` |
| `amount ^GainTempHP` | temporary HP; keeps the larger (the rules let the player choose; the larger is the usual choice, and the Temp HP cell is how to choose otherwise). When temporary HP a card gave vanish (Polymorph ending), it sets `TmpHP` to 0 directly |
| `^SpendHitDie` | `-- healed` (-1 when none are left or dismissed): spend a Hit Die and roll it, as a short rest does (Durable) |
| `type ^Resist` / `^Vulnerable` / `^Immune` | in `damage.before`: mark, if `type` matches the damage being taken, asking the damage type if it isn't known yet (0 = any type, never asks; so guard a pick that may be unset) |
| `^Die` | you die: the death-save screen, dead |

### H.11 Items
| Trap | Effect |
|---|---|
| `query ^ItemQuery` | `-- list`: the names of the item cards matching a query, as `^SpellQuery` for spells (different keys must all match, a key given again matches any of its values; `{}` is every item). Keys: `type` (`"weapon"`, `"armor"`, `"tool"`), `category` (a weapon's `"simple"`, `"martial"`, `"improvised"`; an armor's `"light"`, `"medium"`, `"heavy"`, `"shield"`), `parent` (a tool card: its variants), `tag` (in the item's `tags`), `mastery` (a weapon's mastery property, capitalized as `"mastery" ^ItemInfo` reads it: `"Nick"`). A tool with variants lists each variant in its place. Choices of weapons or tools build from it, so a scanned item appears in them: `{"type" "weapon"} ^ItemQuery [ "Weapon" \ ^Prof 0 > ] ^Filter` is every weapon you're proficient with |
| `variant n name ^AddItem` | `-- entry` (0 if unknown, with an alert); variant 0 for none (`"Arrows" 1 "Ammunition" ^AddItem`: one bundle). A pack (`contains:` and not a container) adds its contents and gives 0 |
| `name ^HasItem` | `-- count`: how many of the item you carry, any variant ("if you have a Poisoner's Kit") |
| `entry container ^PutItemIn` | move an item into a container (0 = top level) |
| `variant n name ^RemoveItem` | remove up to n of an item (0 is harmless) (variant 0: any, the plain copies first), wherever it is, inside a container too. Self's own instance goes first when it's that item (a thrown flask), then the newest; removing the last unit is safe. A container goes with everything inside it, so take back named contents first and the container last |
| `amount ^Pay` | `-- 1/0`: spend Gold after a confirm; alerts when short |
| `item field ^ItemInfo` | `-- value` from the item's card data: `"name"`; `"category"` (`"simple"` `"martial"` `"improvised"`, or `"light"` `"medium"` `"heavy"` `"shield"`); each `weapon:` property (`"heavy"` → 0/1; `"versatile"` → its die size; `"thrown"`, `"ranged"` → the normal range); `"damage"` (the weapon's damage type); `"price"` (this item's price); `"mastered"` (1 when the character has the mastery of this weapon's kind: a `Mastery` row named for its card, §I.1); `"mastery"` (its mastery property's name hash, `"Nick"`, or 0); `"bonus"` (the `+N` of a magic variant, else 0); `"ac"` (armor's base AC, a shield's bonus, with any `+N`). Item 0 reads 0 |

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
| `args… text ^Alert` | show a message (§B.5); it consumes exactly its placeholders' arguments and the text |
| `args… text ^Remind` | as `^Alert`, but shown once per card per hook firing: when several instances of the card run the same hook (two Prone at your turn's start), the player sees it once |
| `args… text yes no ^Confirm` | `-- 1/0`: the first button returns 1, the second 0. The **second** button ("no") is pre-selected: put the likely answer there (Paralyzed: [Roll anyway] [Fail]; Hellish Rebuke: [Cast] [No]; Mirror Image: [Me] [Duplicate]), and label the buttons with what they do |
| `title labels ^Menu` | `-- index` (-1 dismissed): a titled menu ("Hex: choose an ability"). A label may be a pair `{label enabled}`: enabled 0 shows it dimmed and unselectable, and the index still counts it, so the plain list maps it back: `"Spell list" {"Cleric" {"Druid" 0} "Wizard"} ^Menu`, then `{"Cleric" "Druid" "Wizard"} \ @` |
| `title {{value label [enabled]} …} max current ^Choose` | `-- {value …}`: pick up to `max` options, with the values in `current` pre-checked. Cancel returns `current`. An option with enabled 0 shows dimmed and can't be toggled |
| `abilities points perAbility cap current ^AbilityBumps` | `-- {stat n …}`: the ability-increase dialog. Distributes `points` among `abilities` (`"STR"`…), at most `perAbility` on one, no base score above `cap`, starting from `current` (stat/count pairs). The pairs name the base stats (`{"STRBase" 1}`). Cancel returns `current` |
| `title min max ^AskNumber` | `-- n` (-1 dismissed) |
| `args… text ^Format` | `-- string`: the formatted text, usable anywhere a string is |

In `^Menu` and `^Choose`, **dim what's taken or spent** (a list you already chose, a
slot level with none left, a skill you're already proficient in), so the player sees
why it's unavailable; **leave out what never applies**.

**A dialog's title is the label that opened it:** a row's or a list entry's label
("Cantrips", "Level 1 Spell", "Skills"), not a sentence ("Magic Initiate: two
cantrips", "Choose three skills or tools"). How many to pick shows in the dialog
itself; the rest is in the card detail. A dialog with no row or entry behind it (a
hook's question) takes a title just as short.

### H.14 Widgets (`viewdef`)
| Trap | Effect |
|---|---|
| `text ^Label` | a label |
| `^Spacing` | a flexible gap |
| `[ -- value ] ^Value` | a number bound to a quote |
| `[ -- 0/1 ] ^Check` | a checkbox |
| `[ -- total used ] ^Charges` | pips |
| `[ -- value used ] ^Spent` | a number, struck through when used: an expendable value the card remembers (Portent's foretelling rolls) |
| `[ -- total used ] ^Fraction` | "used/total" |
| `labels [ -- index ] ^Options` | one label from a list |
| `n ^Tile` | an 8×8 tile from the sprite sheet (0 = its first tile) |

Any string or spell hash displays as text: a `^Choose` label, a `%s`, a detail, a
`^Label`. Pools get a charges widget automatically; a `viewdef` replaces it (an HP-sized pool:
`[ "hp" ^Remaining ] ^Value " HP" ^Label`).

## I. Stats

Read a stat by name; change it only with deltas (`^SetStat`) that `onremove` reverses.
A stat computed from others (`AC`, `Speed`, the abilities and their modifiers, saves,
skills, `Initiative`, `MaxHP`, the spell numbers) takes no deltas: change its inputs
(`ACBonus`, `SpeedBonus`, `SaveBonus`, a base or floor, a counter). A bonus on only
some rolls is a `roll.before` group (Pass without Trace's +10 to Stealth checks).

| Group | Stats |
|---|---|
| Level | `Level`, `PB`, `Class`, `Subclass`, `Species`, `Background` (each the picked card's name hash: "on your spell list" is `"classes" ^SpellInfo Class ^Contains`) |
| HP | `HP` (without temporary HP), `MaxHP` (from `HitDieType`, `Level`, `ModCON`, `MaxHPPerLevel`: a per-level bonus cards add to, Dwarven Toughness 1, Tough 2, so lowering the level takes it back, and `MaxHPBonus`: a flat bonus, Aid's 5, plus 5 per slot level above 2, Boon of Fortitude's 40), `TmpHP`, `NumHitDie` (remaining), `HitDieType` (set by the class card) |
| Abilities | `STR` `DEX` `CON` `INT` `WIS` `CHA` (each the larger of its base score and its floor); `STRBase` … `CHABase` (the score: creation and increases add here); `STRFloor` … `CHAFloor` (0, or an item's "your score is N"); `ModSTR` … `ModCHA` |
| Saves | `SaveSTR` … `SaveCHA` (from the `Save` rows, §I.1); `SaveBonus` (added to every save, death saves too: Cloak of Protection) |
| Skills | `Acrobatics` `AnimalHandling` `Arcana` `Athletics` `Deception` `History` `Insight` `Intimidation` `Investigation` `Medicine` `Nature` `Perception` `Performance` `Persuasion` `Religion` `SleightOfHand` `Stealth` `Survival` (from the `Skill` rows, §I.1) |
| AC | `AC` = `max(ArmorBase + min(ModDEX, ArmorDexCap) + ACBonus, ACFloor)`; `ArmorBase` (10 unarmored), `ArmorDexCap`, `ACBonus`, `ACFloor`; `ArmorType` (the worn armor: 0 none, 1 light, 2 medium, 3 heavy) |
| Movement | `Speed` (30 plus `SpeedBonus`, never below 0; it reads 0 while `CantWalk` is above 0, so a card that doubles Speed computes `30 SpeedBonus +`); `SpeedBonus` (Exhaustion −5 a level, Speedy +10); `FlySpeed`, `ClimbSpeed`, `SwimSpeed` (0 = none); counter `CantWalk` (only the Can't Move effect changes it; while it's above 0, every speed shows 0) |
| Combat | `Initiative` (adds PB with the `Check` row "Initiative": Alert's Initiative Proficiency, §I.1), not a row), `PasvPercep`, `GrappleDC`, `ShoveDC`, `MeleeAttackMod`, `RangeAttackMod`, `FinesseMod`, `FinesseAttackMod`; `Attacks` (attacks per Attack action, 1 by default; sources don't add: Extra Attack raises it to 2 while it works, Three Extra Attacks to 4, as with the speeds; a limit like Slow's "one attack" lowers it by a stored delta) |
| Spellcasting | `SpellAbility` (the class's spellcasting ability, `"INT"`…, set by the class card; 0 without a Spellcasting or Pact Magic feature, which is how a feat's prerequisite tests for one: `SpellAbility 0 = 0 =`), `SpellAttackMod`, `SpellSaveDC`, `SpellMod` (from `SpellAbility`; inside a cast, from the cast's Ability), `KnownCantrips`, `PreparedSpells`, `CantripBonus` (1/2/3/4 at levels 1/5/11/17), `MaxSpellLevel` (the highest level you have slots of; 0 for no slots), `L1Slots`…`L9Slots`, `L1SlotsUsed`…`L9SlotsUsed` |
| Counters | `CantWalk` (positive = something stops your movement), `WieldingShield` (positive = a shield is equipped; the engine keeps it) |
| Resources | `Gold`, `MaxAttuned` (Heroic Inspiration is its card's own state: `"Heroic Inspiration" "gain" {} ^Send`, §G.11) |
| Turn | `ActionUsed`, `BonusActionUsed`, `ReactionUsed` (1 once spent: read them to gate; spend with `^SpendTime`; Start Turn and Begin Combat clear them) |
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
  `onremove`: `{"HitDieType" 6 "SpellAbility" "INT"}`. **Starting equipment** is always
  the rules' option A (the items, never the Gold instead), with no row: a class or
  background card's `onadd` adds each item (`^AddItem`) and its Gold, and `onremove`
  takes them back (`^RemoveItem`, Gold the same amount), so a re-picked origin during
  creation swaps its gear.
- **Ability scores:** increases go on the base (`^AbilityBumps` does it). An item that
  sets a score ("your Constitution is 19") raises the floor to N while it works:
  `onattune: 19 CONFloor - 0 ^Max : "d" ^SetState CONFloor + "CONFloor" ^SetStat`, and
  `onunattune` takes `"d"` back off. The score stays right if the base changes
  meanwhile.
- **Resources** (`Gold`, `NumHitDie`) are values the player spends:
  set them directly (a Hit Die a card rolls its own way: roll it, then lower
  `NumHitDie`). Cards change `HP` and `TmpHP` only through `^Damage`, `^Heal` and
  `^GainTempHP` (§H.10), except that temporary HP a card gave can be set to 0 when
  they vanish, and a card whose text replaces your temporary HP (Polymorph's form) sets
  `TmpHP` to 0 before its `^GainTempHP`.

### I.1 Proficiencies

Proficiency isn't a stat: it's the character's set of rows (model.md
"Proficiencies"), read with `kind name ^Prof` and changed with `^GainProf` /
`^LoseProf` (§H.2).

| Kind | Names |
|---|---|
| `Skill` | the display name: `"Acrobatics"` `"Animal Handling"` `"Arcana"` `"Athletics"` `"Deception"` `"History"` `"Insight"` `"Intimidation"` `"Investigation"` `"Medicine"` `"Nature"` `"Perception"` `"Performance"` `"Persuasion"` `"Religion"` `"Sleight of Hand"` `"Stealth"` `"Survival"` |
| `Save` | `"STR"` `"DEX"` `"CON"` `"INT"` `"WIS"` `"CHA"` |
| `Weapon` | a weapon card's name, or `"Simple Weapons"`, `"Martial Weapons"`, `"Improvised Weapons"` |
| `Armor` | `"Light Armor"`, `"Medium Armor"`, `"Heavy Armor"`, `"Shields"` |
| `Tool` | a tool card's name, or a variant's (`"Lute"`, `"Dice"`) |
| `Language` | any name: `"Common"`, `"Common Sign"`, `"Draconic"`, `"Dwarvish"`, `"Elvish"`, `"Giant"`, `"Gnomish"`, `"Goblin"`, `"Halfling"`, `"Orc"` (creation's), and any other a card grants |
| `Mastery` | a weapon card's name: you can use its mastery property |
| `Check` | `"Initiative"` (Alert's Initiative Proficiency) |

- **Grants count:** each source grants once (`onadd: "Tool" "Thieves' Tools" 1
  ^GainProf`) and takes its grant back (`onremove: … ^LoseProf`), so two sources of
  one skill survive losing one. Tier 2 is an expertise grant, for skills only (the
  rules' Expertise is a skill's); "proficiency, or Expertise if you already have it"
  reads `^Prof` first.
- **The parent:** `^Prof` also reads a weapon's category, an armor's type and a tool
  variant's card, so ask about the item itself (`"Weapon" "Longsword" ^Prof`). A
  homebrew category isn't one of them: such a card checks both rows.
- **Skills and saves** are computed stats that read their rows (`Arcana` = `ModINT`
  plus PB times the tier): change the row, never the stat.

## J. Shared effect cards

These exist ROM-wide. Add them by name; never define another card with the same name. They're written like any card (the conditions are effect cards with their own rules text), so the patterns below apply to them too.

One shared feature card goes with them: **`Character`** (`=F Character`), the root.
The engine grants it once at creation, before the Class, Background and Species
picks; its `onadd` grants what every character has: Heroic Inspiration, and the core
weapon rules as cards (the Light property's extra attack, the mastery properties), in
the `Rules` category. It shows no row itself; what it grants is listed in the Features
page's Character section, below Level 1, except `Rules` cards, which are never
displayed (they act inside the flows: an attack's offer, a verdict's reminder).

| Card | Variant | Notes |
|---|---|---|
| Conditions: `Blinded`, `Charmed`, `Deafened`, `Frightened`, `Grappled`, `Incapacitated`, `Invisible`, `Paralyzed`, `Petrified`, `Poisoned`, `Prone`, `Restrained`, `Stunned`, `Unconscious` | — | `many`; add with `^AddDependent` when your card imposes them |
| `Can't Move`, `Can't Speak`, `Can't Cast` | — | `many`; add with `^AddDependent`. Can't Move keeps every speed at 0. The cast gate reads the other two: with Can't Cast it confirms any spell; otherwise, with Can't Speak, a Verbal spell, unless the cast carries the `NoVerbal` mark (a card's `cast.before` sets it for a cast without Verbal: Subtle Spell). Each can be cast anyway |
| `Exhaustion` | — | `unique`, holding its level: −2 per level on D20 Tests, −5 ft Speed per level, a long rest lowers it by one, level 6 is death. Adding it again raises the level (its `effect.before` catches the re-add), so a card imposes a level with `0 "Exhaustion" ^AddEffect`; Edit sets it directly |
| `Concentration` | the spell | installed by the engine; its save sets the `Concentration` mark on the frame around the save, so a rider's `roll.before` sees it whichever card runs first (War Caster). It ends by its spell's `duration` (§K.2), taking everything the spell added |
| `Untrained Armor` | — | installed by the engine while you wear armor you aren't trained with: Disadvantage on D20 Tests with STR or DEX (`roll.before`); the cast gate confirms any spell |
| `Spell` | the spell | `many`; the generic "Spell (Name)" row |
| `Resistance`, `Immunity`, `Vulnerability` | damage type, 0 = all | `many`; `"Fire" "Resistance" ^AddDependent`, a row of its own ("Resistance (Fire)"). A card granting several types may instead call `^Resist` in its own `damage.before` (Stoneskin) |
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
  `"Cast on yourself?" "Other" "You" ^Confirm` (You, the likely answer, second and
  pre-selected; Other returns 1); on You add the spell's effect card, on
  Other the generic row (`"Name" "Spell" ^AddDependent`), or nothing for a
  Concentration spell, whose Concentration row already tracks it. Don't set E. Skip the
  question when `"Stored" ^Context` is set: a stored spell takes effect on you. A buff
  that would do nothing on you the app can automate (Feather Fall) asks nothing: set E.
- **A spell's effect card that can also be added by hand** (an ally cast it on you)
  carries the duration's expiry itself (§K.2): there's no Concentration of yours to
  end it. When you cast it, your Concentration ends it first.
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
  `^AskNumber`: setup rows open when the player adds the card. Not a DC: a save is
  Pass or Fail by the DM's word.
- **A spell that holds you with a repeated save** (Hold Person, Slow on you) is an
  effect for you: its condition as a dependent (`0 "Paralyzed" ^AddDependent`), and a
  `turn.end` save that removes the effect on a pass, answering the shared questions it
  knows (`{"SaveSource" "Spell" "SaveCondition" "Paralyzed"} [ "WIS" 0 "Hold Person:
  repeat the save" ^SaveRoll ] ^WithContext 1 = [ ^RemoveSelf ] ?`). A player told to make the save from the
  menu instead removes it by hand on a pass; don't add a question to every save.
- **A condition with a way out on your turn** (Grappled's escape) offers it in
  `action.list`: the check, then `^RemoveSelf` on a pass; it returns done unless the
  roll was dismissed (`: 1 = [ ^RemoveSelf ] ? 0 < 0 =`). Put that code in the card's
  Use (`onuse`) and offer `[ ^UseSelf ]`, so it also works out of combat from the
  Effects page.
- **An end condition the app can't see** (Witch Bolt's "if the target is out of range")
  goes in the effect's description, and in its offer's detail when it has one; the
  player removes the row.
- **A doubled stat** (Haste's Speed): a stored delta equal to the current base value,
  re-checked at `turn.start` so later changes (Exhaustion) follow.
- **An instance added during a hook** (Haste's lethargy in `onremove`) doesn't get that
  same firing. `onremove` may add effects (`^AddEffect`) that outlast the card.
- **Dice an offer adds start unrolled,** and the dialog returns to [Roll], which rolls
  only the unrolled dice; an offer that
  should roll them at once calls `^RollDice` itself (Lucky).
- **A Reaction spell whose trigger the app can't see** (Counterspell: another creature
  casting) needs nothing beyond `time: React`: it's in React.
- **A consumable whose effect lasts** (Potion of Climbing) adds it with `^AddEffect`: the
  unit is used up, so a dependent would go with it.
- **Damage split between targets** (Magic Missile's darts) is one roll with a group per
  part (`{ {1 4 1 "Force"} … } ^DamageRolls`), so the player can read each part.
- **Moving a mark** (Hex, Hunter's Mark: "a Bonus Action to move it") is an entry on the
  effect, so it shows only while the mark exists: `[ 1 ]` spends the Bonus Action.
- **"This damage follows an attack":** `"Attack" ^Context 0 = 0 =`.
- **A container's rules** (Bag of Holding) are prose; taking an item out in combat is the
  standard Utilize action. Removing a container removes its contents; an item inside one
  is still listed and usable.
- **A choice in Defend is usually also the effect's Use** (Mirror Image's roll): the
  same code through `^UseSelf`, for the player who looks at the row instead.

### K.2 Expiry idioms

| Rules text | Idiom |
|---|---|
| "until the start of your next turn", "1 round" | `duration: 1 rnd`: your next turn's start ends it (the ttl drops before `turn.start`), and so does combat's end, which ends everything under a minute |
| "until the end of your next turn" | `duration: 2 rnd` (it must outlast the next turn's start), a flag set at `turn.start`, and `turn.end` removes it when the flag is set; combat's end ends it too |
| "on each of your later turns" | a flag set at `turn.start` (so not the turn you cast it), gating the offer (Witch Bolt's arc) |
| any length of time (a `duration` on the card, or its spell's) | nothing: the effect's ttl counts down in combat and at rests and ends it (model.md "Durations"); its row shows the time left |
| a `many` group that all ends at once | each instance removes itself (time-based hooks run for every instance) |
| "until you finish a long/short rest" | `longrest.end` / `shortrest.end` |
| "once per turn" | a `turn` pool: `used: pool [1] turn`. It refills when your turn starts and when combat ends; on other creatures' turns, or out of combat, the player corrects it by Edit |
| a state that only exists in a fight (Hidden, Cover, Dodging) | `combat.end`: remove it, or offer to (`"Combat over: remove Hidden?"`) |

**Concentration** counts down its spell's duration, and ending it takes everything
the spell added with it; the spell's own effects need no expiry of their own. Concentration also always ends at a long rest:
you sleep through one, and "during sleep, you have the Unconscious condition"
(free rules, Long Rest). **A spell that lasts longer when upcast** (Hunter's
Mark: 8 hours at levels 3–4, 24 at 5+; Magic Circle) sets `Duration` on its cast in
`cast.before` (any length of time, §C.3), which every cast fires, so it checks its own name first:
```
cast.before: \ "Hunter's Mark" = 0 = [ _ ] ? : 5 < [ 3 < [] ? "8 hr" "Duration"
  ^SetContext ] ? _ "24 hr" "Duration" ^SetContext
```
A spell with its own effect card (Magic Circle) has its effect read the cast in
`onadd` (`"Duration" ^Context`, or `"CastLevel" ^Context`) and expire by that; nothing
else reads `Duration` for it.

### K.3 Things to avoid

- Duplicating a shared effect card.
- Menus or questions in `onadd`.
- Absolute stat sets without restoring.
- Giving an offer the same label as an engine entry in the same list (two "Fire
  Bolt" rows in the Magic list). Offers with the same label collapse to one; an attack
  offer named for its spell sits in a different list, so it's fine.
- Rolling your own crit doubling: the engine doubles damage dice on a crit.
- A prompt that usually doesn't matter when it appears: a question on every save or
  every hit for a rule that applies to a few of them.
- A reminder inside a flow your card keeps the player from starting (Feather Fall
  asking about falling damage, Circle of Power asking about damage after a passed
  save).
- Asking the player for a DC only so a roll can be judged (§H.8).
- Setting `ActionUsed`, `BonusActionUsed` or `ReactionUsed` yourself: `^SpendTime`.
- A save DC in an `^Alert`: §K.4.
- Your own Pass button on a roll: act on the verdict (`roll.verdict`).
- **Breaking a character who already has the card.** Saves know cards, variants and state
  slots by name, and keep what the card already did ("save format.md", "Compatibility").
  Renaming or removing any of these, changing what a slot's value means, or changing an
  amount `onremove` takes back, needs a conversion in the engine first.

### K.4 Another creature's save

The creature rolls at the table; the card asks for the save and says what comes of it.

- **With damage:** ask in the damage roll (`^SaveNote`), then alert both results with
  their numbers, a failure first. Regal Presence's Use:
  ```
  "WIS" SpellSaveDC ^SaveNote
  4 6 0 "Psychic" ^DamageRoll : 0 < [ _ 0 ] ?
  : 2 / "DC Fail: %d damage, Prone. You may push 10 ft\n\nDC Pass: %d damage" ^Alert 1
  ```
- **Without damage:** `^TargetSave`, then do what its answer means: add the effect,
  alert the result, or nothing.
  ```
  "WIS" SpellSaveDC ^TargetSave 0 = [ "Frightened for 1 minute" ^Alert ] ?
  ```
- The results say what the save does, in fragments (§E.10), never the DC again.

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
time: React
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
Magic Missile makes no attack roll, so its damage is where Shield's second rule
applies; the question is narrow (Force damage while Shield is up) and has to be asked,
since Eldritch Blast is Force too.

**Ally-targetable buff (Mage Armor).** The target question goes in `onuse`, since
the slot is spent whatever the target. A choice made after paying must not be
dismissible, or the slot is lost for nothing: two options are a `^Confirm` (Fire
Shield's [Warm] [Chill]); a `^Menu` goes in `cast.before`, handing its answer on with
`^SetContext` and `^Prevent`ing on a dismissal. A question whose answer can cancel the cast
goes in `cast.before` instead, and hands its answer on with `^SetContext`. A buff on
several targets (Bless, Aid) asks "Are you one of the targets?" the same way: yes adds
its effect, no adds the generic Spell row (nothing for a Concentration spell).
```
=S Mage Armor
level: 1
school: Abjuration
time: Action
range: Touch
duration: 8 hr
flags: VS
classes: Sorcerer Wizard
onuse: _ "Cast on yourself?" "Other" "You" ^Confirm
  [ "Mage Armor" "Spell" ^AddDependent ] ?
  0 "Mage Armor" ^AddDependent

=E Mage Armor
state: { on: 0 }
onadd: ArmorType 0 = [ ArmorBase 3 + "ArmorBase" ^SetStat 1 "on" ^SetState ] ?
onremove: "on" ^GetState [ ArmorBase 3 - "ArmorBase" ^SetStat ] ?
equip.after: _ _ ArmorType 0 > [ ^RemoveSelf ] ?
longrest.end: ^RemoveSelf
longrest.rows: { { "Mage Armor ends" [ 0 ] 0 0 {} } }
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
onuse: 1 "uses" ^Spend 0 = [ 0 ] ?
  "DEX" SpellSaveDC ^SaveNote CantripBonus 10 0 "Fire" ^DamageRoll
  : 0 < [ _ 1 ] ?
  : 2 / "DC Fail: %d damage\n\nDC Pass: %d damage" ^Alert 1
```
(A refused `^Spend` alerts and backs out: done 0.)

**Optional offer (Lucky):** Advantage once the d20 has rolled (the player sees the
roll, then decides), and Disadvantage on an attack against you in Defend, which
spends no reaction.
```
state: { luck: pool [PB] long }
roll.actions: ^TestDice : # 0 = [ _ {} ] ?
  0 @ "value" ^DieInfo 0 = [ {} ] ?
  "luck" ^Remaining 1 < [ {} ] ?
  "Advantage" ^HasFlag [ {} ] ?
  { { "Lucky" [ 1 "luck" ^Spend _ "Advantage" ^SetFlag ^RollDice ] 0 1 } }
defend.list: "luck" ^Remaining 1 < [ {} ] ?
  { { "Lucky: Disadvantage on the attack" [ 1 "luck" ^Spend ]
    "luck" ^Remaining "%d left" ^Format 1 } }
```

**One button, a menu inside (Portent):**
```
state: { d1: 0, d2: 0 }
longrest.end: 20 ^Rand "d1" ^SetState  20 ^Rand "d2" ^SetState
roll.actions: ^TestDice : # 0 = [ _ {} ] ?
  0 @ "value" ^DieInfo 0 > [ {} ] ?
  "d1" ^GetState "d2" ^GetState + 0 = [ {} ] ?
  { { "Portent" [
    "Portent: replace the d20 with" { "d1" ^GetState "%d" ^Format  "d2" ^GetState "%d" ^Format } ^Menu
    : 0 < [ _ ] ?
    { "d1" "d2" } \ @
    : ^GetState : 0 = [ _ _ "That foretelling roll is used" ^Alert ] ?
    ( 0 \ ^SetState
    ^TestDice [ ) : ( ^SetDie ] ^Each
    ) _ ^RollDice ] 0 1 } }
```
(A used die reads 0; picking it alerts. The foretold value stays on the aux stack
while `^Each` sets every test d20 to it.)

**Automatic fix on fresh dice (Elemental Adept, the damage type as its variant):** a
spell's damage roll that deals the chosen type turns each fresh 1 into a 2, guarded
against a type not yet picked.
```
roll.after: ^Variant 0 = [] ? "Kind" ^Context "Damage" = "Spell" ^Context 0 = 0 = & 0 = [] ?
  ^Dice [ "type" ^DieInfo ^Variant = ] ^Filter # 0 = [] ?
  ^Dice [ : "fresh" ^DieInfo \ "value" ^DieInfo 1 = & ] ^Filter [ 2 ^SetDie ] ^Each
```
A rider on one type checks the dice, since a roll can mix types: "this roll deals
Piercing" is `^Dice [ "type" ^DieInfo "Piercing" = ] ^Filter # 0 >`.

**Recurring damage on other creatures' turns (Cloudkill):**
```
=S Cloudkill
…
flags: VSC
onuse: "CON" SpellSaveDC ^SaveNote 8 0 "Poison" ^DamageRoll
  [ : 0 < [ _ ] ? : 2 / "DC Fail: %d damage\n\nDC Pass: %d damage" ^Alert ] .
  0 "Cloudkill" ^AddDependent

=E Cloudkill
state: { origin: {} }
onadd: ^CaptureContext "origin" ^SetState
onuse: "origin" ^GetState [ "CastLevel" ^Context [ : 0 = [ _ 5 ] ? ] .
  "CON" SpellSaveDC ^SaveNote 8 0 "Poison" ^DamageRoll : 0 < [ _ 0 ] ?
  : 2 / "DC Fail: %d damage\n\nDC Pass: %d damage" ^Alert 1 ] ^WithContext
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

**Reaction to having been damaged (Hellish Rebuke):** asked only when it could be
used; the cast spends the reaction.
```
damage.after, prepared: _ "Combat" ^Context 0 = [] ? ReactionUsed [] ?
  "Cast Hellish Rebuke at the attacker?" "Cast" "No" ^Confirm 0 = [] ?
  "Hellish Rebuke" ^Cast _
```

**A rule on the verdict (Circle of Power):** the player presses Pass as usual; the
reminder comes then, only on saves against magic.
```
=E Circle of Power
roll.before: "Kind" ^Context "Save" = 0 = [] ?
  "SaveSource" ^Ask "Nonmagical" = [] ?
  "Advantage" ^SetFlag
roll.verdict: "Kind" ^Context "Save" = 0 = [ _ ] ? 1 = 0 = [] ?
  "SaveSource" ^Ask "Nonmagical" = [] ?
  "Circle of Power: a save for half damage takes none" ^Alert
```
(`SaveSource` was answered in `roll.before`, so it isn't asked again.)

**Defend: an always-on rule and a reaction (Blur, Shield):**
```
=E Blur
defend.list: { { "Blur: attackers have Disadvantage" [ 0 ] 0 0 } }

=S Shield
defend.list, prepared: { { "Shield" [ "Shield" ^Cast 0 < 0 = ] "+5 AC" 1 } }
```
The Shield spell's cast spends the reaction (its `time` is Reaction) and its `onuse`
alerts the new AC.

**"1 minute" in turns:**
```
state: { turns: 10 }
viewdef: [ "turns" ^GetState ] ^Value " turns" ^Label
turn.start: "turns" ^GetState 1 - : "turns" ^SetState 0 > [] ? ^RemoveSelf
shortrest.end: ^RemoveSelf
longrest.end: ^RemoveSelf
shortrest.rows: { { "X ends" [ 0 ] 0 0 {} } }
longrest.rows: { { "X ends" [ 0 ] 0 0 {} } }
```

**Picks (a background):** the slot holds the picked names; the row takes back the old
grants, asks again with the old picks checked, stores the answer and grants it.
```
state: { skills: {}, asi: {} }
setup: {
  { "Skills" [
      "skills" ^GetState [ "Skill" \ 1 ^LoseProf ] ^Each
      "Choose Skills" {{"Arcana" "Arcana"} {"History" "History"}} 2 "skills" ^GetState ^Choose
      : "skills" ^SetState [ "Skill" \ 1 ^GainProf ] ^Each 1
    ] 0 1 {"skills"} }
  { "Ability Scores" [
      "asi" ^GetState ^RevertStats
      {"CON" "INT" "WIS"} 3 2 20 "asi" ^GetState ^AbilityBumps
      : "asi" ^SetState ^ApplyStats 1
    ] 0 1 {"asi"} } }
onremove: "skills" ^GetState [ "Skill" \ 1 ^LoseProf ] ^Each  "asi" ^GetState ^RevertStats
```
Fixed proficiencies need no row: `onadd: "Tool" "Calligrapher's Supplies" 1 ^GainProf`,
and `onremove` the same with `^LoseProf`. A choice of items builds its options from
`^ItemQuery` (§H.11), so a scanned tool appears: `{"tag" "Artisan's Tools"} ^ItemQuery`
for the Artisan's Tools, `{"parent" "Musical Instrument"}` for an instrument.

**A fixed increase** (one ability, no choice) needs no row: `onadd: STRBase 20 < [ {"STRBase"
1} : "asi" ^SetState ^ApplyStats ] ?`, and `onremove` reverts `"asi"`. The cap compares
the base score.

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
time: Bonus
onuse: 2 4 2 0 ^HealRoll 0 < [ 0 1 - ] ? 1
```

**An item that casts a spell (a wand):** the item's Use casts with `^CastAt`, so anyone
holding it can, known spell or not; the charges are its pool. Spend them once the cast
went ahead.
```
=I Wand of Magic Missiles
flags: holdable
state: { charges: pool [7] long [6 ^Rand 1 +] }
onuse: ^Equipped 0 = [ "Hold the wand first (Equip)" ^Alert 0 1 - ] ?
  "Wand: spend how many charges?" { "charges" ^Remaining 3 ^Min [ 1 + "%d charge(s)" ^Format ] ^Times } ^Menu
  : 0 < [ _ 0 1 - ] ? 1 +
  : ( "Magic Missile" \ ^CastAt 0 < [ ) _ 0 1 - ] ? ) "charges" ^Spend _
  "charges" ^Remaining 0 > [ 0 ] ?
  { {1 20 0} } "Wand of Magic Missiles: last charge" ^RollPool 1 = 0 = [ 0 ] ?
  "The wand crumbles into ashes" ^Alert 1
```
(`cast.methods` is for a feature's other way to cast a spell you know: Magic
Initiate's free cast.)

**Magic weapon with a special attack, gated on "this weapon":**
```
roll.actions, attuned: "Kind" ^Context "Damage" = "Weapon" ^Context ^Self = &
  0 = [ {} ] ?
  { { "Vampiric Strike" [ … ] 0 1 } }
```

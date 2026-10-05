# Batch 05 notes

48 item cards from the batch, plus 3 companion effects I added (`=E Perfume`,
`=E Antitoxin`, `=E Basic Poison`): 51 cards in total.

## Per-card issues

### Acid, Alchemist's Fire, Holy Water, Oil (thrown consumables)
- **Problem:** the rules say "when you take the Attack action, you can replace one attack
  with throwing…". The natural home is the attack list (`attack.list` offer). But an
  offer's action can't use up one unit of the stack: no verb removes or consumes an item,
  and only `onuse`'s `-- consumed` return does that. `"Acid" -1 ^AddItem` isn't documented
  (and negative numbers have to be written as `0 1 -`).
- **What I did:** put the throw in `onuse`. It confirms with the DC (`8 ModDEX + PB +`),
  rolls the damage, and returns 1. Cancelling at the confirm returns 0. The damage roll
  happens even if the target saves, and the vial is used up either way.
- **Needed:** either a `^Consume`/`name n ^RemoveItem` verb, or a way for an offer
  (attack/bonus action) to invoke the item's own Use (e.g. `^Self ^UseItem`). The same gap
  affects Antitoxin's and Basic Poison's Bonus Action.
- **Save-DC formula:** the guide has `SpellSaveDC` but no stat for an item's "8 + DEX + PB"
  save DC. Writing it inline works, but these cards would read better with a shared stat
  (e.g. `ItemSaveDC`) or a documented idiom.
- **Oil:** the "+5 Fire damage if the oiled target takes Fire damage within 1 minute" part
  affects another creature, but it's triggered by *your* Fire damage rolls (a wizard has
  many). A companion effect could offer "+5 Fire (oiled target)" on Fire damage rolls and
  end at combat end. I left it as a reminder because the blank file holds only the item and
  the guide says not to track other creatures. It could arguably be raised to Assist.

### Antitoxin
- Implemented a companion effect: `roll.before` on saves asks the shared `"SaveCondition"`
  question and grants Advantage when the answer is Poisoned.
- **Unclear:** does `^Ask "SaveCondition"` prompt the player on *every* save while the
  effect is active, or only when something else has already asked? If it prompts every
  time, a 1-hour buff nags on each save. The guide should say when the question is
  actually shown, and whether the save flow pre-fills it (e.g. from a spell's
  `SaveCondition`).
- **Duration:** 1 hour isn't modeled. I end the effect at `shortrest.end` and
  `longrest.end`, since a short rest is 1 hour. That's a heuristic worth documenting as a
  convention ("1 hour" → ends on any rest), if the authors agree.
- I used `^AddEffect` rather than `^AddDependent` deliberately. If the vial was the last
  in the stack, a dependent would be removed when the stack instance disappears.
  **Unclear:** does a stack that reaches 0 remove its instance (and cascade its
  dependents)? The guide never says what happens to a stackable item at count 0.

### Perfume
- Same shape as Antitoxin (companion effect, rest-based expiry). It's an Advantage gated on
  a table judgment (an Indifferent Humanoid within 5 ft), so `roll.before` asks with a
  `^Confirm` on Persuasion checks only.
- **Ambiguous:** whether one vial is single-use. I return 0 (not consumed), so the player
  removes it by hand.

### Basic Poison
- Companion effect with a `roll.actions` offer on weapon damage rolls of Piercing or
  Slashing type: it adds 1d4 Poison and then asks whether the coating is used up.
- **Problems:**
  - The app doesn't know *which* weapon is coated. Effects can't receive a parameter from
    the item that adds them; there's no way to pass the picked weapon or item into the new
    effect's state. A variant could carry a name hash, but not an instance.
  - "Up to three pieces of ammunition" is a count, but there's no way to seed the effect's
    state from the adder. Asking "used up?" is the workaround.
  - "Lasts 1 minute" → I offer removal at `combat.end`.
- **Needed:** a way to pass data to an added effect (e.g. `value variant name
  ^AddEffectWith`, or let `onadd` read the adder's context, such as a `"Weapon"` key).

### Magnifying Glass, Map, Pole, Portable Ram (conditional check bonuses)
- **Problem:** each rule is mandatory once it applies ("grants Advantage", "+5 bonus"), but
  whether it applies is a table judgment ("inspecting a highly detailed item", "the place
  the map represents", "breaking down a door", "a High or Long Jump"). The guide's rule
  "mandatory → roll.before" would mean a `^Confirm` on every matching check while the item
  is in the pack, which is very naggy for Magnifying Glass (it would fire on every ability
  check). I used **offers** instead, gated on the relevant check kind, skill or ability.
  For Perfume and Antitoxin, which are narrow and short-lived, I used `roll.before` with a
  confirm or ask.
- **Guide gap:** add a convention for "mandatory but conditional on a table fact". My
  suggestion: an offer if the gate is broad or the item is long-lived, a confirm if it is
  narrow and temporary.
- **Flat bonus:** the guide has no documented way to add a flat number to an open roll.
  I used `0 0 5 0 ^AddDice` (a group with no dice and mod 5). It needs confirming that a
  group with num 0 / die 0 is legal, or a documented idiom (e.g. `n ^AddMod`).
- **Advantage via an offer:** I gated it on the d20 being unrolled and only call
  `^SetFlag`. The Lucky example sets the flag *after* the roll and calls `^RollDice`.
  The guide should say whether `"Advantage" ^SetFlag` before rolling adds the second d20
  as unrolled (so the normal roll rolls both), as I assumed.
- **Portable Ram:** "One other character helping gives you Advantage" is really the generic
  Help action. I asked about it inside the same offer.

### Manacles, Rope (menus of checks)
- Use opens a `^Menu` of the named checks and rolls each with `^CheckRoll`.
- **Unclear:** the hash to pass as a skill name to `^CheckRoll`. Is it `"SleightOfHand"`
  (the stat name) or `"Sleight of Hand"`? The context table's example `"Stealth"` doesn't
  disambiguate multi-word skills. The same question applies to tools (`"Thieves' Tools"`
  vs `"ThievesTools"`). The stat convention strips spaces and apostrophes, but the
  context table says "a tool name". I used `"SleightOfHand"` and `"Thieves' Tools"`, which
  is inconsistent by necessity.
- **Manacles:** the rules text says only "a DC 13 check" for binding. I used Sleight of
  Hand from PHB knowledge.
- Several of these checks are made by *another* creature (escape, burst), but a player
  might be the one bound. I offered all of them and let the player choose.
- **Not done:** removing your own Restrained on a successful escape. Doable with a nested
  `[ … ] .` wrapper, but the guide gives no pattern for "on a pass, offer to end
  condition X". It would be a nice documented idiom.

### Torch
- **Problem:** the attack deals a flat "1 Fire damage". The `weapon:` syntax requires
  `NdM`, so I wrote `1d1 Fire simple`. Two issues remain:
  - The engine presumably adds the ability modifier to weapon damage, which the torch
    shouldn't get.
  - It's unclear whether a `stackable` item can carry `weapon:` at all.
- **Needed:** a flat-damage form (`weapon: 1 Fire simple`) and/or a `nomod` property.
- Light and the 1-hour burn are not modeled: light sources aren't in the model. A torch
  could "Use: light one" (consume 1), but then it couldn't be attacked with, so I left it.

### Spellbook
- **Problem:** the spellbook is central to the wizard, but the guide says nothing about
  how the Spellbook *item* relates to the engine's spellbook (learned spells).
- Copying cost: Use asks the spell level (1..`MaxSpellLevel`), `^Pay`s 50 × level, and
  reminds of the hours. The player then adds the spell by hand.
- **Not used:** `^PickSpell` / `^LearnSpell`.
  - `^LearnSpell` makes the spell owned by Self. Copied spells would then vanish if the
    book item is removed, while class-granted spells would not, which is inconsistent.
  - `^PickSpell`'s `filter` argument and its cancel value are undocumented.
- **Losing the book:** "you can prepare only from spells stored elsewhere" can't gate
  preparation; I added an `onremove` `^Alert`. But `onremove` also fires on selling or
  deleting the item, so it might be noisy.
- **Needed:** a documented filter for `^PickSpell` (e.g. "Wizard spells of level ≤ N not
  known"), its cancel return, and a way to learn a spell owned by the character rather
  than the item.

### Shield
- **Ambiguous:** the guide's Armor pattern says `flags: wearable` for `armor: shield 2`,
  but a shield is held. I followed the guide.
- **"Only one shield at a time":** I added an `equip.before` confirm when
  `WieldingShield > 0`. This assumes:
  - the engine increments `WieldingShield` for `armor: shield`;
  - `equip.before` runs before that increment;
  - `equip.before` (scope assigned) fires for this item's own equip with the item
    instance comparable to `^Self`.

  None of this is stated. If the engine already enforces one shield, the hook is
  redundant.

### Armor (all 12 suits)
- **Assumed:** the engine handles the `stealth` (Disadvantage on Stealth while worn) and
  `str N` (−10 Speed below that Strength) options of `armor:`, since the syntax exists.
  The guide only says "you don't write code" for `ArmorBase`/`ArmorDexCap`. It should
  state explicitly what `armor:` implements:
  - Stealth Disadvantage;
  - the Speed penalty;
  - the `WearingArmor` counter;
  - the 2024 untrained-armor penalties (Disadvantage on STR/DEX D20 Tests, can't cast
    spells), which matter a lot for a wizard.
- **Unclear:** whether armor needs `flags: wearable` *and* `armor:`, or whether `armor:`
  implies wearable. I set both, per the pattern.

### Priest's Pack, Scholar's Pack
- The description begins "Contains: Backpack, …", which looks like a `key: value`
  attribute line. I put a blank line between attributes and description (as the guide's
  example does). The guide should say whether a blank line is what ends the attributes,
  or whether an unknown-key line like `Contains:` would be misparsed.
- **Unclear:** whether a pack should have `flags: container` (it unpacks into a Backpack
  plus contents). I left it without.
- Item names like `"Ink Pen"`, `"Book"`, `"Blanket"` must match other cards exactly. I
  can't verify them under the test rules.

### Paper, Parchment, Pole, Signal Whistle, String, Tinderbox, Torch, Oil, Rations, Basket, Bucket
- Prices below 1 GP round to 1 per the guide. Note the side effect: a Pole (5 CP) costs
  the same as a Map (1 GP), and Paper (2 SP) costs 10× its value.

### Rations
- No rules text; I gave a Use ("Eat one day of Rations?") that uses up one, so the count
  is tracked. Optional; harmless.

### No-mechanic items (Mirror, Robe, Shovel, Signal Whistle, Spyglass, String, Tent, Tinderbox, Traveler's Clothes, containers)
- These have only category, price and flags, with a comment saying why. Track tier is the
  inventory row itself.
- The guide should state explicitly that the inventory row satisfies "at least Track" for
  mundane items.

## General

1. **Items can't consume themselves outside `onuse`.** Every "as a Bonus Action / replace
   one attack" consumable wants an offer in `attack.list` or `bonusaction.list`, but only
   `onuse` can use up a unit. A consume verb, or "invoke my Use" from an offer, would
   lift several cards to proper Automate/Assist placement.
2. **Passing data to added effects.** Effects added by items or spells can't receive
   parameters, such as which weapon or how many pieces. This needs `^AddEffect` with
   initial state, or an `onadd` that can read the adder.
3. **Conditional-but-mandatory bonuses** (most item check bonuses) need a convention:
   offer vs `roll.before` confirm. The current "mandatory → roll.before" rule produces
   nagging when the condition is a table fact.
4. **Flat modifiers to an open roll** have no documented verb. I used `0 0 n 0 ^AddDice`
   without knowing it's legal.
5. **Name hashes for skills and tools in `^CheckRoll` and the `Skill` context**: are they
   spaced (`"Sleight of Hand"`) or stat-style (`"SleightOfHand"`)? This needs one
   documented rule.
6. **What the `armor:` attribute implements** (Stealth, Speed, counters, training) should
   be listed explicitly. Wizards in armor are an important edge.
7. **Durations of "1 hour" / "1 minute" on self effects:** suggest documenting a standard
   expiry heuristic. Mine: 1 minute → offer removal at `combat.end`; 1 hour → remove on
   `shortrest.end`/`longrest.end`.
8. **Stackable items at count 0**: does the instance disappear (cascading dependents)? This
   decides `^AddEffect` vs `^AddDependent` for consumables. Documenting it would help.
9. **Companion cards for items:** the guide talks about companions for spells. It should
   say explicitly that items may carry companion effects (potions, oils, poisons), and
   that the effect should be added with `^AddEffect` so it survives the consumed item.
10. **`weapon:` lacks flat damage** (Torch; also improvised weapons, Blowgun-style 1
    damage).
11. **Price rounding** (min 1 GP) loses information for cheap gear. If the economy ever
    matters, consider storing CP.
12. **Small guide clarifications:**
    - the action contract for `roll.actions` offers isn't stated (I assumed `--`);
    - whether `#` comment lines may appear inside a multi-line attribute's continuation;
    - that a blank line separates attributes from the description.

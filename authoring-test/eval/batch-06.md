# Batch 06 evaluation: containers, magic items, tools (48 cards)

The author was given `support/card authoring.md` only. Each card was compared against
its blank input, its `res/` original, and the 2024 PHB/DMG. I traced every code
attribute's stack contract by hand. No author-added companion cards in this batch.

Overall this is a strong batch. I found **no stack-contract bugs** on any path, every
price checks out against the 2024 PHB (with rounding of sub-GP prices as the guide
specifies) and the 2024 DMG rarity table, and every DC/ability on the 26 tools is
right. The problems are almost all gaps in what the guide documents about items.

## Per-card grades

| Card | Grade | Tier reached | vs original | Issues |
|---|---|---|---|---|
| Flask | A | Track | better (adds price) | 2 CP → `price: 1` per the guide's rule (the 100x inflation comes from the guide, not the author). |
| Glass Bottle | A | Track | better (price) | — (2 GP ✓) |
| Iron Pot | A | Track | better (price) | — (2 GP ✓) |
| Jug | A | Track | better (price) | 2 CP → 1 (guide rule). |
| Map or Scroll Case | A | Track | better (price) | — (1 GP ✓) |
| Pouch | A | Track | better (price) | 5 SP → 1 (guide rule). |
| Quiver | A | Track | better (price) | — (1 GP ✓); ammunition left as prose, as the guide says. |
| Sack | A | Track | better (price) | 1 CP → 1 (guide rule). |
| Vial | A | Track | better (price) | — (1 GP ✓) |
| Waterskin | A | Track | better (price) | 2 SP → 1; dehydration left as prose (correct, since time isn't modeled). |
| Amulet of Health | A | Automate | better | Uses a delta `19 CON - [ : 0 < [ _ 0 ] ? ] .` instead of the original's absolute set-with-restore, so it composes with other CON changes. Gated on equipped AND attuned; every off path (`onunequip`/`onunattune`/`onremove`) reverses it idempotently. Re-syncs in `levelup.after, attuned:` and `onedit` so an ASI doesn't leave a stale delta. Stack is clean on all paths. Remaining weaknesses are model gaps: no ability-score floor stat, and no "stat changed" hook. The apply code is duplicated in 4 attributes. Rare = 4000 ✓. |
| Bag of Holding | A | Track + Assist reminder | better | Adds `flags: container` and the 400 price. The `action.list` offer "Retrieve from Bag of Holding" only `^Alert`s. It's harmless, but it overlaps the standard Utilize action the model already lists and adds clutter, so it's marginal value. Astral/air rules are correctly left as prose. |
| Bracers of Defense | A | Automate | better | Uses `ACBonus` rather than writing `AC` directly. The `should − on` diff (`: "on" ^State - 2 * ACBonus + "ACBonus" ^SetStat "on" ^SetState`) is idempotent. `equip.after: _ _ …` re-evaluates when armor or a Shield is donned or doffed, which the original explicitly couldn't do. It depends on `armor:` items bumping `WearingArmor`/`WieldingShield`. The guide implies this but never says it, and the old Shield cards bumped the counters by hand. Rare = 4000 ✓. |
| Cloak of Elvenkind | A | Automate | better | `roll.before, attuned:` gated on `^Equipped`, Check, Stealth and DEX sets Advantage (mandatory → automatic; the original used an optional button). The Disadvantage on others' Perception is correctly left as prose. The 2024 "hood up / Bonus Action" clause isn't in the given text, so not penalized. Uncommon 400 ✓. |
| Cloak of Protection | A | Automate | better | `ACBonus` + six `SaveXXX` deltas through the same idempotent diff. The stack (`should diff` carried through six `: X + "X" ^SetStat` pairs, then `_ "on" ^SetState`) balances. The author noticed death saves are saving throws and added `roll.before, attuned: "Kind" ^Context "DeathSave" = "on" ^State & [ 0 0 1 0 ^AddDice ] ?`. The 0-dice flat group matches model.md ("A group with num 0 is a flat modifier"); the guide never says so. Has `onremove` (the original had none). |
| Headband of Intellect | A | Automate | better | Same as Amulet (delta, both windows, re-sync). Uncommon 400 ✓. |
| Potion of Greater Healing | A | Automate (heal on You) / Assist (Other) | better | The guide pattern applies exactly: `4 4 4 0 ^HealRoll 0 < [ 0 ] ? 1`; dismissal keeps the potion. Uncommon consumable at half price = 200 ✓. The Bonus Action timing can't be expressed (model gap, noted). |
| Potion of Healing | A | Automate / Assist | better | `2 4 2 0 ^HealRoll` with a target question (the original always healed you). 50 GP ✓. The Bonus Action stays prose; in combat the engine marks the item Use as the Action (model gap). |
| Ring of Protection | A | Automate | better | It correctly requires worn and attuned. The original was attune-only, and the **guide's own pattern** (`onadd`/`onremove`, "use onattune when attunement is required") would also have been wrong here. Same code as Cloak of Protection, including the death-save +1. Rare 4000 ✓. |
| Shield +1 | A | Automate | better | Pure data: `armor: shield 2` + `bonus: 1`, so no code. The original hand-coded AC and `WieldingShield`. It's `wearable` per the guide, though `holdable` might fit better; the guide should settle this. Uncommon 400 ✓. |
| Spell Scroll | B | Assist | better (mostly) | The logic is correct. The `setup` row returns `0` on cancel and `1` on done, with slot `{"spell"}`. `onedit` reuses the same code wrapped in `[ … ] . _`. The `onuse` paths all leave exactly one `consumed`: unset → 0, not on list → 0, check dismissed → 0, check failed → 1, cast cancelled (interrupted) → 0, cast → 1. The DC/attack table `{ 13 13 13 15 15 17 17 18 18 19 } … @ : 8 -` reproduces every level's DC and bonus exactly. **Issues:** (1) No `viewdef`, so an inventory with several scrolls shows them all as "Spell Scroll" with no spell or level. The original drew the spell name and a level tile, so the new card is worse at Track here. (2) The spell-list `^Confirm` is asked on every use, even for spells already in the spellbook (`"known" ^SpellInfo` would skip it). (3) It uses two plain slots instead of `stored: spell`, because the guide never documents how to read or write a stored slot. Unknown: whether `setup` runs for items. |
| Wand of Magic Missiles | B | Automate | better | Pool `[7] long [6 ^Rand 1 +]` ✓. The `^AskNumber` max uses the guide's min idiom correctly. A cancelled cast spends nothing. The `$` loop spends n charges and leaves the stack empty. The last-charge d20 and `^RemoveSelf` work, and `onuse` returns 0 (the wand isn't consumed per use). The not-holding check is a confirm, not a block, which fits "player judges". **Issue:** the `action.list, equipped:` offer duplicates the whole `onuse` (`[ [ …onuse… ] . _ ]`). The model already puts magic-item Use under the Action list's **Magic** entry ("cast a spell … or use a magic item"), so in combat the wand would appear twice and the code has to be maintained twice. The guide (§8.7) only says this for spells, so the cause is the guide, but the card is still redundant. Unclear whether `^CastAt`'s built-in "unprepared spell" gate fires for a wizard who hasn't prepared Magic Missile (model ambiguity). |
| Alchemist's Supplies | A | Assist | better | `tool: INT {"Identify a substance" 15} {"Start a fire" 15}`, 50 ✓. Craft left as prose. |
| Bagpipes | A | Assist | better | CHA 10/15, 30 ✓ |
| Brewer's Supplies | A | Assist | better | INT 15/10, 20 ✓ |
| Calligrapher's Supplies | A | Assist | better | DEX 15, 10 ✓; label shortened sensibly. |
| Carpenter's Tools | A | Assist | better | STR 20, 8 ✓ |
| Cartographer's Tools | A | Assist | better | WIS 15, 15 ✓ |
| Cobbler's Tools | B | Assist | better | DEX 10, 5 ✓. The "Advantage on the wearer's next DEX (Acrobatics) check" is left as prose. The author's reason ("can't create an =E card that isn't in the batch") is wrong: the guide (§2) allows companion cards in the same file. A companion `=E` (`roll.before` Acrobatics → Advantage, then `^RemoveSelf`), added by hand when you cobble your own boots, would give at least Track. There's no post-Utilize hook to add it automatically, which is a model gap. |
| Cook's Utensils | A | Assist | better | WIS 10/15, 1 ✓ |
| Dice | A | Assist | better | WIS 10/20, 1 SP → 1 ✓ |
| Disguise Kit | A | Assist | better | CHA 10, 25 ✓. The description starts with `Ability:` (a parser hazard; see Patterns). |
| Dragonchess Set | A | Assist | better | WIS 10/20, 1 ✓ |
| Drum | A | Assist | better | CHA 10/15, 6 ✓ |
| Dulcimer | A | Assist | better | CHA 10/15, 25 ✓ |
| Flute | A | Assist | better | CHA 10/15, 2 ✓ |
| Forgery Kit | A | Assist | better | DEX 15/20, 15 ✓. The description starts with `Ability:`. |
| Glassblower's Tools | A | Assist | better | INT 15, 30 ✓ |
| Herbalism Kit | A | Assist | better | INT 10, 5 ✓. The description starts with `Ability:`. |
| Horn | A | Assist | better | CHA 10/15, 3 ✓ |
| Jeweler's Tools | A | Assist | better | INT 15, 25 ✓ |
| Leatherworker's Tools | A | Assist | better | DEX 10, 5 ✓ |
| Lute | A | Assist | better | CHA 10/15, 35 ✓ |
| Lyre | A | Assist | better | CHA 10/15, 30 ✓ |
| Mason's Tools | A | Assist | better | STR 10, 10 ✓ |
| Navigator's Tools | A | Assist | better | WIS 10/15, 25 ✓. The description starts with `Ability:`. |
| Painter's Supplies | A | Assist | better | WIS 10, 10 ✓ |
| Pan Flute | A | Assist | better | CHA 10/15, 12 ✓ |

## Grade counts

| Grade | Count |
|---|---|
| A | 45 |
| B | 3 (Spell Scroll, Wand of Magic Missiles, Cobbler's Tools) |
| C | 0 |
| F | 0 |
| **Total** | **48** |

Every card is better than or equal to its `res/` original. The one regression is the
Spell Scroll's lost row display (spell name and level).

## Patterns

### 1. Items that must be worn AND attuned (6 of 12 magic items): MODEL + GUIDE
Amulet, Headband, Bracers, both Cloaks and the Ring each need an `on`/`delta` state
flag and 5–7 near-identical attributes (`onequip`, `onattune`, `onunequip`,
`onunattune`, `onremove`, `onedit`, sometimes `levelup.after`). The author's "compute
should-be, apply the difference" shape is correct and idempotent, so this is not an
author error. The cost is bulk and duplication risk.
- **Model:** no combined scope (`active` = equipped and, if attunable, attuned) and no
  intra-card code sharing (a named quote called by name).
- **Guide:** the Ring of Protection pattern in §12 (`onadd`/`onremove`, "or
  onattune…") is wrong for the 2024 ring, which needs worn + attuned. The guide also
  doesn't say what `^Equipped`/`^Attuned` read inside `onunequip`/`onunattune`,
  whether unequipping ends attunement, or whether removing an equipped item runs
  `onunequip`.

### 2. Absolute stat values ("your CON is 19"): MODEL
Deltas go stale when the base score changes mid-wear. The author patched this with a
`levelup.after` re-sync plus `onedit`, but there is no "stat changed" hook, and it's
unknown whether ASI rows run before `levelup.after`. An ability floor component
(`CONFloor`/`INTFloor`, analogous to `ACFloor`) would turn these into two-line cards.

### 3. Item Use and the turn economy: GUIDE (documentation) + MODEL (capability)
- **Guide:** §8.7 says Action-time spells appear in the Action list automatically, but
  not that magic-item Use is already listed under **Magic** (model.md says it is).
  Because of that gap, the Wand duplicated its entire `onuse` into `action.list`, and
  Bag of Holding added a reminder-only offer.
- **Model:** items have no `time:`, so potions (a Bonus Action in 2024) get marked as
  the Action. There's also no verb to consume one unit of Self from an offer, or to
  run Self's Use from an offer.

### 4. Undocumented roll and pool primitives: GUIDE
- A flat +N on an open roll is `0 0 N 0 ^AddDice` per model.md ("num 0 is a flat
  modifier"), but the guide never says so. The author guessed right.
- Pools have only `^Spend` (one unit), so "spend n charges" needs a `$` loop.
  `n name ^SpendN` would help (a model nicety).

### 5. Spell-carrying items: GUIDE + MODEL
- **Guide:** the `stored: spell` slot is listed but has no read/write API (the model
  names Spell Scroll as its user). The guide doesn't say whether `setup` runs for
  items, what `^PickSpell`'s filter and cancel values are, or that an item with
  per-instance identity should show it in a `viewdef` (the Scroll lost its label).
- **Model:** no "on your class's spell list" query. There's no per-cast DC/attack
  override, so the scroll can only alert its fixed DC. It's unspecified whether
  `^CastAt` skips the costly-material and unprepared-spell gates. There's also no
  unowned `^LearnSpell` for copying a scroll into the spellbook.

### 6. Item basics left undefined: GUIDE
What `flags: container` does. Which flags tools and shields take (`wearable` vs
`holdable`). Sub-GP prices (Sack 1 CP → 1 GP, a 100x inflation; prices in CP or a
coin unit would fix it). The magic-item price convention (the author used the 2024 DMG
rarity table with consumables at half, which is correct, but the guide should state it).
Whether `armor:` items bump `WearingArmor`/`WieldingShield` (Bracers depends on it;
the old shield cards did it by hand).

### 7. Description-boundary hazard: GUIDE / parser
Four tool descriptions (Disguise Kit, Forgery Kit, Herbalism Kit, Navigator's Tools)
begin with `Ability: …`, which looks like a `key: value` line. The guide should state
the boundary rule (the blank line).

### 8. Author-attributable slips (few)
- Cobbler's Tools: misread the guide as forbidding companion cards, so it skipped a
  possible Track effect.
- Spell Scroll: no `viewdef` for the scroll's identity, and it asks the spell-list
  confirm even for spells already known.
- Wand: redundant `action.list` duplicate (mostly the guide's fault, per pattern 3).

No author errors in stack contracts, delta reversal, choice placement, or
mandatory/optional classification were found in this batch.

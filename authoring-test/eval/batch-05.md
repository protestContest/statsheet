# Batch 05 evaluation

Scope: the 48 item cards in `batches/batch-05.txt`, plus the 3 companion effects the
author added (`=E Perfume`, `=E Antitoxin`, `=E Basic Poison`). That is 51 cards.

I checked every price, AC value, STR requirement, Stealth flag, damage die and DC against
the 2024 PHB. All of them are correct. Prices below 1 GP are rounded to 1, as the guide
requires. I traced the stack contract of every code attribute on every path, and none is
broken. The mistakes in this batch are placement and expressiveness problems, not
arithmetic or contract bugs.

The originals (`res/`) for the Adventuring Gear and Containers cards are almost all
stubs with no price and no code. The original armor cards use set-with-restore on `AC`,
which the new model forbids. The original consumables roll damage without showing the
DC. So nearly every card improves on its original.

## Per-card table

| Card | Grade | Tier reached | vs original | Issues |
|---|---|---|---|---|
| Magnifying Glass | A | Assist (offer: Advantage) | better | An offer on any ability check while the d20 is unrolled. This matches the model's "offer buttons … gear like the Crowbar and Map". Minor: it also appears on Initiative (a Check with `Skill "Initiative"`). The fire-lighting text is prose, correctly. |
| Manacles | B | Assist (menu of checks at DC) | better | The contract is clean (`… ^CheckRoll _ 0` on every branch, `_ 0` on cancel). Two problems: `"Thieves' Tools" 15 … ^CheckRoll` passes a tool name, but the guide documents `^CheckRoll` as taking only a "skill name or ability name", and the model routes tool checks through the tool item's own Use. The `"SleightOfHand"` hash is also a guess (the guide doesn't say). Using Sleight of Hand for the DC 13 bind is correct for the 2024 PHB. |
| Map | A | Assist (offer +5) | better | `0 0 5 0 ^AddDice` is legal per the model ("a group with num 0 is a flat modifier"), but the guide never says so. Once-per-roll gate on `"Map" ^Applied`. The model names Map as an offer button explicitly. |
| Mirror | A | Track | better (price) | — |
| Paper | A | Track | better (price, `stackable`) | 2 SP → 1. |
| Parchment | A | Track | better | 1 SP → 1. |
| Perfume (item) | A | Automate (adds effect) | better | `0 "Perfume" ^AddEffect 0`: using `^AddEffect` (a plain fact) is right. Not consuming the vial is a defensible reading (the PHB is silent), but it means unlimited applications from one 5 GP vial. Worth a convention. |
| Perfume (=E, added) | A | Assist (confirm → Advantage) | n/a (new) | `roll.before` gated to Persuasion checks, then a card-local `^Confirm`. This is correct per the guide ("anything else only your card cares about: your own ^Confirm"). The 1-hour expiry is approximated by `shortrest.end`/`longrest.end` `^RemoveSelf`, a heuristic the guide doesn't cover. |
| Pole | A | Assist (offer: Advantage) | better | Gated on an Athletics check with an unrolled d20 and no Advantage already. The 10 ft reach is prose. |
| Portable Ram | A | Assist (offer +4, ask Help) | better | Gated on a STR check, once per roll. The nested `[ … ^Confirm [ "Advantage" ^SetFlag ] ? ] ?` is fine at the tail of the action. If the offer is clicked after the d20 is rolled, the helper's Advantage is silently skipped (it's acceptable because the +4 still applies). |
| Priest's Pack | B | Track (bundle) | same | Price (33) and contents are correct, and every name resolves to an existing `=I` card. The flat `contains` loses the original's nesting, so the gear is no longer *inside* the Backpack. The guide's `contains` syntax has no nesting form (a guide gap). |
| Robe | A | Track | better | `flags: wearable` is reasonable. |
| Rope | A | Assist (menu of checks) | better | Contract is clean. The escape uses `"DEX"` because the given text says "a DC 15 Dexterity check". The 2024 PHB specifies Dexterity (Acrobatics), but this card is faithful to its input. The bind is a reminder, correctly (the condition goes on another creature). |
| Scholar's Pack | B | Track (bundle) | same | Same as Priest's Pack: the price (40) and contents are correct and all names exist, but the nesting inside the Backpack is lost. |
| Shovel | A | Track | better | — |
| Signal Whistle | A | Track | better | 5 CP → 1. |
| Spellbook | A | Assist (pay 50×level, remind hours) | better | Trace: `^AskNumber` → `: 1 < [ _ 0 ] ?` → `: 50 * ^Pay 0 = [ _ 0 ] ?` → `2 * "…%d hours…" ^Alert 0`. Every path leaves one value. The author explains why it doesn't use `^LearnSpell` (the learned spell would be owned by the item); the reasoning is sound. The `onremove` alert is reasonable. Possible gold-plating noise: it also fires when the book is sold. |
| Spyglass | A | Track | better | 1000 ✓. |
| String | A | Track | same | The original was `countable`; the new card isn't `stackable`. Harmless. |
| Tent | A | Track | better | — |
| Tinderbox | A | Track | better | — |
| Torch | B | Assist (attack entry) | better | `weapon: 1d1 Fire simple` is a workaround. The model adds the ability modifier to weapon damage, so the torch would deal 1 + STR instead of a flat 1. It also combines `weapon:` with `stackable`, which no doc covers. The author flagged both, and both are model gaps (no flat-damage or no-mod weapon form). |
| Traveler's Clothes | A | Track | better | — |
| Breastplate | A | Automate (`armor: medium 14`) | better | The original used set-with-restore on `AC`, which the model forbids. |
| Chain Mail | A | Automate (`heavy 16 str 13 stealth`) | better | Before, STR and Stealth were prose; now they come from data. |
| Chain Shirt | A | Automate (`medium 13`) | better | — |
| Half Plate Armor | A | Automate (`medium 15 stealth`) | better | — |
| Hide Armor | A | Automate (`medium 12`) | better | — |
| Leather Armor | A | Automate (`light 11`) | better | The original used `AC +1`, which double-counted against Mage Armor. |
| Padded Armor | A | Automate (`light 11 stealth`) | better | The original lost the Stealth Disadvantage. |
| Plate Armor | A | Automate (`heavy 18 str 15 stealth`) | better | — |
| Ring Mail | A | Automate (`heavy 14 stealth`) | better | No STR requirement, correctly. |
| Scale Mail | A | Automate (`medium 14 stealth`) | better | — |
| Shield | A | Automate (`armor: shield 2`) + Assist (one-shield gate) | better | Trace of `equip.before: \ ^Self = & WieldingShield 0 > & [ … ^Confirm 0 = [ ^Prevent ] ? ] ?`: `item equipping` → `equipping (item==Self)` → `&` → `& (WieldingShield>0)` → guard. It leaves `--` on both paths. It relies on two undocumented assumptions: that the engine maintains `WieldingShield` for `armor: shield`, and that `equip.before` runs before the increment. The scope `assigned` is correct (the item isn't equipped yet). |
| Splint Armor | A | Automate (`heavy 17 str 15 stealth`) | better | — |
| Studded Leather Armor | A | Automate (`light 12`) | better | — |
| Acid | B | Assist (DC + 2d6 Acid) | better | The contract is clean: `… ^Confirm 0 = [ 0 ] ? 2 6 0 "Acid" ^DamageRoll _ 1`. The DC `8 ModDEX + PB +` is correct. But the throw lives in `onuse`, while the model says "thrown flasks are attacks" (the attack list). The author is right that no verb can consume a unit from an `attack.list` action; that is a model/guide gap. |
| Alchemist's Fire | B | Assist (DC + 1d4 Fire) | better | Same shape and placement issue as Acid. "Start burning" is a reminder only (it happens to the target). |
| Antitoxin (item) | A | Automate (adds effect, consumes 1) | better (orig stub) | `0 "Antitoxin" ^AddEffect 1`. `^AddEffect` (not `^AddDependent`) is deliberately right, because the stack may vanish. There is no `bonusaction.list` entry (same consume gap as Acid). |
| Antitoxin (=E, added) | A | Automate | n/a (new) | `"SaveCondition" ^Ask "Poisoned" = [ "Advantage" ^SetFlag ] ?` on saves. This is exactly the shared question the model lists Antitoxin under. The 1-hour expiry uses the rest heuristic. |
| Basic Poison (item) | A | Automate (adds effect, consumes 1) | better (orig stub) | Same as Antitoxin. |
| Basic Poison (=E, added) | A | Assist (offer +1d4 Poison) | n/a (new) | Gated on weapon damage of Piercing or Slashing type, once per roll. The trace `: "Piercing" = \ "Slashing" = |` is correct. The action asks "used up?" and then `^RemoveSelf`s; nothing runs after it. The `combat.end` confirm handles the 1-minute expiry. Known limits (flagged): it can't tell which weapon is coated, and coating a second weapon is a no-op under the `unique` policy. Clicking it before the damage roll also triggers `^RollDice` for the base dice (harmless). |
| Holy Water | B | Assist (DC + 2d8 Radiant) | better | Same placement issue as Acid. The Fiend/Undead restriction is in the reminder text. |
| Oil | B | Assist (DC reminder) / Track | better | `^Menu` → `: 0 < [ _ 0 ] ?` → `: 0 = [ _ DC … ^Alert 1 ] ?` → `_ 1`. The contract is fine and Pour/Fuel each consume one, correctly. Same placement issue as Acid. The +5 Fire rider could be an offer on your Fire damage rolls (Assist), but the author kept it as a reminder, which is defensible under "other creatures aren't modeled". |
| Rations | A | Track (+ Use that consumes 1) | better | `^Confirm` returns 1/0 directly as `consumed`. Harmless extra. |
| Backpack | A | Track (`container`) | better (price) | — |
| Barrel | A | Track | better | — |
| Basket | A | Track | better | 4 SP → 1. |
| Bucket | A | Track | better | 5 CP → 1. |
| Chest | A | Track | better | — |
| Crossbow Bolt Case | A | Track | better | Sold empty, correctly. |

## Grade counts

| Grade | Count |
|---|---|
| A | 43 |
| B | 8 (Manacles, Priest's Pack, Scholar's Pack, Torch, Acid, Alchemist's Fire, Holy Water, Oil) |
| C | 0 |
| F | 0 |

51 cards in total (48 batch cards + 3 added companions). The author added no invented
verbs. The only uncertain usages are `0 0 n 0 ^AddDice` (legal per model.md, not in the
guide) and passing a tool name to `^CheckRoll`. The author flagged both.

## Patterns

1. **Consumables can't use themselves up outside `onuse`.** This is a model and guide
   gap.
   - The model says "thrown flasks are attacks", and Antitoxin and Basic Poison are
     Bonus Actions. But the only way to consume one unit of a stack is `onuse`'s return
     value; no verb removes an item, and `name n ^AddItem` with negative n is
     undocumented.
   - So Acid, Alchemist's Fire, Holy Water and Oil are Use entries, not attack-list
     entries, and the drinks aren't on the bonus-action list.
   - Fix: a `^Consume` (or `name n ^RemoveItem`) verb, or an attack-list/bonus-action
     offer that invokes the item's own Use. Four of the eight B grades trace here.

2. **Conditional-but-mandatory bonuses gated on a table fact.** This is a guide gap; the
   author handled it well.
   - The guide's rule "mandatory → `roll.before`" would make the Magnifying Glass, Map,
     Pole and Portable Ram nag on every matching check.
   - model.md already settles it ("offer buttons: … gear like the Crowbar and Map";
     "confirms" for narrow cases), but the guide never carries that list over.
   - The author independently reached the model's answer: offers for broad, long-lived
     gates; a confirm for narrow, temporary effects. Add that rule to guide §8.1.

3. **Flat numbers in rolls and weapons.** Part guide gap, part model gap.
   - Guide gap: a flat `+n` on an open roll (`0 0 n 0 ^AddDice`) is legal per model.md
     §Rolls but missing from the guide, so the author had to guess.
   - Model gap: `weapon:` has no flat-damage or no-ability-mod form, so Torch's
     "1 Fire damage" becomes 1d1 + STR. Improvised weapons and Blowgun-style damage
     will hit the same wall.

4. **Underspecified names and engine responsibilities.** These are guide gaps.
   - Skill and tool hashes for `^CheckRoll` and the `Skill` context: is it
     `"SleightOfHand"` or `"Sleight of Hand"`, and is `"Thieves' Tools"` valid? The
     model routes tool checks through the tool item's Use instead.
   - What `armor:` maintains. The guide says only that it sets
     `ArmorBase`/`ArmorDexCap`. model.md adds the STR penalty, Stealth Disadvantage and
     the untrained-armor effect, but neither doc says whether it bumps `WearingArmor` or
     `WieldingShield`. The Shield's one-shield gate depends on that.
   - The two docs also write the STR option differently: guide `str 15`, model
     `str: 15`.
   - `contains` has no nesting form, so packs lose "inside the Backpack".

5. **Lifetimes the guide leaves open.** Guide gaps, plus one model gap.
   - Effect durations: the author invented a consistent heuristic ("1 hour" → remove on
     `shortrest.end`/`longrest.end`; "1 minute" → confirm removal on `combat.end`). It
     works, but it should be a documented convention so every card does the same.
   - Stack at count 0: whether the instance disappears and cascades its dependents
     decides `^AddEffect` vs `^AddDependent` for item companions. The author chose
     `^AddEffect` defensively, which was right, but the guide should say it.
   - Model gap: an added effect can't take data from its adder (Basic Poison can't
     record which weapon is coated or how many pieces).

Smaller observations:
- **Spellbook item vs the spellbook.** `^LearnSpell` would make copied spells owned by
  the item, and `^PickSpell`'s filter and cancel value are undocumented. This is a
  guide/model gap.
- **Author-side issues are minor and judgment calls.** Perfume is never consumed. The
  Rope escape uses a plain DEX check (faithful to the given text, though the 2024 PHB
  says Acrobatics). The Spellbook's `onremove` alert also fires on sale. I found no
  author arithmetic, metadata or stack-contract errors in this batch.

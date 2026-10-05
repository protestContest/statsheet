# Batch 11 evaluation (level 2–3 spells)

Scope: the 48 spell files in `batches/batch-11.txt`. They hold 73 cards: 48 spells, 5
companion effects that were already in the blank files (Bestow Curse, Feign Death,
Gaseous Form, Haste, Lethargic), and 20 companion effects the author added.

**Metadata.** I checked every level, school, casting time, range, duration, component
set and material cost against the 2024 PHB and the `res/` originals. One is wrong:
Aura of Vitality has `S`, but the 2024 spell is V only. The author also fixed many
metadata errors in the originals:
- added missing `M` flags to 20 spells (Phantasmal Force, Rope Trick, See Invisibility,
  Shatter, Spider Climb, Spike Growth, Suggestion, Web, Animate Dead, Conjure Barrage,
  Fear, Feign Death, Fireball, Fly, Gaseous Form, Haste, Hunger of Hadar, Hypnotic
  Pattern, Lightning Bolt, Major Image);
- added Blinding Smite's missing `C`;
- set Conjure Barrage, Crusader's Mantle and Aura of Vitality to range `Self`;
- added costly materials: Summon Beast 200, Clairvoyance 100, Warding Bond 100,
  Glyph of Warding 200 consumed, Magic Circle 100 consumed.

**Stack contracts.** I traced every code attribute on every path, guard exits
included: the Scorching Ray, Summon Beast and Dispel Magic loops, Hunger of Hadar's
`( 6 0 )` reshuffle, Call Lightning's `: [ 0 = [ 0 ] ? "Storm" ] .` and Glyph's
nested cancel guards. None is broken. Every `damage.before` follows the documented
contract (`amount type -- delta`), even where the guide's own examples break it.

**Versus the originals.** 21 originals are `"Unimplemented"` stubs, and several more
use removed verbs (`^AddSpellEffect`, `^NoConcentration`, `preroll`, `predamage`). The
new cards are better or equal in all but one case (Spider Climb, slightly worse).

## Per-card table

| Card | Grade | Tier reached | vs original | Issues |
|---|---|---|---|---|
| Phantasmal Force (S) | A | Assist (DC; "Did it fail?" gates the row) | better | Drops `E` so a successful save leaves no damage row, which is good. If the save succeeds, Concentration lingers on nothing. There's no verb to end it (a model gap, flagged in the notes). |
| Phantasmal Force (E, added) | A | Assist (turn.start confirm → 2d8 Psychic in captured context) | n/a | "Can deal" is optional, so a confirm is correct. The prompt also shows the Study DC. Clean. |
| Prayer of Healing | A | Assist (level d8 heal roll; reminder) | better (stub) | `( … ^Alert ) 8 0 0 ^HealRoll _` gives 2d8 at level 2, +1d8 per level. The Short Rest benefit and the once-per-Long-Rest limit stay reminders. There's no rest-granting verb. |
| Protection from Poison (S) | A | Automate on You | better (stub) | Follows the guide's ally-buff pattern exactly. On "Other" it leaves no row and no reminder, because the guide's pattern does the same (a guide issue, see Patterns). |
| Protection from Poison (E, added) | A | Automate | n/a | Uses the `SaveCondition` shared question for "saves to avoid or end Poisoned", which is correct. `damage.before: _ _ "Poison" ^Resist 0` matches the contract. |
| Ray of Enfeeblement | A | Assist (DC + outcomes) | same | Dropping `E` is correct: Concentration is the row. |
| Rope Trick (S) | A | Track | better (M flag) | — |
| Rope Trick (E, added) | A | Track + reminder on removal | n/a | The `onremove` alert ("everything drops out") is a nice touch. |
| Scorching Ray | A | Assist (attack loop) | better | `attack.list` offer `{ { "Scorching Ray" { "spell" "Scorching Ray" } 0 1 } }`. Rays = level+1. The loop stops on a dismissed attack: `( … ^SpellAttack 0 < [ ) _ ] ? ) 1 - $`. |
| See Invisibility | A | Track (generic row) | better (M flag) | — |
| Shatter | A | Assist | better (M flag; level fold) | `) 1 + 8 0 "Thunder"` gives 3d8 at level 2. The Construct Disadvantage is reminded. |
| Shining Smite | A | Assist (offer → cast → `^AddDice`) | better (stub) | Gate: Damage & melee & `"AttackType" "spell" ≠`, once per roll, and the mark is set only when `^Cast` succeeds. Level d6. The target-side effects are reminded. |
| Silence (S) | A | Assist (inside? → row) | better (stub) | The positional question is asked once at cast. The player toggles the row on entering or leaving the Sphere. The guide has no pattern for this. |
| Silence (E, added) | A | Automate | n/a | `CantSpeak` +1/−1 (blocks Verbal spells at the gate), Deafened as a dependent, and `_ _ "Thunder" ^Immune 0`. All reversed or cascaded. |
| Spider Climb | B | Track (Concentration row only) | slightly worse | No `onuse` at all. The original added a row on a self-cast. The author's own Fly card does the same as the original: confirm, then a self row that says "you have a Fly Speed". Here, on a self-cast, nothing says *you* can climb. Inconsistent within the batch. |
| Spike Growth (S) | A | Assist (DC reminder) | better (stub) | `C`+`E` with a companion, the right shape. |
| Spike Growth (E, added) | A | Assist (Use: ask feet → (ft/5)×2 d4 Piercing in the captured context) | n/a | `5 300 ^AskNumber : 5 < [ _ ] ? 5 / 2 * 4 0 "Piercing" ^DamageRoll _` is correct, and cancel is handled. It uses the effect's Use rather than `action.list` because the damage isn't your action (a guide gap). |
| Spiritual Weapon (S) | A | Assist (attack on cast; attack.list) | better (stub) | `1 - ( "Spiritual Weapon" ) 8 SpellMod "Force" ^SpellAttack _` gives 1d8+mod at level 2, +1d8 per level. Minor: while the weapon is up, its `attack.list` entry re-casts the spell (a new slot, and a Concentration replace), not the repeat attack. |
| Spiritual Weapon (E, added) | A | Assist (bonusaction.list attack at the cast level, captured context) | n/a | Stores both `origin` and `lvl`, which is redundant but harmless. The offer is also listed on the casting turn ("later turns"). The Bonus Action is already spent then, so this doesn't matter in practice. |
| Suggestion | A | Assist | better (M flag) | — |
| Summon Beast (S) | A | Assist (environment → variant) | better (stub) | `{…} : ^Menu [ : 0 < [ _ 0 ] ? ] . @` is correct, and cancel defaults to Air. Material 200 is correct. |
| Summon Beast (E, added) | A | Assist (AC/HP view; Use rolls Multiattack) | n/a | Stat block checked: AC 11+lvl, HP 20 (Air) or 30, +5 per level above 2, ⌊lvl/2⌋ Rends at 1d8+4+lvl Piercing. Caveat: `^SpellAttack` makes the spirit's attack *your* roll, so your own `roll.before` riders (Bless on you) would wrongly apply. Flagged by the author. |
| Warding Bond (S) | A | Track + Assist | better (stub) | `E` on a spell that always targets another creature is correct here, because the row belongs to you. `material: 100` for "2×50 GP" (the guide has no "each" syntax). |
| Warding Bond (E, added) | A | Assist (Use: mirrored damage) + Automate (ends at 0 HP) | n/a | `0 0 ^Damage` (typeless) is a stated ruling. `damage.after: _ HP 1 < [ … ^RemoveSelf ] ?` is clean. |
| Web | A | Assist (two DCs) | better (M flag) | Notes list Web among the "effect Use = damage roller" cards, but the card has no companion (a notes inconsistency only). |
| Zone of Truth | A | Assist + Track (generic row) | better (stub) | — |
| Animate Dead (S) | A | Assist (animate/reassert → row) | better (M; row) | The menu maps to a parallel variant list, which is correct. |
| Animate Dead (E, added) | A | Track (count of Undead; `policy: many`) | n/a | count = 1 + 2·(lvl−3), or 4 + 2·(lvl−3) when reasserting, which is correct. The "Command Undead" Bonus Action offer only alerts. It is acceptable as a turn-economy marker. |
| Aura of Vitality (S) | B | Assist (initial heal) | better | **Components wrong:** `flags: VSCE`. The 2024 spell is V only (the original's `VC` was right). Otherwise correct. |
| Aura of Vitality (E, added) | A | Assist (turn.start heal roll, dismissable) | n/a | "You can restore": the roll opens and can be dismissed. 2d6 is in the captured context. |
| Beacon of Hope (S) | A | Automate on You | better (stub) | — |
| Beacon of Hope (E, added) | A | Automate (Adv) + Automate/Assist (max heal) | n/a | `roll.before` logic `K=DeathSave ∨ (K=Save ∧ Ab=WIS)` checked. The `roll.after` loop maximizes fresh heal dice and was traced correctly. `heal.before` asks for the max with `min = amount` (`: ( … ) 999 ^AskNumber`), which is clever. Caveat: it prompts on *every* non-roll heal (the nat-20 death-save 1 HP, `^Heal` from cards, and possibly the long-rest restore). |
| Bestow Curse (S) | A | Assist (DC; curse → variant) | better | `cast.before, prepared: \ "Bestow Curse" = 0 = [ _ ] ? 4 > [ "NoConcentration" ^SetApplied ] ?` is contract-clean and replaces the removed `^NoConcentration`. On a successful save, Concentration lingers (same gap as Phantasmal Force). |
| Bestow Curse (E) | A | Assist (once-per-roll +1d8 Necrotic offer) | better | `policy: many` is correct for 5+ casts. The offer is on every damage roll, and the player judges the target. The chosen ability for curse 1 stays prose. |
| Blinding Smite | A | Assist | better (stub; adds missing C) | Same shape as Shining Smite. Level d8. |
| Blink (S) | A | Track | same | — |
| Blink (E, added) | A | Automate (turn.end d6, `away` flag, return reminder) | better (original: manual) | `{ { 1 6 0 } } "Blink" ^RollPool : 0 < [ _ ] ? 4 < [] ?` is correct. There's an `onedit` toggle and a `^Check` view. |
| Call Lightning (S) | A | Assist (storm → variant; first bolt) | better (stub) | `: [ 0 = [ 0 ] ? "Storm" ] . "Call Lightning" ^AddDependent +` adds the storm die to the level. 3d10 at level 3. Traced clean. |
| Call Lightning (E, added) | A | Assist (action.list bolt) | n/a | `"lvl" ^State ^Variant "Storm" = +` d10 in the captured context. Matches the guide's Cloudkill pattern. |
| Clairvoyance (S) | A | Track (sense → variant) | better | Material 100 is correct. |
| Clairvoyance (E, added) | A | Track + bonus-action toggle | n/a | The `^SetVariant` swap is fine. |
| Conjure Animals (S) | A | Track | better (stub) | — |
| Conjure Animals (E, added) | A | Assist (STR-save Adv via confirm; Use rolls level d10) | n/a | It asks "within 5 ft?" on every STR save, the only option without positioning. The damage has no half-on-success (correct for 2024). |
| Conjure Barrage | A | Assist | better (stub; range Self) | `) 2 + 8 0 "Force"` gives 5d8. |
| Counterspell | A | Assist | same | — |
| Create Food and Water | A | — (nothing lasting; the cast is the effect) | better (removes stub alert) | Defensible. The guide doesn't say whether a no-op spell meets "at least Track". |
| Crusader's Mantle (S) | A | Track | better (stub) | — |
| Crusader's Mantle (E, added) | A | Automate (+1d4 Radiant on weapon/unarmed damage) | n/a | Mandatory → `roll.before`, the right placement. Allies are prose. |
| Daylight | A | Track (generic row) | better (stub) | — |
| Dispel Magic | A | Assist (loop: auto-end vs INT check DC 10+lvl) | better | The loop is correct. The inner `[ … ] .` keeps `$` at loop level. `^AskNumber` min 1 excludes cantrip-level effects (a rare edge). `"INT"` as the ability for `^CheckRoll` is a guess the guide doesn't confirm. |
| Elemental Weapon (S) | A | Assist (yours? → type variant) | better (stub) | — |
| Elemental Weapon (E, added) | B | Automate (+N attack, +Nd4 type) after a one-time binding confirm | n/a | Bonus tiers `CL>4 + CL>6 + 1` are correct. `0 0 N 0 ^AddDice` is legal per model.md ("num 0 is a flat modifier"), but the guide never says so. **Bug:** answering "No" to "is this the weapon you enchanted?" isn't remembered, so every attack with another weapon re-asks until the right one is used. It stores an item instance in a plain slot. All this is a workaround for not being able to pass the weapon from `onuse`. |
| Fear | A | Assist | better (M flag) | — |
| Feign Death (S) | A | Automate on You | same (M flag fixed) | Same Other-gets-nothing caveat as Protection from Poison. |
| Feign Death (E) | A | Automate | same | Blinded and Incapacitated as dependents, `CantWalk` reversed, Poisoned immunity confirm. `damage.before: \ _ : "Psychic" = [ _ 0 ] ? ^Resist 0` is contract-correct (the original wasn't). |
| Fireball | A | Assist | same (M flag) | Level+5 d6. |
| Fly (S) | A | Track on You | same | — |
| Fly (E, added) | A | Track + fall reminder on removal | better | Fires on Concentration loss too, which is intended. |
| Gaseous Form (S) | A | Automate on You | better | — |
| Gaseous Form (E) | A | Automate | much better (original: offers only) | Speed set to 10 by a stored delta (`10 Speed - : "spd" ^SetState Speed +`). It goes stale if Speed changes meanwhile, a model gap (no Fly Speed stat). There's B/P/S `^Resist`, ends at 0 HP, Prone immunity, STR/DEX/CON Advantage (OR-chain traced), "can't attack" as a reminder that ends the roll, a `cast.before` gate, and an End action. Verbal spells prompt twice (`cast.before` and the `CantSpeak` gate). |
| Glyph of Warding (S) | B | Assist | better | Kind and damage type are folded into one variant, which is correct. But the spell glyph's stored spell isn't cast "as part of creating the glyph". The alert tells the player to Use the row afterwards, so one cast becomes two steps. That traces to the data-passing gap. `material: 200 consumed` is correct. |
| Glyph of Warding (E, added) | B | Assist (rune: DC + level+2 d8 of the variant type; spell: Prepay then Resolve) | better | Contracts traced, including the cancel guard `: : 0 = \ 0 1 - = \| [ _ ] ?` and `: 1 < [ _ _ ] ?`. It relies on undefined semantics: the `"prepared" ^PickSpell` filter, the `stored: spell` slot written with a bare spell plus a separate `slvl`, and `^Resolve`'s output. A Prepay return of 0 (a cantrip) is treated as cancel. Setting `NoConcentration` in the Use matches model.md. |
| Haste (S) | A | Automate on You | better | — |
| Haste (E) | A | Automate | much better | `ACBonus` +2 is the right component (the original used `AC`). Speed is doubled via a stored delta (same caveat as Gaseous Form). There's DEX-save Advantage and `turn.rows` copied from the model. Lethargic goes through `^AddEffect` in `onremove`, so it survives the cascade. |
| Lethargic (E) | A | Automate (expiry) | better | The `started` flag handles "end of its *next* turn" correctly whether Haste ends on your turn or another's. Out of combat it has to be removed by hand (stated). |
| Hunger of Hadar (S) | A | Track (upcast type → variant) | better (stub) | `3 > [ … ^AddDependent ] ? 0 "Hunger of Hadar" ^AddDependent` is clean. |
| Hunger of Hadar (E, added) | A | Assist (Use: Cold or Acid with DC; upcast dice on the chosen type) | n/a | `: ^Variant = "lvl" ^State 3 - * 2 + \ ( 6 0 ) ^DamageRoll` traced correct. Blinded-if-inside is prose. |
| Hypnotic Pattern | A | Assist | better (M flag) | — |
| Lightning Arrow | B | Assist (offer on a rolled ranged weapon attack; 4d8 + 2d8; closes the attack) | better (stub) | Dice are correct (level+1, level−1). The hit/miss confirm only drives a "half" alert. `0 ^EndRoll` on the outer attack logs a **miss even on a hit**, and it depends on unconfirmed semantics for `^EndRoll` called from a nested cast. Model.md says verbs act on the innermost open roll, so it probably works. A thrown weapon's `AttackKind` is unknown. |
| Lightning Bolt | A | Assist | same (M flag) | — |
| Magic Circle | A | Assist + Track | same (material fixed) | — |
| Major Image | A | Assist + Track | better | `cast.before` sets `NoConcentration` at 4+, per the model, and replaces the removed `^NoConcentration`. The `E` row then stands alone. |
| Mass Healing Word | A | Assist | better (stub) | `1 - 4 SpellMod 0 ^HealRoll _` gives 2d4+mod at level 3. |

## Grade counts

| Grade | Count |
|---|---|
| A | 67 |
| B | 6 (Spider Climb, Aura of Vitality (S), Elemental Weapon (E), Glyph of Warding (S), Glyph of Warding (E), Lightning Arrow) |
| C | 0 |
| F | 0 |
| **Total** | 73 |

This is a strong batch. No card has a contract bug or a wrong dice formula. The B
grades are one metadata slip, one inconsistent tier choice, and four workarounds for
model gaps that leave rough edges.

## Patterns

**1. Cast-time choices can't reach the companion row except through its variant.**
*Model, plus guide.* About a third of the batch needed this: Call Lightning (storm),
Hunger of Hadar (upcast type), Summon Beast (environment), Clairvoyance (sense), Bestow
Curse (curse), Animate Dead (animate or reassert), Glyph (kind+type, stored spell),
Elemental Weapon (type and weapon). The author consistently drops `E` and uses
`variant "Name" ^AddDependent`, which works for exactly one value.
- Two values break it. Elemental Weapon asks for the weapon on the first attack
  (with a re-ask bug). Glyph splits one cast into two Uses.
- The guide also never says whether the `E` row is created before or after `onuse`,
  or what the companion's `onadd` can see.
- A side effect the guide doesn't mention: rows added with `^AddDependent` aren't
  **bound** to Concentration the way `E` rows are, so removing the row by hand
  leaves Concentration running.

**2. Damage that happens on other creatures' turns has no home.** *Guide.* The Cloudkill
pattern puts recurring damage in `action.list`, but Spike Growth, Conjure Animals,
Hunger of Hadar and Warding Bond's mirror aren't actions. The author used the
effect's `onuse` (its Use entry) as the roller, which is reasonable and consistent.
Hunger needed a `^Menu` inside Use to pick between two rolls. The guide should
endorse this, or add labeled effect actions.

**3. The guide's own examples contradict the stated contracts.** *Guide.*
- `damage.before: "Fire" ^Resist 0` and `_ ^Variant ^Resist 0` leave 3 and 2 values
  against `amount type -- delta`. The author correctly wrote `_ _ "Poison" ^Resist 0`
  and `\ _ : "Psychic" = [ _ 0 ] ? ^Resist 0`.
- `^Resist`'s own stack effect (`type --`, a mark that applies only to a matching
  type) is in model.md, not the guide.
- Comment syntax (`#` is both the list-length op and the comment marker) is
  ambiguous. The Lucky example uses both on one line.

**4. Verbs the guide names but doesn't define.** *Guide.* These are the main
source of uncertainty in the B cards:
- `^PickSpell`: its filter values and cancel return;
- the `stored: spell` slot: how to read and write it;
- `^Resolve`'s outputs;
- `^EndRoll` from a nested cast, and what its verdict records;
- the flat-modifier dice group `0 0 N 0 ^AddDice`, legal in model.md (Map, Unarmed
  Strike) but absent from the guide;
- whether `^AddDice` on already-rolled damage needs `^RollDice` (model.md: new dice
  arrive unrolled and the dialog shows Roll; the guide is silent);
- `^CheckRoll` with an ability name;
- whether widget verbs push views.

**5. Missing movement, position and turn-state concepts.** *Model.*
- **Movement modes and multipliers.** There's no Fly or Climb Speed and no Speed
  multiplier. Haste ×2 and Gaseous Form's "only 10 ft" use stored deltas on `Speed`,
  which go stale if Speed changes meanwhile. Fly and Spider Climb fall back to
  Track.
- **Position.** "While you're inside" (Silence, Conjure Animals) has no toggle
  pattern, so the cards fall back to a cast-time confirm or a per-save confirm.
- **Turn state.** There's no "is it my turn" key, so Lethargic needs a `started` flag.
- **Prevent hooks.** There's no `attack.before`/`^Prevent`, so Gaseous Form's "can't
  attack" is a roll reminder.

**6. Ally-targeted buffs without Concentration leave nothing when cast on someone
else.** *Guide.* The guide says not to set `E` and to add the effect only on You.
Cast on an ally, Protection from Poison and Feign Death leave no row at all, which
breaks "every card must reach at least Track". Concentration spells (Fly, Haste,
Gaseous Form, Spider Climb) are covered by their Concentration row. A rule like "on
Other, add the generic Spell row" would fix it.

**7. A single-target spell whose save succeeds leaves Concentration running.**
*Model.* Phantasmal Force and Bestow Curse gate their rows on "Did it fail?", but the
`C` flag installs Concentration anyway. A `^EndConcentration` verb, or a documented
`"Concentration" ^RemoveEffect` inside `onuse`, is needed.

**8. Author-side slips (few).**
- Aura of Vitality `S` flag.
- Elemental Weapon's unremembered "No".
- Spider Climb tracks less than the author's own Fly card.
- Spiritual Weapon's `attack.list` entry re-casts while the weapon is up.
- The notes list Web as a damage-roller card, but Web has no companion.
- Beacon of Hope's `heal.before` prompts on every non-roll heal, a judgment call
  that could annoy.

**What the author did well, and should be reinforced in the guide.**
- Mandatory → `roll.before`, optional → offer (Crusader's Mantle vs the smites and
  Bestow Curse).
- Once-per-roll marks are set only after a successful `^Cast`.
- `^CaptureContext` plus `^WithContext` for every later roll.
- `cast.before` with the `spell level` inputs for slot-dependent Concentration.
- `ACBonus` instead of `AC`.
- `^AddEffect` (not `^AddDependent`) for Lethargic so it survives Haste's cascade.
- `onedit` for every plain slot the player may need to fix.
- The menu → parallel-list idiom `{labels} ^Menu [ : 0 < [ _ 0 ] ? ] . {values} \ @`
  appears 8 times. It deserves a row in the idioms table, or a `^Pick` verb.

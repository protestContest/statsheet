# Batch 12 evaluation (spells 3–4, Meld into Stone .. Hallucinatory Terrain)

48 files, 67 cards: the 55 cards from the blanks, plus 12 companion effects the author
added. Every blank card is present. The descriptions are unchanged (checked mechanically).

I traced the stack contract of every code attribute. None leaves the wrong stack on any
path, including the guard-inside-guard exits (Meld into Stone's `onuse`, Divination's
`onuse`) and the OR-accumulator in Aura of Purity. I cross-checked the metadata (level,
school, time, range, duration, components, material) against `res/` and the 2024 PHB.
The batch is unusually strong. Most deviations from the guide are deliberate, explained
in comments or notes, and correct. The guide's own `damage.before` examples are wrong,
and the author followed the stated contract instead of copying them.

## Per-card grades

| Card | Grade | Tier reached | vs original | Issues |
|---|---|---|---|---|
| S Meld into Stone | A | Track (companion row) | better (was a stub) | VSR + E. Self-only, so E installs the companion. Correct. |
| E Meld into Stone *(added)* | A | Automate (CantWalk, Disadv) + Assist (expulsion damage) | new | `CantWalk` delta reversed. Perception: `"ReliesOn" ^Ask`. Hearing or Both gives Disadvantage; Sight gives a reminder. The `onuse` menu handles leaving and the 6d6 or 50 Force expulsion via `^RollPool` → `"Force" 0 ^Damage`, then adds Prone as a plain fact (`0 "Prone" ^AddEffect`, so it outlives the spell) and calls `^RemoveSelf`. Every path is clean. Nit: Speed 0 conflicts with "use 5 ft of movement to leave". The Use button is unlabeled (model gap). |
| S Nondetection | A | Track (E row) | better (adds M, `material: 25 consumed`) | — |
| S Phantom Steed | A | Track (E row) | same | — |
| S Plant Growth | A | n/a (Inst, nothing lasting) | better (stub alert removed) | Its dual casting time (Action / 8 hr) can't be declared, so it's commented. Model gap. |
| S Protection from Energy | A | Automate on You / Track on Other (Concentration) | better | Confirms You/Other, then the type `^Menu` in `onuse` (not `onadd`). The type becomes the variant: `@ "Protection from Energy" ^AddDependent` (owned by the Concentration). Correct. |
| E Protection from Energy | A | Automate | better (old card had a menu in `onadd` and plain state) | `damage.before: _ _ ^Variant ^Resist 0` matches the stated contract `amount type -- delta`. The guide's examples don't. |
| S Remove Curse | A | n/a (Inst) | same | Unattuning is manual (no verb). Comment is fine. |
| S Revivify | A | n/a (Inst) | better (adds M, `material: 300 consumed`) | — |
| S Sending | B | Assist (5% d100, visible) | mixed (adds M and Assist, but the duration regressed) | **`duration: 1 round` is the 2014 value.** 2024 Sending is Instantaneous, as `res/` has it. The d100 flow is correct: `6 < [ …doesn't arrive… ] ?`. |
| S Sleet Storm | A | Assist (DC) + Track (Concentration) | better (adds M; drops the redundant E) | — |
| S Slow | A | Assist (DC) + Track | better (adds M) | — |
| S Speak with Dead | A | Track (E row) | better (adds M) | — |
| S Speak with Plants | A | Track (E row) | better (was a stub; range Self is correct for 2024) | — |
| S Spirit Guardians | A | Assist (via the companion) | better (was a stub) | Alignment → the player picks the type at cast: `"Radiant" "Necrotic" ^Confirm` used as a two-way picker → the variant → `^AddDependent`. Deliberately no E, because E can't set the row's variant. Side effect: the row isn't **bound**, so removing it by hand doesn't end Concentration. That's a model gap, not an author error. |
| E Spirit Guardians *(added)* | A | Assist | new | Captures context and `CastLevel` in `onadd`. `onuse` rolls `"lvl" ^State 8 0 ^Variant ^DamageRoll` (3d8 at level 3, +1d8 per level) inside `^WithContext`. Correct. Uses an effect Use rather than the guide's `action.list`, which is right because no action is spent. |
| S Stinking Cloud | A | Assist (DC) + Track | better (adds M) | — |
| S Summon Fey | A | Track (Concentration) | better (adds M, `material: 300` not consumed) | The spirit's attacks use *your* spell attack modifier, so `^SpellAttack` could assist them. The guide puts summons out of scope (see Patterns). |
| S Summon Undead | A | Track | better (adds M, 300) | Same as Summon Fey. |
| S Tiny Hut | A | Track (companion) | better (adds M) | — |
| E Tiny Hut | A | Track | same | `policy: replace` implements "ends if you cast it again". There's no long-rest removal (the old card had one), which is fine: rows persist until removed. |
| S Tongues | A | Track (E row) | better (adds M; a row on any target) | Sets E on a Touch spell even though the guide says "don't set E" for ally buffs. Defensible: there are no mechanics, and Track requires a row. |
| S Vampiric Touch | B | Automate (attack, damage, heal half) | better (the old card's heal was a manual button) | `^SpellAttack` with num 0, then its own `^DamageRoll` and `2 / ^Heal`. Contracts are clean. **Risk:** on a crit it doubles the count itself (`[ 2 = [ ) 2 * ] ? ) ] .`). If the engine carries Crit into a damage roll opened inside the attack's context, the dice double twice. The damage roll is also opened outside the attack, so `Attack`-gated riders may miss it. Root cause: `^SpellAttack` returns no damage total (model). |
| E Vampiric Touch | B | Automate | better (uses the real cast level; the old card hard-coded 3) | Same crit risk, and the code is duplicated from the spell. **Label collision:** `action.list: { { "Vampiric Touch" … } }` has the same label as the spell's automatic Action-list entry (its `time: Action`). The guide says same-label offers collapse, so the repeat and a fresh cast likely merge into one button. Use "Vampiric Touch (repeat)". |
| S Water Breathing | A | Track (E row) | better (adds M, row) | — |
| S Water Walk | A | Track (E row) | better (was a stub) | — |
| S Wind Wall | A | Assist (DC + 4d8) | better (was a stub) | — |
| S Arcane Eye | A | Track (Concentration) | better (adds M; drops the redundant E) | — |
| S Aura of Life | A | Automate (via the companion) | better (was a stub) | — |
| E Aura of Life *(added)* | A | Automate | new | `damage.before: _ _ "Necrotic" ^Resist 0`. "Max HP can't be reduced" stays prose. The model calls it "a reminder", but no event fires for it, so prose is acceptable. The ally 1 HP is correctly left to the table: the 2024 text says "ally", and you'd have lost Concentration anyway. |
| S Aura of Purity | A | Automate (via the companion) | better (was a stub) | — |
| E Aura of Purity *(added)* | A | Automate | new | Poison resistance. Save Advantage via `"SaveCondition" ^Ask` and an OR-accumulator `: "Blinded" = ; \| \` × 7, then `_`. Traced: it leaves exactly the condition. Correct but hard to read (no list-membership verb). |
| S Banishment | A | Assist (count + DC) | better (target count) | `3 - SpellSaveDC "…%d…%d"` (1 target at level 4, +1 per level). It assumes push order = `%d` order, which the guide doesn't state. |
| S Black Tentacles | A | Assist | better (adds M; repeats via the companion) | Two `%d` args (save DC and escape DC) via `SpellSaveDC :`. |
| E Black Tentacles *(added)* | A | Assist | new | Captures context; Use rolls 3d6 again within the spell context. Correct (no upcast). |
| S Blight | A | Assist | same | `( … ) 4 + 8 0 "Necrotic" ^DamageRoll`, 8d8 at level 4. Plants auto-fail (2024). |
| S Charm Monster | A | Assist + Track (E row) | better (target count) | — |
| S Compulsion | A | Assist (DC) + Track | better (was a stub) | The Bonus Action direction has no roll, so it's prose. Fine. |
| S Confusion | A | Assist (DC) + Track | better (adds M) | — |
| S Conjure Minor Elementals | A | via the companion | same | — |
| E Conjure Minor Elementals | A | Assist (offer) | better (the old card was stuck at 2d8 with no type) | `"lvl" ^State 2 -` d8 (2d8 at level 4), type by `^Menu`, once per roll via `^Applied`. The rider is **mandatory** when the target is in the Emanation, but it's an offer because position is unknown. Defensible, but it disappears once die 0 is rolled (`0 ^DieValue 0 = 0 = [ {} ] ?`), so a player who rolls first loses it. A `roll.before` confirm, or `^AddDice` + `^RollDice` on rolled dice, would be safer. |
| S Conjure Woodland Beings | A | via the companion | better (was a stub) | Range Self is correct for 2024. |
| E Conjure Woodland Beings *(added)* | A | Assist | new | `"lvl" ^State 1 + 8 0 "Force"` (5d8 at level 4). Correct. The Bonus Action Disengage reminder goes in `bonusaction.list`. |
| S Control Water | B | Assist (DC only) | better (adds M; clearer reminder) | **Missed Assist:** the Whirlpool's 2d8 on later turns isn't rolled anywhere. The same author gave Black Tentacles, Spirit Guardians and Woodland Beings a companion with a Use that rolls it. "Rare enough to roll by hand" is inconsistent with that. |
| S Death Ward | A | Automate on You; nothing on Other | better (was a stub) | Followed the guide (no E on ally buffs). Consequence: an 8-hour spell cast on an ally leaves **no row**, which violates "lasting leaves a row". That's a guide conflict (see Patterns). |
| E Death Ward *(added)* | A | Automate (`damage.zero`) + Track (instant-death Use) | new | `damage.zero: _ 1 ^RemoveSelf` matches the contract `leftover -- saved`. Correct. The instant-death negation is a Use that alerts and removes the effect, matching the model's "a reminder". |
| S Dimension Door | A | n/a (Inst) | same | The 4d6 Force to you on a failed arrival is left to the manual Take Damage. That's inconsistent with Meld into Stone, which assists the same thing, but a per-cast confirm would be noise for a rare case. |
| S Divination | A | Assist (cumulative 25% d100) | better (adds M, `material: 25 consumed`, and the mechanic) | `casts` state with a `longrest.end` reset and an `onedit`. The roll flow traced correctly: no roll on the first cast, `chance total <` = answer. Spell-card state and the default `assigned` scope are reasonable (the guide is silent on both). |
| S Dominate Beast | A | Assist (DC) + Track | better (was a stub) | — |
| S Fabricate | A | n/a (Inst) | same | — |
| S Faithful Hound | A | via the companion | better (adds M; the bite rolls) | — |
| E Faithful Hound *(added)* | A | Assist | new | `turn.start` confirm ("enemy within 5 ft?") → DC alert + 4d8 Force inside `^WithContext`. Matches the text ("at the start of each of your turns"). |
| S Fire Shield | A | via the effects | better (adds M; uses `^AddDependent`, not a plain `^AddEffect`) | Picker via `^Confirm`; removes any earlier shield first; `0 \ ^AddDependent`. Clean. Correctly no E (the names differ from the spell). |
| E Fire Shield: Warm | A | Automate (Cold resist) + Assist (2d8 Fire retaliation) | better (adds the retaliation) | `damage.after` asks on *every* damage taken, because no incoming-attack hook exists. The model sanctions this ("Fire Shield … reminders or offers"). |
| E Fire Shield: Chill | A | same | better | Mirror image: Fire resist, Cold retaliation. Correct. |
| S Fount of Moonlight | A | via the companion | better (was a stub) | — |
| E Fount of Moonlight *(added)* | A | Automate (resist, +2d6 Radiant on melee damage) + Assist (Reaction) | new | `roll.before` gated on `"AttackKind" ^Context "melee" =` (mandatory, so `roll.before` is right). The Reaction is a `damage.after` confirm. |
| S Freedom of Movement | A | Automate on You; nothing on Other | better (adds M; was a stub) | Same no-row-on-Other issue as Death Ward (guide). |
| E Freedom of Movement *(added)* | A | Automate (veto with confirm) + Assist (escape Use) | new | `effect.before: _ : "Paralyzed" = \ "Restrained" = \| 0 = [] ?` then a "Magical?" confirm → `^Prevent`. Clean. "Speed can't be reduced" and Swim Speed are correctly prose (no hook or stat). |
| S Giant Insect | A | Track (Concentration) | better (was a stub) | The summon's attacks could be assisted (same as Summon Fey). |
| S Grasping Vine | A | Automate (attack) | better (was a stub; `time: Bonus Action` spelled correctly, where the old card had `Bonus`) | Hit → escape-DC reminder. Contract clean (`0 > [ … ] ?`). |
| E Grasping Vine *(added)* | B | Automate | new | **Label collision:** `bonusaction.list: { { "Grasping Vine" … } }` has the same label as the spell's automatic Bonus Action entry, so it likely collapses with a fresh cast. Also shows on the casting turn (no "later turns" fact; acknowledged). |
| S Greater Invisibility | A | Automate on You | better | — |
| E Greater Invisibility | A | Automate | better (reuses the real Invisible condition instead of a private Advantage) | `onadd: 0 "Invisible" ^AddDependent`. The Invisible card exists in `res/Effects/Conditions`. |
| S Guardian of Faith | A | via the companion | better (was a stub) | — |
| E Guardian of Faith *(added)* | A | Assist + Track (60-damage budget) | new | Plain `left: 60`, `viewdef: [ 60 60 "left" ^State - ] ^Fraction`, Use subtracts 20 or 10 and vanishes at ≤0, and `onedit` corrects it. Traced clean. Fixed damage needs no roll. |
| S Hallucinatory Terrain | A | Assist (disbelief DC) + Track (E row) | better (adds the DC reminder and M) | — |

## Grade counts

| Grade | Count |
|---|---|
| A | 62 |
| B | 5 (Sending, Vampiric Touch S, Vampiric Touch E, Control Water, Grasping Vine E) |
| C | 0 |
| F | 0 |

vs original: better 47, same 7, mixed 1 (Sending), worse 0, plus 12 new companion effects. The author fixed many `res/`
cards missing the M component (Sleet Storm, Slow, Stinking Cloud, Arcane Eye, Confusion,
Black Tentacles, Control Water, Speak with Dead, Water Breathing, Tiny Hut, Fire Shield,
Summon Fey/Undead, Nondetection, Revivify, Divination). The only metadata regression is
Sending's duration.

## Patterns

1. **The guide's own examples break the `damage.before` contract (GUIDE).** §8.4 states
   `amount type -- delta`, then shows `damage.before: "Fire" ^Resist 0` (leaves 3 values)
   and `_ ^Variant ^Resist 0` (leaves 2). This author noticed and wrote `_ _ "X" ^Resist 0`
   everywhere (6 cards). A less careful author would copy the broken example. The guide
   also never says that `type ^Resist` applies only when the incoming type matches.
2. **Ally-targetable non-concentration buffs leave nothing on Other (GUIDE + MODEL).**
   §8.3 says "Don't set E for these" and "Effects on other creatures: … no row needed".
   §1 and §13.9 say "Anything lasting must leave a row". Death Ward (8 hr) and Freedom of
   Movement (1 hr) cast on an ally leave no trace. The author resolved it inconsistently
   but sensibly: E on mechanics-free spells (Tongues, Water Breathing, Water Walk,
   Nondetection), the confirm-and-dependent pattern on mechanical ones. The model needs a
   way to add the generic "Spell (X)" row explicitly, or an E mode meaning "companion on
   You, generic row on Other".
3. **Triggers on other creatures' turns have no hook or idiom (GUIDE + MODEL).** Spirit
   Guardians, Black Tentacles, Conjure Woodland Beings and Guardian of Faith rolled
   their repeat damage from the companion's **effect Use** (`onuse`). The guide's only
   pattern (Cloudkill) uses `action.list`, which wrongly implies spending an action. The
   author's solution is right, but the guide should name it, and the model should let an
   effect label its Use (`uselabel:`). An unlabeled "Use" on a row is opaque at the
   table.
4. **Label collisions with automatic spell entries (AUTHOR, guide under-specified).**
   Vampiric Touch (`action.list`) and Grasping Vine (`bonusaction.list`) label the
   repeat offer with the spell's name. The engine already lists the spell by `time:`
   in the same list. The guide states "same-label offers collapse" but never says what
   label the automatic spell entries get. Neither guide nor model has a "the turn this
   effect was created" fact, so the "later turns" condition shows on the casting turn
   too.
5. **Rolls that need their own result have no clean path (MODEL).**
   - `^SpellAttack` returns only a verdict. Vampiric Touch had to re-implement the damage
     roll and crit doubling, with uncertain double-count behavior.
   - There's no "roll damage that I take" verb. Meld into Stone used
     `^RollPool` → `^Damage`. Dimension Door gave up, which is inconsistent within the
     batch.
   - There's no `^Spend n`. Guardian of Faith used plain state plus `^Fraction` plus
     `onedit` instead of a pool.
6. **The E row can't carry a variant or be addressed from `onuse`, and resolve order is
   undocumented (MODEL + GUIDE).** Spirit Guardians and Fire Shield fall back to
   `^AddDependent`. For Spirit Guardians the companion is no longer **bound** to the
   Concentration. The guide should state the order (onuse → E row → Concentration?) and
   whether a companion's `onadd` sees `CastLevel`. The model says it does; the guide only
   implies it.
7. **Mandatory-but-conditional-on-unknown-facts riders (GUIDE).** "Mandatory → automatic"
   doesn't cover rules that are mandatory *if* a table fact holds. Examples: Conjure
   Minor Elementals (target in the Emanation), Fire Shield and Fount of Moonlight (hit by
   a melee attack / damaged by a seen creature), Freedom of Movement (magical source).
   The author used an offer for one, `damage.after` and `effect.before` confirms for the
   others. Each choice is reasonable, but the guide should prescribe one. The
   offer-that-vanishes-after-rolling is the weakest of them.
8. **Missing small primitives make code hard to read (MODEL / GUIDE idioms).**
   - List membership: Aura of Purity's 7-way OR chain.
   - A `not` op: `0 = 0 =` for "is set".
   - Multi-arg `^Alert` order: Banishment, Charm Monster and Black Tentacles assume push
     order = `%d` order. The guide says only "in order".
   - `#` as both the comment marker and the length op, with inline `#` comments in the
     guide's examples.
9. **Assist reachable but skipped, inconsistently (AUTHOR / GUIDE).**
   - Control Water's whirlpool damage. The batch's own companion-Use pattern fits it.
   - Summon Fey, Summon Undead and Giant Insect. Their attacks use your spell attack
     modifier, which is exactly what `^SpellAttack` computes. The guide's "summons are out
     of scope" (§1) suppresses this. Whether that's intended for attack rolls that are
     literally "your spell attack" deserves a decision.
10. **Metadata from 2014 memory (AUTHOR).** Only one slip in 48 spells: Sending's
    `1 round` duration, where 2024 is Instantaneous. Otherwise ranges (2024 "Self" for
    emanations), components, costly and consumed materials, and ritual flags are all
    right, and better than `res/`.

### Attribution summary

- **GUIDE:**
  - `damage.before` examples (1)
  - the row-vs-ally-buff conflict (2)
  - the missing "triggered on others' turns" pattern (3)
  - automatic-entry labels (4)
  - resolve order (6)
  - conditional mandatory riders (7)
  - `%d` order and `#` comments (8)
- **MODEL:**
  - generic-row verb and an E variant (2, 6)
  - effect Use label (3)
  - damage total from `^SpellAttack`, self-damage roll, `^Spend n` (5)
  - list membership and `not` (8)
  - hooks for incoming attacks, Speed reduction and MaxHP reduction (noted; correctly
    left as prose here)
- **AUTHOR:**
  - label collisions (4)
  - Control Water's skipped Assist (9)
  - Sending's duration (10)
  - the Dimension Door / Meld into Stone inconsistency (5)

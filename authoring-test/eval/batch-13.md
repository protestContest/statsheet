# Batch 13 evaluation (level 4–5 spells)

The batch has 48 files and 73 cards: 48 spells, 4 effect cards from the blanks
(Stoneskin, Circle of Power, Contact Backlash, Hand) and 21 companion effects the
author added.

**How I checked:**
- I traced every code attribute's stack by hand on every guard path. I found no
  contract violations.
- I checked metadata (level, school, time, range, duration, components, costly
  materials) against `res/` and the 2024 PHB.
- I checked stat-block numbers for the summons and Animate Objects against the 2024
  stat blocks.

**About `res/`:** it usually omits `M` and never records material costs. So
"VSM vs VS" differences are improvements in the new card, not disagreements.

Grades: A = correct & complete; B = minor issues; C = significant rules/model error; F = broken.

| Card | Grade | Tier | vs original | Issues |
|---|---|---|---|---|
| S Ice Storm | A | Assist | same | `level 2 -` d10 Bludgeoning + 4d6 Cold, correct; adds M (mitten). Two `^DamageRoll`s mean two totals where the table expects one. That's a model limitation (res used one roll with two groups), and the author flagged it. |
| S Locate Creature | A | Track (Concentration row) | same | No mechanics. Dropped `E` and relies on "Concentration (Locate Creature)". That's acceptable, but the guide's checklist item 9 doesn't list it (guide ambiguity). M (bloodhound fur) added. |
| S Phantasmal Killer | B | Assist | better | Dice `level d10` correct. On "Saved" it runs `"Concentration" ^RemoveEffect` **inside the spell's own `onuse`**. The model's Resolve order is "onuse; effect row; Concentration", so Concentration may not exist yet. Then this removes nothing and Concentration is installed afterwards: the spell doesn't end. Under that order, `"NoConcentration" ^SetApplied` would be the working idiom. Unspecified in guide/model; the author flagged it. |
| E Phantasmal Killer | A | Assist | (new) | Captures context + lvl in `onadd`. Use: failed → `"origin" [ "lvl" ^State 10 0 "Psychic" ^DamageRoll _ ] ^WithContext`; saved → ends Concentration (safe here: it runs after resolve). `turn.start` reminder. Good. |
| S Polymorph | A | Assist / Automate on self | better | Self-target branch (guide only covers buffs; sensible extension). `AskNumber`, then `^GainTempHP`, then `^AddDependent`. Cancelling the number leaves a bare Concentration row. |
| E Polymorph | B | Automate | (new) | **`onremove: … 0 "TmpHP" ^SetStat`** is an absolute set (guide §4 forbids it; flagged). It also wipes unrelated Temp HP: `^GainTempHP` keeps the larger value, so if you already had more, the Beast HP never applied. `CantSpeak` + `cast.before` confirm gives a double confirm on Verbal spells (needs a `CantCast` counter). `damage.after: _ TmpHP 1 < [ … "Concentration" ^RemoveEffect ] ?` is correct. |
| S Private Sanctum | A | Track | same | E row; M (lead sheet) added. |
| S Resilient Sphere | B | Assist | better (school worse) | **`school: Evocation`**: res/ has Abjuration, which I believe is the 2024 school (2014 was Evocation). The author likely used the 2014 value. The self-enclose branch is a good extension. |
| E Resilient Sphere | A | Assist | (new) | `damage.before: _ ( Confirm [ ) 0 \ - ] ? ) _ 0` correctly yields `-amount` or 0. The `roll.before` alert on every attack is noisy but harmless. |
| S Secret Chest | A | Track + state | better | `material: 5050` (5,000 chest + 50 replica, not consumed) is reasonable. Fixes res's invalid `duration: Inf`. |
| E Secret Chest | A | Track | (new) | `policy: replace` neatly implements "ends if you cast it again". The `^Options` viewdef, toggle Use and `onedit` are all correct. |
| S Staggering Smite | A | Assist | better (res stub) | Follows the smite pattern. Adds an `AttackType != "spell"` gate and a once-per-roll mark set only when `^Cast` ≥ 0. `level d6` Psychic added to the open roll or rolled alone. `time: Bonus Action` fixes res's `Bonus`. |
| S Stone Shape | A | Track (inst, none needed) | same | M (soft clay) added. |
| S Stoneskin | A | Automate (self) | better | Touch-buff pattern; `material: 100 consumed`. Transmutation matches res. |
| E Stoneskin | A | Automate | better | `\ _ : "Bludgeoning" = [ ^Resist 0 ] ? …  _ 0` contract correct on all 4 paths. |
| S Summon Aberration | A | Assist | better | AC 11+L, HP 40+10(L−4), L/2 attacks: all correct for the 2024 stat block. The alert's three `%d`s depend on an unspecified `^Format` argument order (guide gap). Variant via `^Menu` + `@ … ^AddDependent`. M 400 GP. |
| E Summon Aberration | B | Assist | (new) | Damage formulas correct (Claw 1d10+3+L, Eye Ray / Psychic Slam 1d8+3+L). The attack is `{ {1 20 SpellAttackMod} } ^RollPool` + "Did it hit?" confirm, so there's no Advantage/Disadvantage or nat-20 crit handling (comment says "double the dice by hand"). `lvl` has no `onedit`. Goes beyond the guide's "summons aren't modeled". It's useful, but the guide should rule on it. |
| S Summon Construct | A | Assist | better | AC 13+L, HP 40+15(L−4): correct. |
| E Summon Construct | B | Assist | (new) | Slam 1d8+4+L correct. Same RollPool / crit / Advantage caveats. |
| S Summon Elemental | A | Assist | better | AC 11+L, HP 50+10(L−4): correct (author was unsure; it is right). |
| E Summon Elemental | B | Assist | (new) | Slam 1d10+4+L, Fire type for Fire spirit, correct. Same caveats. |
| S Vitriolic Sphere | A | Assist | better | `2 * 2 +` = 10d4 at L4, +2d4 per level: correct. The delayed-damage row is added only after "Did any creature fail?". M (drop of bile). |
| E Vitriolic Sphere | A | Assist | (new) | `policy: many`; Use rolls 5d4 in the captured context, then `^RemoveSelf`. Correct (the delayed 5d4 doesn't scale). |
| S Wall of Fire | A | Assist | better | `1 +` d8 = 5d8 at L4, correct. |
| E Wall of Fire | A | Assist | (new) | Later damage with scaling, rolled as the spell. Uses `onuse` instead of the guide's `action.list` pattern, correctly (see Patterns). |
| S Animate Objects | A | Assist | better | Count = `SpellMod`, AC 15, HP 10/20/40: correct (2024). No M, correct for 2024. |
| E Animate Objects | B | Assist | (new) | Slam formulas exactly right: 1d4+3 / 2d6+3+mod / 2d12+3+mod, scaling `lvl 4 -` / `lvl 3 -`. The empty Bonus Action offer is a fine Track. Same RollPool / crit / Advantage caveats as the summons. |
| S Antilife Shell | A | Track (Concentration row) | better (res stub, range "10 ft" wrong) | Range `Self` is correct for 2024. |
| S Awaken | A | Track (inst) | better (res stub) | `material: 1000 consumed` (agate). The 30-day Charm is on another creature: prose. |
| S Banishing Smite | A | Assist | better (res stub) | Smite pattern; 5d10 Force flat (2024 has no upcast). CHA-save reminder. |
| S Circle of Power | B | Automate (via E) | mixed | **`duration: 1 min`** is wrong: 2024 (and res) is Concentration up to **10 min**. Otherwise correct (V only, Self, E). |
| E Circle of Power | B | Automate + Assist | better | `roll.before` Advantage via the shared `SaveSource` ask: correct. "Half becomes none" is a hack: magical saves set `pending`, and the next `damage.before` asks. `pending` is set on every magical save, success or failure, and is only cleared at `turn.start`. Out of combat a stale `pending` triggers a spurious confirm on unrelated later damage. Root cause is a model gap (no save-verdict → damage link). |
| S Cloudkill | A | Assist | better | `level d8` correct. |
| E Cloudkill | A | Assist | (new) | Pattern applied: `turn.start` move/save reminder, Use rolls in the captured context. |
| S Commune with Nature | A | Track (inst) | better (res stub; res duration "1 min" wrong) | `duration: Inst` correct for 2024. |
| S Commune | A | Automate | better (res stub) | The cumulative 25% check is traced correct: `n-1`×25, d100 ≤ p → "no answer"; the first cast exits early. `longrest.end` reset + `onedit`. Spell-level `state`/rest hook isn't covered by the guide. Cast without a learned instance (scroll) has no Self for `^State`. |
| S Cone Of Cold | A | Assist | same | `3 +` d8 = 8d8 at L5. M (glass cone). |
| S Conjure Elemental | A | Assist | better (res: wrong "half on save", untyped) | Element → variant via `^Menu`. |
| E Conjure Elemental | A | Assist | (new) | Engulf `lvl 3 +` d8 / repeat `lvl 1 -` d8 (8d8/4d8 at L5, both +1d8/level). Typed by an inline variant→type quote. The `held` gate with `onedit` is correct on all branches. |
| S Conjure Volley | A | Assist | better (res stub) | 8d8 Force, M (weapon). |
| S Contact Other Plane | A | Automate | same/better | `^SaveRoll` INT 15. On failure: `^RollPool` then `"Psychic" 0 ^Damage` (you take it), and Backlash via `^AddEffect` so it outlives the spell. The `0 = 0 = [ ] ?` dismiss path is correct. |
| E Contact Backlash | A | Automate | same | `0 "Incapacitated" ^AddDependent`, `longrest.end: ^RemoveSelf`. Greater Restoration removes it. |
| S Contagion | A | Assist | better (res stub) | 11d8 Necrotic only after "Failed"; ability → variant. `duration: 7 days` isn't in the guide's list (guide gap). |
| E Contagion | A | Track + Assist | (new) | Success/failure counters with viewdef, Use, `onedit` and a `turn.start` reminder gated on <3/<3. Correct. The "CON save when an effect would end Poisoned" rule is prose only (it's the target's). |
| S Creation | A | Track | same | M (paintbrush). The `Materials:` description line may collide with attribute parsing (guide gap, flagged). |
| S Destructive Wave | A | Assist | better (res stub, range wrong) | 5d6 Thunder + 5d6 chosen type; `@ ( 5 6 0 ) ^DamageRoll` stack correct. |
| S Dispel Evil and Good | A | Track | better (res stub) | Self, E, M (silver/iron). |
| E Dispel Evil and Good | B | Assist | (new) | Two `action.list` offers that end Concentration: correct. Missed automation: Break Enchantment can target **you**, so on you it could `^RemoveEffect` Charmed/Frightened instead of just alerting. |
| S Dominate Person | A | Assist | same | DC reminder, E. |
| E Dominate Person | A | Track | (new) | `reaction.list` offer to spend your Reaction: sensible. |
| S Dream | A | Assist | better | Messenger choice → variant via an inline Confirm quote; no E (row always added). Clean. |
| E Dream | A | Automate | (new) | `onadd` reads the variant (not a choice) to add `CantWalk` + dependent Incapacitated; `onremove` reverses `CantWalk`. Terror Use rolls 3d6 in the captured context. |
| S Flame Strike | A | Assist | better (res stub) | `: ( 6 0 "Fire" ^DamageRoll _ ) 6 0 "Radiant" …` = Ld6 + Ld6, both scale. Correct. |
| S Geas | A | Assist | better | Row only on failure. `duration: 30 days` isn't in the guide list. |
| E Geas | A | Assist | (new) | `policy: many`; Use rolls 5d10 Psychic as the spell. |
| S Greater Restoration | A | Automate (partly) / Assist | better (res stub) | On you: removes Charmed / Petrified / Contact Backlash; alerts for Exhaustion and reductions (no verb exists, model gap). The menu isn't filtered by `^HasEffect` (cosmetic). |
| S Hallow | A | Track | better (res: `Inf`, no material) | `Until dispelled`, `material: 1000 consumed`. |
| S Hand | B | Assist | better | Fist `2 * 5 -` d8 and Crush `2 * 6 -` d6 + mod are correct; `^SpellAttack` arg order is correct. "Crush (grappled target)" is offered on the **cast**, when nothing can be grappled by the hand yet. The whole menu is duplicated in the companion (resolve-order gap). The hand's HP (= your max HP) / AC 20 isn't shown. |
| E Hand | A | Assist | (new) | Bonus Action offer replays the menu in the captured context; stack correct. |
| S Hold Monster | A | Assist | better | `4 - SpellSaveDC \` gives DC and target count L−4; correct (given `%d` order). |
| S Insect Plague | A | Assist | better (res stub) | `1 -` d10 = 4d10 at L5. |
| E Insect Plague | A | Assist | (new) | Use: reminder + roll in the captured context. |
| S Legend Lore | A | Track (inst) | same | `material: 250 consumed`; the ivory strips are in a comment (can't express mixed materials). |
| S Mass Cure Wounds | A | Assist | better (res stub) | `8 SpellMod 0 ^HealRoll _` = Ld8+mod, asks the target. |
| S Mislead | A | Automate (via E) | better | S only, Self, C, E. |
| E Mislead | A | Automate | better | Dependent Invisible. Removed in `roll.after` on Attack/Damage (after Advantage applied) and in `cast.after`. Mislead's own cast.after fires before its row exists, so that's fine. Relies on `^RemoveDependent` being a no-op when already gone (unstated). |
| S Modify Memory | A | Assist | same | DC reminder; the Concentration row is the Track. |
| S Passwall | A | Track | same | M (sesame seeds). |
| S Planar Binding | A | Assist + Track | same/better | `material: 1000 consumed` (res lacked it). |
| S Raise Dead | A | Assist | better (res stub) | `material: 500 consumed`; reminder. |
| E Raise Dead | A | Automate | (new) | D20 Test gate `: "Check" = \ : "Save" = \ : "Attack" = \ "DeathSave" = \| \| \|` is correct. The flat group `0 0 -p 0 ^AddDice` matches the model's Exhaustion "flat group". `longrest.end` decrement / remove, plus `onedit` and viewdef. |
| S Regal Presence | A | Track (via E) | same | Correct metadata for Yolande's Regal Presence (M tiara). |
| E Regal Presence | A | Assist | same | Per-trigger Use: DC alert + 4d6 in the captured context. |

## Grade counts

| Grade | Count |
|---|---|
| A | 62 |
| B | 11 |
| C | 0 |
| F | 0 |

**Total:** 73 (48 spells, 4 blank effects, 21 added companions).

Every stack contract I traced holds on every path. All B grades are minor: two
metadata slips, three idioms that depend on unspecified engine behavior, and the
summon-roll caveats.

## Patterns

1. **Recurring damage on other creatures' turns: `onuse` on the row, not
   `action.list`.**
   - **Cards:** Wall of Fire, Cloudkill, Insect Plague, Regal Presence, Conjure
     Elemental, Geas, Vitriolic Sphere, Phantasmal Killer, Dream.
   - The author deviated from the guide's Cloudkill pattern, and was right to: an
     `action.list` offer spends *your* Action for damage that happens on others'
     turns.
   - **GUIDE:** the §12 Cloudkill pattern is wrong; it should use `onuse` (a Use
     entry).

2. **No way to end the spell from code: `"Concentration" ^RemoveEffect`.**
   - **Cards:** Phantasmal Killer (×2), Polymorph, Dispel Evil and Good.
   - The idiom is safe from a later hook or Use. It is unsafe inside the spell's own
     `onuse`: the model's Resolve order (onuse → effect row → Concentration) means
     Concentration may not exist yet.
   - **MODEL:** add `^EndSpell` / `^EndConcentration`. **GUIDE + MODEL:** state the
     Resolve order. Hand's duplicated menu has the same root cause.

3. **Cast-time choice → variant.**
   - **Code:** `{labels} : ^Menu : 0 < [ _ _ ] ? @ "Name" ^AddDependent`, plus
     `onadd` reading `^Variant`.
   - **Cards:** Summon ×3, Conjure Elemental, Contagion, Dream, Destructive Wave.
   - Clean and correct.
   - **GUIDE:** it's missing as a §12 pattern, with the note that `onadd` reading a
     variant is not a choice.

4. **"Did the target fail?" → row.**
   - **Cards:** Phantasmal Killer, Vitriolic Sphere, Contagion, Geas.
   - For lasting consequences on other creatures, a Confirm gates a
     `policy: many` / dependent row. It reaches Track + Assist without the E flag.
   - **GUIDE:** §8.3 "no row needed unless you must track something" gives no rule
     for when to add one.

5. **Other creatures that use your numbers.**
   - **Cards:** Summon Aberration / Construct / Elemental, Animate Objects.
   - The author recalled the stat blocks; I verified every formula as correct. The
     author rolled with `^RollPool` to keep your `roll.before` buffs out, and that
     loses Advantage/Disadvantage and crit handling.
   - **GUIDE** conflict: §1 says summons aren't modeled, yet the result is valuable.
   - **MODEL:** needs an "actor = other" roll so personal buffs skip it.

6. **Multi-typed damage → two rolls.**
   - **Cards:** Ice Storm, Flame Strike, Destructive Wave.
   - **MODEL:** `^DamageRoll` takes one typed group. Res/ used a multi-group roll.

7. **Self-target of non-buff spells.**
   - **Cards:** Polymorph, Resilient Sphere.
   - The author extended the "Cast on yourself?" rule sensibly.
   - **GUIDE:** the rule is scoped to buffs only.

8. **Metadata.** Overall it's very good, often better than res/: it adds `M` and
   costly `material:` everywhere, fixes `Inf`, `Bonus`, and the ranges for
   Antilife Shell, Destructive Wave and Commune with Nature.
   - **Two AUTHOR slips:**
     - Circle of Power `duration: 1 min` should be 10 min.
     - Resilient Sphere's school is Evocation (2014); 2024/res say Abjuration.
   - **GUIDE:** the value lists lack `7 days`, `30 days`, `Special` range, and
     mixed or partly consumed materials (Secret Chest 5050, Legend Lore).

9. **Rule tensions with the guide.**
   - **Absolute set on a resource.** Polymorph's `0 "TmpHP" ^SetStat` is needed but
     forbidden by §4. **GUIDE/MODEL:** distinguish resource stats from modifiers, or
     add a `^LoseTempHP`.
   - **Two confirms for one rule.** The `CantSpeak` counter plus the "can't cast"
     gate in `cast.before` gives a double confirm. **MODEL:** add a `CantCast`
     counter.

10. **Save verdict ↔ damage link.**
    - **Card:** Circle of Power.
    - The author built a stateful hack (stale `pending` out of combat).
    - **MODEL:** add a save-verdict / "half on save" flag on the damage entry.

11. **Track via the Concentration row alone.**
    - **Cards:** Locate Creature, Antilife Shell, Modify Memory, Hold Monster.
    - The author dropped `E` where res/ had it. That's acceptable because the model
      shows "Concentration (X)".
    - **GUIDE:** checklist item 9 doesn't say whether this counts. Instantaneous
      utility spells (Stone Shape, Awaken, Legend Lore) have no tier-floor
      statement either.

12. **Unspecified primitives the cards depend on.**
    - **GUIDE:**
      - the `^Format` argument order with several `%d`s: Summons, Hand, Hold Monster.
        If `%d` consumes top-first, their alerts print swapped numbers.
      - `#` is both the length op and the comment marker.
      - attribute/description boundary (Creation's `Materials:` line).
      - several views from one `viewdef` (Contagion).
    - **MODEL:**
      - `^RemoveDependent` when the instance is already gone (Mislead).
      - zero-dice flat groups (Raise Dead). The model's Exhaustion implies these are
        fine.

**Attribution:**
- **GUIDE:** 1, 3, 4, 7, 8 (lists), 11, 12.
- **MODEL:** 2, 5, 6, 9, 10.
- **AUTHOR:** 8 (two metadata slips) and Hand's cast-time Crush option.
- **No author bugs in stack handling, hooks, scopes, policy or Source ownership.**

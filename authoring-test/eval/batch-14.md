# Batch 14 evaluation

Scope: the 48 level 5–6 spells in `batches/batch-14.txt`, plus the 28 companion effects
the author added. That is 76 cards.

What I checked:
- **Metadata.** I checked level, school, casting time, range, duration, components and
  material cost on every spell against the 2024 PHB, with Bubbling Cauldron against
  Tasha's. All of it is correct, including the schools that changed in 2024
  (Reincarnate is Necromancy; Heal and Contingency are Abjuration), which the author
  wasn't sure about. In many cases the metadata is better than `res/`: about 30
  original cards leave out the `M` flag, Swift Quiver has `time: Bonus`, and Transport
  via Plants has `duration: 10 min` (2024 says 1 round).
- **Stack contracts.** I traced every code attribute on every path, including the
  `( [ ) : 0 = [ _ ] ? 1 - ( … $ ] .` loops, the nested guards in Summon Fiend, Magic
  Jar and Wind Walk, and both `damage.before` hooks. I found no contract violations.
- **`^Format` argument order.** It's ambiguous in the guide, so I checked the engine.
  `FormatArgs` in `src/traps.c` reads from `firstItem = state->top - numItems`
  upward, so the first `%d` takes the deepest (first-pushed) argument. The author
  assumed push order, which is correct, so Chain Lightning, Mass Suggestion and
  Seeming are correct.
- **Rules text.** Every description matches the blank input line for line.
- **Stat blocks.** The summon numbers the author recalled from memory (the stat blocks
  aren't in the card text) match the 2024 PHB as far as I know:
  - Celestial Spirit: Bow 2d6+2+lvl, Mace 1d10+3+lvl plus 1d10 Temp HP, Healing Touch
    2d8+lvl.
  - Draconic Spirit: Rend 1d6+4+lvl, Breath 2d6.
  - Fiendish Spirit: Bite 1d12+3+lvl, Fiery Strike 2d6+3+lvl, Claws 1d8+3+lvl,
    Death Throes 2d10+lvl.
  - All three: attacks = half the spell level.

No card is broken. The issues are a few missed idioms, some noisy prompts where the
model lacks information, and the summon spirits' attacks being rolled as if they
were yours.

## Per-card table

| Card | Grade | Tier reached | vs original | Issues |
|---|---|---|---|---|
| Reincarnate (S) | A | Assist (rolls 1d10, names the species) | better (stub; adds M + 1000 consumed) | `^RollPool` → `: 1 < [ _ ] ?` handles dismiss; `( {…} ) 1 - @` indexes correctly. |
| Scrying (S) | A | Assist (effective DC from both tables) | better | The tables are folded into the DC correctly: `{ 0 5 - 0 5 }` = {−5,0,+5}, `{0 2 4 10}`. The Location branch skips the save, which is correct. On the second menu's cancel, `[ _ ) _ ]` cleans the aux stack. Dropping `E` is fine (Concentration row). |
| Seeming (S) | A | Assist (CHA DC + Study DC) | better (adds the Investigation DC) | — |
| Steel Wind Strike (S) | A | Automate (N melee spell attacks, 6d10 Force) | better (asks the number of targets instead of 5 fixed attacks; adds M) | Model gaps: `^SpellAttack` can't mark the attack as melee, and the "1+ SP" material can't be written as `material:`. A dismissed attack doesn't shorten the loop (harmless). |
| Storm of Radiance (S) | A | Assist | better overall | Two `^DamageRoll`s (Radiant, Thunder) because the roll takes one type (model gap). `level 3 -` is correct (2 at 5). The original's single two-group roll was closer on this point. |
| Storm of Radiance (E) | A | Assist (Use re-rolls in captured context) | new | Uses the effect's Use instead of the guide's `action.list` Cloudkill pattern. That's semantically right (the save is triggered on other creatures' turns), but it departs from the guide. |
| Summon Celestial (S) | A | Track (variant via cast-time Confirm) | better (stub; adds M 500) | `Confirm [ "Avenger" … ^AddDependent ] ? "Defender" …` is clean. No `E`, so the effect belongs to the Concentration, which is correct. |
| Summon Celestial (E) | B | Assist (spirit attacks, Healing Touch, Temp HP) | new | The numbers are right. But the spirit's attacks go through `^SpellAttack`, so *your* `roll.before` riders apply: Bless adds 1d4, and your own Poisoned or Prone gives Disadvantage. Those are wrong numbers in common situations (the author flagged it). `lvl` is plain state with no `onedit`. The spirit's AC/HP (11+lvl (+2 Defender); 40+10/lvl above 5) is never shown. |
| Summon Dragon (S) | A | Track (choice → variant) | better (automates Shared Resistances, which the original said was impossible) | `{…} : ( ^Menu … ) \ @` is correct, and the cancel path cleans the aux stack. |
| Summon Dragon (E) | B | Automate (resistance) + Assist (attacks) | new | `damage.before: _ _ ^Variant ^Resist 0` is correct for the contract. Problems: (1) the same roll-hook leakage as Celestial; (2) Breath Weapon's damage type is a separate cast-time choice in 2024, but here it's tied to the Shared Resistance (`2 6 0 ^Variant ^DamageRoll`); (3) the 2024 Multiattack is Rend ×(lvl/2) **and** Breath Weapon, but the menu offers one or the other. |
| Swift Quiver (S) | A | Automate (2 attacks with a picked weapon) | better (stub; fixes `time: Bonus`) | `^PickAttack` can't be filtered to bows and crossbows (verb gap). `material: 1` for a non-costly quiver is harmless. |
| Swift Quiver (E) | A | Automate (Bonus Action offer) | new | — |
| Synaptic Static (S) | A | Assist | same/better (fuller reminder) | — |
| Telekinesis (S) | A | Assist | better | — |
| Telekinesis (E) | A | Assist (Magic action offer with DC) | new | — |
| Telepathic Bond (S) | A | Track (E row) | better (adds M) | — |
| Teleportation Circle (S) | B | Track (E row) | better (adds M, 50 consumed) | The author says "until the end of your next turn needs a turn count the model lacks", but it doesn't. A companion with `turn.start` setting a flag and `turn.end` doing `^RemoveSelf` when the flag is set expires it correctly. The generic E row stays until removed by hand. |
| Tree Stride (S) | A | Track + remind | better (stub) | — |
| Tree Stride (E) | A | Remind (`turn.end`: end outside a tree) | new | It reminds at every turn end for up to a minute, which is acceptable. |
| Wall of Force (S) | A | Track (Concentration row) | same (adds M) | — |
| Wall of Stone (S) | A | Assist (enclosure DEX DC, panel stats) | better | — |
| Arcane Gate (S) | A | Track | better | — |
| Arcane Gate (E) | A | Remind (Bonus Action offer) | new | — |
| Blade Barrier (S) | A | Assist | better (stub) | — |
| Blade Barrier (E) | A | Assist (Use re-roll, captured context) | new | Same Use-vs-`action.list` choice as Storm of Radiance. |
| Bubbling Cauldron (S) | A | Track (E companion) | better (adds M 500) | — |
| Bubbling Cauldron (E) | B | Assist (potion pool, ends on last) | new | Pool max `[ SpellMod 0 > [ SpellMod ] ? 1 ]` is correct. Problem: default `policy: unique` with no `onrefresh`, so recasting while a cauldron exists silently does nothing and the depleted pool isn't refilled. It needs `many` (two cauldrons can coexist; it isn't Concentration) or `replace`. Withdrawn potions can't be added to inventory (no item picker; acknowledged). |
| Chain Lightning (S) | A | Assist (targets = lvl−2, DC, 10d8) | same (adds M) | Format order is correct (verified in the engine). |
| Circle Of Death (S) | A | Assist (`2 * 4 -` dice) | same (adds M 500) | — |
| Conjure Fey (S) | A | Automate (melee spell attack 3d12+mod, upcast) | better (stub) | `( "Conjure Fey" ) 3 - 12 SpellMod "Psychic" ^SpellAttack` is correct. The attack can't be marked melee (model gap). |
| Conjure Fey (E) | A | Automate (Bonus Action re-attack, captured context) | new | — |
| Contingency (S) | B | Assist | better | It adds the effect with `policy: replace` (correct: a recast ends the old one), then *alerts the player to Use the row* to pick and pay. Two steps instead of the rules' "as part of casting". The model has no way to hand the picked spell to the effect (only one variant value), which is a real gap. |
| Contingency (E) | B | Assist (first Use: `^PickSpell`/`^Prepay`; second Use: `^Resolve`) | new | Contracts are clean (`: 9 ^Prepay : 0 < [ _ _ ] ?`, `"lvl" ^SetState "spell" ^SetState`). Issues: (1) the slots are paid at the first Use, outside Contingency's cast context, so the one-slot-per-turn gate isn't skipped; (2) two plain slots instead of the model's `stored spell` slot type, which has no write verb (guide gap); (3) no `onedit` for plain state; (4) the casting-time and "can target you" limits aren't checked (`^SpellInfo` lacks them); (5) `0 ^PickSpell` guesses the filter format. |
| Create Undead (S) | A | Assist (creature count by slot) + gate | better | `cast.before: _ "Create Undead" = [ … ^Prevent … ] ?` has a clean contract and the right default scope (it gates unprepared casts too). The per-corpse material can't be expressed. |
| Create Undead (E) | A | Remind (Bonus Action command) | new | — |
| Disintegrate (S) | A | Assist (`3 * 8 -` d6 + 40) | same (adds M) | — |
| Eyebite (S) | A | Assist | better | — |
| Eyebite (E) | A | Assist (Magic action re-target) | new | — |
| Find the Path (S) | A | Track | better (stub; adds M 100) | `24 hr` for "1 day" (guide list gap). |
| Flesh to Stone (S) | A | Assist | better | — |
| Flesh to Stone (E) | A | Track (pass/fail tally, viewdef, onedit) | new | A good use of `viewdef` with two `^Charges`. Three successes → `^RemoveSelf` (bound to Concentration, so the spell ends). Minor: cancelling the first `onedit` prompt skips the second. |
| Forbiddance (S) | A | Track (type → variant) | better (stub) | Material isn't marked consumed, with a comment explaining why. That's correct. |
| Forbiddance (E) | A | Assist (5d10 of the variant type, captured context) | new | — |
| Freezing Sphere (S) | A | Assist + hold option | better (the original left holding as prose) | `0 = [ _ 0 "Freezing Sphere" ^AddDependent ] ?` drops the level correctly; `4 +` gives 10 at level 6. |
| Freezing Sphere (E) | A | Assist (`many`; Use throws and removes) | new | A simpler alternative to the model's Prepay/`Stored` idea, and it works. The 1-minute fuse isn't tracked. |
| Globe of Invulnerability (S) | A | Track (E companion) | better (adds M) | — |
| Globe of Invulnerability (E) | B | Assist | new | `damage.before: _ … ^Confirm [ 0 \ - ] ? _ 0` is contract-correct (−amount or 0). But it asks a `^Confirm` on **every** damage taken while the globe is up, including weapon hits. That's noisy, and the cause is a model gap (no damage source). The save path through `"SaveSource" ^Ask` is a good fit. Ending as a pass (`1 ^EndRoll`) isn't "no effect" for half-on-save spells. |
| Guards and Wards (S) | A | Track | better (adds M 10) | — |
| Guards and Wards (E) | A | Assist (Use shows DC; `many`) | new | — |
| Harm (S) | A | Assist | better (stub) | — |
| Heal (S) | A | Automate on you (70+10/lvl, removes three conditions) | better (stub) | `0 0 ) "You" ^HealRoll` passes a flat mod correctly. |
| Heroes' Feast (S) | A | Automate (partake → effect) | better (stub; adds M 1000 consumed) | — |
| Heroes' Feast (E) | A | Automate (Poison resistance, immunities, +2d10 max HP and HP) | new | Clean deltas: `onadd … MaxHP + "MaxHP" ^SetStat ^Heal`, `onremove MaxHP "hp" ^State -`, delta-correct `onedit`. The 2d10 is a private `^Rand` in `onadd`, so the player sees no roll. Defensible: the guide is silent on whether a roll counts as a choice. |
| Instant Summons (S) | A | Track (E, many) | better (the original noted a singleton-row problem) | — |
| Instant Summons (E) | A | Remind (Magic action ends the row) | new | Several rows give same-label offers that collapse into one button. That's harmless because the rows are indistinguishable. |
| Irresistible Dance (S) | A | Assist | better | — |
| Magic Jar (S) | A | Track (E companion) | better | — |
| Magic Jar (E) | A | Automate (`CantWalk` while in the jar) + Assist | new | The counter delta idiom `"injar" ^State - CantWalk + "CantWalk" ^SetStat` is correct on every branch and in `onedit`. `onremove` reverses it. Minor: a dismissed host-death save (−1) is treated as a success. "No Reactions" and the stat swap are prose, with the reasons given. |
| Mass Suggestion (S) | A | Assist (DC + duration by slot) | better | Format order is correct. |
| Move Earth (S) | A | Track | same (adds M) | `2 hr` isn't in the guide's duration list (guide gap). |
| Planar Ally (S) | A | Assist (`^AskNumber` → `^Pay`) | better (stub) | — |
| Programmed Illusion (S) | A | Track | better | — |
| Programmed Illusion (E) | A | Assist (Study DC; `many`) | new | — |
| Summon Fiend (S) | A | Track (variant from menu) | better (adds M 600) | — |
| Summon Fiend (E) | B | Assist (per-variant attacks, Death Throes) | new | The contracts through three variant branches are clean. Problems: the same roll-hook leakage as the other summons; and Death Throes also triggers "when the spell ends", but there's no `onremove` reminder for the Demon variant, which is exactly the moment it matters. |
| Sunbeam (S) | A | Assist | better | — |
| Sunbeam (E) | A | Assist (Magic action new Line, captured context) | new (the original rolled later beams by hand) | — |
| Transport via Plants (S) | B | Track (E row) | better (fixes duration to 1 round) | The note says a 1-round row needs a turn count, but the guide's own Shield example is `duration: 1 round` + `turn.start: … ^RemoveSelf`. A companion with that hook would expire it automatically. |
| True Seeing (S) | A | Track (Confirm → AddDependent) | better (adds M 25 consumed) | This is the guide's "buff that can target an ally" pattern. |
| True Seeing (E) | A | Track | new | — |
| Wall of Ice (S) | A | Assist (`6 - 2 * 10 +` d6) | same (adds M) | — |
| Wall of Ice (E) | A | Assist (frigid air lvl−1 d6, captured context) | new (the original left it as prose) | — |
| Wall of Thorns (S) | A | Assist (lvl+1 d8 Piercing) | better (stub) | — |
| Wall of Thorns (E) | A | Assist (lvl+1 d8 Slashing via Use) | new | — |
| Wind Walk (S) | A | Automate on you (Confirm → effect) | better (stub) | — |
| Wind Walk (E) | A | Automate (B/P/S resistance, Prone immunity, gated on form) + Track (Stunned on revert) | new | `damage.before: _ "cloud" ^State 0 = [ _ 0 ] ? _ "Bludgeoning" ^Resist … 0` is correct on both paths. The Prone veto is gated on form. `onremove` reminds about the descent. Debatable: the resistances drop the moment reverting *starts*. Fly Speed and the action limits are prose (no stat or restriction mechanism). |

## Grade counts

| Grade | Count |
|---|---|
| A | 67 |
| B | 9 |
| C | 0 |
| F | 0 |

The B cards are Teleportation Circle (S), Transport via Plants (S), Contingency (S),
Contingency (E), Summon Celestial (E), Summon Dragon (E), Summon Fiend (E), Bubbling
Cauldron (E) and Globe of Invulnerability (E).

Tiers: 9 cards reach Automate for something on you (Heal, Heroes' Feast E, Wind Walk
E, Summon Dragon E's resistance, Magic Jar E's CantWalk, Steel Wind Strike, Swift
Quiver S and E, Conjure Fey S and E). Most spells reach Assist. Pure-flavor spells
are Track, which is correct for them.

## Patterns

1. **No handoff from a spell's `onuse` to the effect it adds.** *(MODEL)*
   - Contingency has to do its spell pick in a second step (the effect's first Use).
   - Heroes' Feast has to roll privately in the effect's `onadd`.
   - The only working channel is the `^AddDependent` variant. The author used it well
     for the summons' forms, Forbiddance's damage type and Summon Dragon's resistance,
     but it carries just one value.
   - The model's `stored spell` slot has no documented write verb. Needed: either
     `^AddDependent` returns the instance plus a way to set its state, or a
     "cast-time setup" for effects.
2. **Rolls made for other creatures go through your hooks.** *(MODEL + GUIDE)*
   - All three summon companions roll the spirit's attacks with `^SpellAttack`, so
     Bless, your Poisoned or Prone, and anything keyed on `AttackType "spell"`
     wrongly apply.
   - The model defers companions entirely, and the guide says only "summons stay the
     table's". It neither forbids rolling a spirit's attacks nor gives a safe way to.
   - The author also went beyond the card text, using the stat blocks from memory.
     The numbers are correct here, but a different author would make a different
     call. The guide needs a summon policy.
3. **Missed turn-based expiry idioms.** *(AUTHOR, helped by a GUIDE omission)*
   - Teleportation Circle ("until the end of your next turn") and Transport via
     Plants ("1 round") were left for manual removal. The author claimed the model
     can't do it.
   - The guide's own Shield example covers "1 round" (`turn.start ^RemoveSelf`).
   - A `turn.start` flag plus a `turn.end` removal covers "end of your next turn".
   - The guide should list the expiry idioms ("start of next turn", "end of next
     turn", "end of this turn") in its idiom table.
4. **Guide defects the author had to work around.** *(GUIDE)* The author resolved all
   of these correctly, but each will trip other authors:
   - The `damage.before` examples (`"Fire" ^Resist 0`, `_ ^Variant ^Resist 0`)
     contradict the `amount type -- delta` contract. The author wrote
     `_ _ type ^Resist 0` everywhere, which is correct.
   - The `^Format` argument order is ambiguous. The engine uses push order (first `%d`
     = deepest), and the author guessed right.
   - §8.2 says to answer `attack.list` with a bare `{"spell" "Name"}`, but §10 says an
     offer is `{label action detail enabled}`. The author used the §10 form.
   - `#` serves as both the comment marker and the list-length op.
   - The duration list lacks `2 hr` and `1 day`.
   - `material:` can't express sub-GP or per-target costs.
   - The `^PickSpell` filter, the stack effect of `^Resolve`, and a title for `^Menu`
     are all undocumented.
5. **Noisy prompts where the model lacks the fact.** *(MODEL)*
   - Globe of Invulnerability confirms on every damage taken, because damage carries no
     spell, magic or nonmagical source and no spell level.
   - Create Undead confirms "is it night?" on every cast (acceptable).
   - A shared `DamageSource` question, like `SaveSource`, would fix the Globe case and
     help Shield of Faith-style and anti-magic cards.
6. **Recurring "triggered by others" area damage uses the effect's Use, not
   `action.list`.** *(GUIDE)*
   - Affected: Storm of Radiance, Blade Barrier, Wall of Ice, Wall of Thorns and
     Forbiddance.
   - This is arguably *more* correct than the guide's Cloudkill pattern, because these
     saves happen on other creatures' turns.
   - The guide's §8.7 line "action.list: … an effect's Use" blurs the two. It should
     say when to use each so authors are consistent.
7. **Multi-type damage and melee/ranged spell attacks are missing.** *(MODEL)*
   - Storm of Radiance splits one roll into two.
   - Steel Wind Strike and Conjure Fey can't mark their attacks as melee.
   - The guide shows `^AddDice` with a type, but nothing lets a card build a
     multi-group damage roll from scratch.
8. **Effect policy defaults on E-row companions.** *(AUTHOR)* Bubbling Cauldron keeps
   the default `unique` with no `onrefresh`, so a recast is ignored. Other `many` cards
   (Freezing Sphere, Instant Summons, Programmed Illusion, Guards and Wards) got this
   right.
9. **Plain state without `onedit`.** *(AUTHOR, minor)*
   - Affected: the summons' `lvl`, Contingency's `spell`/`lvl`, and the captured `lvl`
     in the wall effects.
   - The guide's rule ("plain state the player might need to fix → onedit") is easy
     to miss when the value is only a copied cast level.
   - The guide could exempt values copied from context.

What the batch does well:
- Metadata is complete and correct.
- Contracts are clean throughout.
- Captured context is used consistently for later rolls.
- Cast-time choices become variants.
- Counter deltas are reversed correctly (Magic Jar, Heroes' Feast).
- The author's notes accurately flag nearly every real model gap.

# Batch 09 evaluation (level-1 spells, Create or Destroy Water … Thunderwave)

48 files, 68 cards: 48 spells, 4 companions that were in the blank files (Longstrider,
Mage Armor, Protection from Evil and Good, Shield), 15 `=E` companions the author
added, and one added `=I Goodberry`. The rules text is preserved verbatim in every
card (checked line by line).

Grading rule: a card is graded against the best result the model allows. When the
model can't express something (no target model, no turns for other creatures, no
`^RemoveItem`), that alone doesn't lower the grade if the author took the best
available route and commented it. It does lower the grade if the workaround is noisy,
leaks, or is inconsistent with the author's own pattern elsewhere.

Metadata was checked against the 2024 PHB. The author fixed many errors in `res/`:
missing `M` flags on 18 spells, the costly/consumed `material:` on Find Familiar,
Identify, Illusory Script, and Protection from Evil and Good, range Self on Detect
Evil and Good, Detect Poison and Disease, and Goodberry, and dropping the redundant
`E` on concentration spells that need no row (Fog Cloud, Hideous Laughter, Sleep).
There is one regression: Divine Favor's school.

## Per-card table

| Card | Grade | Tier reached | vs original | Issues |
|---|---|---|---|---|
| S Create or Destroy Water | A | Assist | better (stub; `M` added) | `: 10 * \ 5 * 25 +` gives 10·L gallons and a 25+5·L ft Cube, which is correct. It relies on an undefined `%d` argument order (first-pushed fills the first `%d`). |
| S Cure Wounds | A | Automate (You) / Assist | better (stub) | `2 * 8 SpellMod 0 ^HealRoll _` is correct. |
| S Detect Evil and Good | A | Track (Concentration row) | better (range fixed to Self) | none |
| S Detect Magic | A | Track | better (stub) | none |
| E Detect Magic (added) | A | Track + reminder | n/a | The `action.list` offer only shows an alert. Low value, but harmless and conformant. |
| S Detect Poison and Disease | A | Track | better (range Self, `M`) | none |
| S Disguise Self | A | Track + Assist (DC) | better (stub) | none |
| S Dissonant Whispers | A | Assist | better (stub) | `( … ^Alert ) 2 + 6 0 "Psychic" ^DamageRoll _` is correct. |
| S Divine Favor | B | Automate (via E) | better mechanically, worse metadata | `school: Evocation`. The 2024 spell is **Transmutation** (the 2014 school was Evocation; `res/` has it right). Everything else (Bonus Action, Self, VS, 1 min, no C) is right. |
| E Divine Favor (added) | A | Automate | n/a | `roll.before` on `Damage` and `AttackType weapon` adds 1d4 Radiant, which is correct. The `combat.end` end-it Confirm is an improvised convention, used sensibly. It is the victim of the Searing/Ensnaring context leak below. |
| S Divine Smite | A | Assist (offer → dice added to the roll) | better (stub) | It gates on melee and (weapon or unarmed), which is better than the guide's pattern. The once-per-roll mark is set only if `^Cast` succeeded. Stack traced OK: `1 + …^Confirm + ( …[ ) 8 0 "Radiant" ^AddDice ] ? ) … ^DamageRoll _`. The Fiend/Undead question is a Confirm (no target model). |
| S Ensnaring Strike | A | Assist | better (stub) | The offer is on weapon damage rolls (melee or ranged), which matches 2024. The alert gives both DCs and tells the player to remove the Concentration row on a save (no verb to end Concentration). |
| E Ensnaring Strike (added) | B | Assist (proxy timing) | n/a | **Context leak.** `onadd: ^CaptureContext` runs while the spell is cast from inside the weapon damage roll (smite pattern). Per model.md, it captures the *whole chain's* scalars: `Attack`, `AttackKind melee`, `AttackType weapon`, `Weapon`. The replayed `^DamageRoll` then looks like weapon-attack damage, so Divine Favor auto-adds 1d4 Radiant to the vine tick, and Hex, Hunter's Mark and Divine/Searing/Thunderous Smite offers appear on it. The `turn.end` stand-in for "start of the target's turn" is a reasonable proxy. Upcast `lvl`d6 is correct. |
| S Entangle | A | Assist | better (stub) | none |
| S Expeditious Retreat | A | Assist/Track | better (stub) | none |
| E Expeditious Retreat (added) | A | Assist (bonus-action reminder) | n/a | none |
| S Faerie Fire | A | Assist | better (orig alert only) | none |
| E Faerie Fire (added) | B | Assist (offer) | n/a | The rule is mandatory ("have Advantage"), but it became an optional offer because the app doesn't know the target (model gap, commented). Naming: an effect called "Faerie Fire" on *you* means "your attacks get Advantage". If the player adds it by hand because an enemy outlined *them*, it does the opposite of what they need. A name like "Faerie Fire (caster)" or a description warning would avoid that. Otherwise the offer is clean: it is hidden once Advantage is set, and it rolls the new d20 only if the first is rolled. |
| S False Life | A | Automate | better (orig set `TmpHP` absolute) | `^GainTempHP` keeps the larger value, which is correct. The `^RollPool` dismissed value (<0) is an assumption (undocumented). Stack traced OK. |
| S Feather Fall | A | Track | better (`M` added) | none |
| E Feather Fall (added) | B | Automate (with confirm) | n/a | **No expiry.** With Feather Fall you normally land without taking damage, so the table never enters falling damage. The row then lingers and asks "Is this falling damage?" on every later Bludgeoning hit until removed by hand. The author applied the `combat.end` convention to the other 1-minute effects but not this one. `0 \ - ^RemoveSelf` mid-hook relies on undefined semantics (does the delta survive `^RemoveSelf`?). |
| S Find Familiar | A | Track | better (`M`, `material: 10 consumed`, E) | The form isn't recorded. A `variants` list plus `^SetVariant` could hold the 11 named forms ("another CR 0 Beast" is open, so this is defensible). |
| E Find Familiar (added) | A | Track + reminder | n/a | `unique` matches "one familiar only". |
| S Floating Disk | A | Track (generic row) | better (`M`) | none |
| S Fog Cloud | A | Assist (radius) | better (dropped redundant E) | `20 *` radius per level is correct. |
| S Goodberry | A | Automate | better (range Self, `M`, implemented) | `"Goodberry" 10 ^AddItem` plus a generic E row as the 24-hour reminder. The berries can't be removed at expiry (no `^RemoveItem`, model gap, commented). |
| I Goodberry (added) | A | Automate | n/a | `[ … ^Confirm [ 1 ^Heal ] ? ] . 1` meets the `-- consumed` contract. Whether an item may come from a spell is not covered by the guide. |
| S Grease | A | Assist + Track | better (adds the re-save reminder, `M`) | A 1-minute non-concentration row with no `combat.end` cleanup (inconsistent with Divine Favor and Jump, but harmless). |
| S Guiding Bolt | A | Assist | better (stub) | `attack.list` is correctly wrapped as an offer whose action is a record. `0 >` consumes the verdict. |
| S Hail of Thorns | A | Assist | better (stub) | It gates on a ranged weapon and rolls a separate save-for-half roll (correct: the damage is not added to the weapon roll). |
| S Healing Word | A | Automate (You) / Assist | better (old API) | none |
| S Hellish Rebuke | A | Assist | better (orig had no trigger) | It follows the guide's `damage.after` pattern. It fires on every damage taken (no reaction tracking). |
| S Heroism | A | Automate (via companion) | better (stub) | none |
| E Heroism (added) | A | Automate | n/a | `turn.start: SpellMod ^GainTempHP` and the Frightened immunity confirm are correct. |
| S Hex | A | Assist | better (stub) | `^Menu` in `onuse` (not `onadd`) stores the ability as the variant, which is a nice touch. Cancel path traced: `: 0 < [ _ _ 0 "Hex" ^AddDependent ] ?`. The upcast duration can't be expressed. |
| E Hex (added) | B | Assist (offer) | n/a | +1d6 Necrotic is mandatory but became an offer (model gap: no target). It inherits the Searing/Ensnaring leak: the offer appears on DoT replay rolls. |
| S Hideous Laughter | A | Assist | better (upcast count, repeat-save reminder, `M`) | Two-arg alert (`level`, `DC`), so it depends on the undefined `%d` order. |
| S Hunter's Mark | A | Track | better (stub) | none |
| E Hunter's Mark (added) | B | Assist (offers) | n/a | Same model gap as Hex. The nested guard structure is correct (one offer per roll, damage or check). It also inherits the replay leak. |
| S Ice Knife | A | Assist | better (cleaner) | The verdict is dropped and the burst proceeds hit or miss, which is correct. Cold `level 1 +` d6 is correct. |
| S Identify | A | n/a (instantaneous; nothing to track) | better (`M`, `material: 100`) | none |
| S Illusory Script | B | Track | better (`M`, `material: 10 consumed`) | The generic E row is `unique`, so a second script leaves no second row. The author knew this (notes) and could have written a companion `=E` with `policy: many`. |
| S Inflict Wounds | A | Assist | better (stub) | none |
| S Jump | A | Track | same | none |
| E Jump (added) | A | Track | n/a | none |
| S Longstrider | A | Automate (via companion) | same | none |
| E Longstrider | A | Automate | same | Same deltas as the original. |
| S Mage Armor | A | Automate (via companion) | better | It refuses (with an alert) if you're wearing armor. |
| E Mage Armor | A | Automate | better (orig did `AC 3 +`, which breaks under armor) | Uses `ArmorBase` +3. The `applied` flag makes `onremove` reverse exactly what `onadd` did. `equip.after: _ _ WearingArmor 0 > [ ^RemoveSelf ] ?` ignores shields, which is correct. |
| S Magic Missile | A | Assist | same | `: 4 \ "Force" ^DamageRoll` gives n·d4 + n, which is correct. |
| S Protection from Evil and Good | A | Automate/Assist | better (`M`, `material: 25 consumed`) | none |
| E Protection from Evil and Good | A | Assist (confirms) | better (legacy `preroll`) | Uses the shared `SaveCondition` question. The type confirm is noisy (once per Charmed/Frightened add or relevant save), but there's no better route. |
| S Purify Food and Drink | A | n/a | better (stub) | none |
| S Ray of Sickness | A | Assist | better (hit reminder) | none |
| S Sanctuary | A | Track (via companion) | better (stub) | none |
| E Sanctuary (added) | A | Automate (ending) | n/a | Uses `roll.before` on Attack/Damage and `cast.after` (relies on announce-before-resolve, which the guide's ordering implies). The removal is automatic with an alert, not a confirm. |
| S Searing Smite | A | Assist | better (stub) | 1d6 per level added to the open roll; no C (2024), which is correct. |
| E Searing Smite (added) | B | Assist (proxy timing) | n/a | **Same context leak as Ensnaring Strike.** The captured chain includes the triggering weapon roll, so the burn tick picks up Divine Favor's 1d4 and shows smite, Hex and Hunter's Mark offers. Otherwise good: the save Confirm ends the effect with `^RemoveSelf`. |
| S Shield of Faith | A | Automate (via companion) | better (`M`) | none |
| E Shield of Faith (added) | A | Automate | n/a | `ACBonus` ±2 is correct. |
| S Shield | B | Assist | better | The author fixed the guide example's bugs (missing variant, `ac:`, the stray arg to `^RemoveSelf`). Stack traced OK on all 5 guard paths. Issues: (1) it prompts on *every* combat damage, including saves, AoE, and falls, not just attack hits. (2) The nested `^Cast` inside `damage.before` installs `=E Shield`, whose own `damage.before` (Force/Magic Missile) may join the running flow and double-prompt. Model semantics are unspecified; the author flagged it. |
| E Shield | A | Automate | better (orig `AC` direct) | `ACBonus` ±5, `turn.start` and `combat.end` removal. The Force question fires on every Force hit while it's up (≤1 round), which is acceptable. |
| S Silent Image | A | Assist/Track | better (`M`) | none |
| E Silent Image (added) | A | Track + reminder | n/a | Low-value alert offer, harmless. |
| S Sleep | A | Assist | same (`M` added, E dropped) | none |
| S Speak with Animals | A | Track (generic row) | better (row added) | none |
| S Thunderous Smite | A | Assist | better (stub) | `SpellSaveDC …^Alert` then `1 + ( … ^AddDice ] ? ) … ^DamageRoll _` is correct. |
| S Thunderwave | A | Assist | same | none |

## Grade counts

| Grade | Count |
|---|---|
| A | 59 |
| B | 9 |
| C | 0 |
| F | 0 |

The B cards: S Divine Favor, E Ensnaring Strike, E Faerie Fire, E Feather Fall, E Hex,
E Hunter's Mark, S Illusory Script, E Searing Smite, S Shield.

Every card meets the stack contract on every traced path. No verbs were invented.
Ownership is right throughout: `^AddDependent` for spell-owned effects, E for
self-only, and the You/Other Confirm for touch buffs. No choices were made in `onadd`.

## Patterns

1. **No target model, so mandatory riders become offers** (Hex, Hunter's Mark,
   Faerie Fire, Divine Smite's creature type, and Protection from Evil and Good's
   source type). This is the most common downgrade, and it traces to the **MODEL**.
   The author's proposal is good: a shared per-attack question such as "is the target
   your marked/outlined creature?" would turn three cards into `roll.before`
   automation.
2. **`^CaptureContext` combined with the smite pattern leaks attack fields into
   later rolls.** This is the one real cross-card bug in the batch. A spell cast from a
   damage-roll offer captures `Attack`/`AttackType`/`AttackKind`/`Weapon`, so damage
   replayed later looks like a weapon hit. It traces to the **GUIDE and MODEL**: the
   guide presents the Cloudkill capture pattern and the smite-nesting pattern
   separately and never warns that they combine, and the model says capture takes "the
   current chain's scalar fields". Fix the model so capture takes the frames from the
   cast frame up (or drop the roll frames), or have the guide say to use
   `"CastLevel" ^Context "lvl" ^SetState` when the spell can be cast inside a roll.
3. **Other creatures' turns, ending a spell, and short durations have no convention.**
   Ensnaring and Searing use `turn.end` as the proxy. "The spell ends" becomes an
   alert to remove Concentration. 1-minute effects get an improvised `combat.end`
   Confirm, applied inconsistently: yes on Divine Favor, Jump, Sanctuary, and Searing
   Smite; no on Feather Fall and Grease. The gaps trace to the **MODEL** (no `^EndSpell`
   verb, no hook for other creatures' turns) and the **GUIDE** (no endorsed
   proxy or expiry convention). The inconsistency is the **AUTHOR**'s.
4. **Incoming damage carries no source.** Shield can't tell an attack hit from other
   damage, or a Magic Missile from other Force damage. Feather Fall can't tell a fall
   from other Bludgeoning damage. The result is broad, noisy confirms. This traces to
   the **MODEL** (a damage-entry "source/kind" field would fix it). The Shield card
   also depends on unspecified semantics for a nested `^Cast` inside `damage.before`.
5. **Guide ambiguities and broken examples the author had to work around**
   (**GUIDE**):
   - The Shield example has three bugs: `_ "Shield" ^AddDependent` is missing its
     variant, it uses a nonexistent `ac:` attribute, and its `turn.start` leaves a
     stray hash before `^RemoveSelf`. It also contradicts section 8.3 (self-only
     spells should use E).
   - The Mage Armor pattern is elided exactly at the tricky part.
   - The `%d` argument order for multi-argument `^Format`/`^Alert` is undefined.
     Create or Destroy Water and Hideous Laughter depend on it.
   - Not specified: whether outputs survive `^RemoveSelf` mid-hook; the `^RollPool`
     dismissed value; whether authors may add companion `=E`/`=I` cards; and whether a
     generic E row can take `policy:` (Illusory Script).
   - The prose for `attack.list` ("answer with `{"spell" "Name"}`") contradicts its
     `-- offers` contract.

   The author caught every one of these and documented them. The cards are better
   than the guide's own examples.
6. **Author slips (minor):**
   - Divine Favor uses the 2014 school.
   - Illusory Script skipped a `policy: many` companion the author knew was needed.
   - Feather Fall's effect has no expiry.
   - Faerie Fire's caster-side effect shares its name with what reads as "you are
     outlined".
7. **Model gaps that are commented, not bugs:** `^RemoveItem` (Goodberry), upcast
   Concentration duration (Hex, Hunter's Mark), possession, and Reaction-availability
   tracking (Hellish Rebuke and Shield prompt every time).

## Overall

This is a strong batch. The metadata is cleaner than `res/` in about 20 places,
with only one regression. All stack contracts hold, and hook and scope choices follow
the guide. The author consistently reached the highest tier the model permits and
documented every limitation. The errors that remain come mostly from guide and model
gaps. The context-capture leak (pattern 2) is the one finding that needs a model or
guide decision before these cards ship together.

# Batch 10 evaluation

**Scope:** 48 files and 69 cards: 48 spells, 9 companion effects that came with the blanks, and 12 companion effects the author added (marked *added*).

**Method:** I compared each card against its blank, against `res/`, and against the 2024 PHB. I traced the stack on every path of every code attribute.

**Metadata.** All 48 spells have correct 2024 metadata: level, school, time, range, duration, components, ritual and costly materials. Many are improvements over `res/`:
- the M component restored on about 30 spells;
- `material:` costs on Arcane Lock (25, consumed), Continual Flame (50, consumed), Magic Mouth (10, consumed) and Augury (25);
- Flaming Sphere moved to Evocation;
- Enthrall's spurious C removed;
- Darkness changed to V, M (with C);
- old-engine values normalized: `Inf` becomes `Until dispelled`, `Bonus` becomes `Bonus Action`.

**Upcast arithmetic.** I verified it for every scaling spell. All are correct except Arcane Vigor.

## Grades

| Card | Grade | Tier reached | vs original | Issues |
|---|---|---|---|---|
| S Unseen Servant | A | Track (E row) | better (M) | None. The Bonus Action command could have been a reminder offer on a companion, but Track is reasonable. |
| S Witch Bolt | A | Automate (ranged spell attack, (L+1)d12) | better | The `attack.list` offer `{ "Witch Bolt" { "spell" "Witch Bolt" } 0 1 }` is the right shape. Detail 0 (could show "2d12 Lightning"). |
| E Witch Bolt | B | Assist/Automate (Bonus Action 1d12 in the cast context) | better (once-per-turn gate, context replay) | The action sets the flag *before* rolling: `[ 1 "used" ^SetState "origin" [ 1 12 0 "Lightning" ^DamageRoll _ ] ^WithContext ]`. A dismissed roll therefore burns the turn's use. The plain `used` flag has no `onedit`, which breaks the guide's "plain state must stay correctable" rule. A dimmed offer also can't be overridden by the player. |
| S Wrathful Smite | A | Automate (L d6 Necrotic into the open roll) + Assist (WIS DC) | better (was a stub) | The gate correctly adds `AttackType "spell" = 0 =` for "melee weapon or Unarmed Strike". The once-per-roll `^Applied` mark is set only after a successful `^Cast`. Metadata (Necromancy, V, no C) is right for 2024. |
| S Aid | A | Assist | better (was a stub) | `: 1 - 5 *` = 5 at level 2, +5 per level above 2. Asking "Is one of the targets you?" is a good multi-target adaptation. |
| E Aid *(added)* | C | Automate (MaxHP and HP deltas) | new | **Hand-adding the effect gives −5.** `onadd: "CastLevel" ^Context 1 - 5 * …` reads CastLevel 0 when the row is added from the Effects page. That is the usual way a Wizard gets Aid, since an ally casts it. MaxHP and HP then drop by 5, with no `onedit` to fix it. Otherwise excellent: `onrefresh` correctly raises to the larger cast, `onremove` reverses MaxHP and clamps HP, and it avoids `^Heal`, so Chill Touch doesn't block it. |
| S Alter Self | A | Assist (mode chosen at cast, which sets the row's variant) | better | Uses Menu, then `@ "Alter Self" ^AddDependent`. A cancelled menu still adds a variant-0 row (defensible). The row isn't bound to Concentration (no E). |
| E Alter Self | B | Automate (Natural Weapons attack); Track (Aquatic) | better | The record `{ "weapon" 0 "INT" "melee" { 1 6 "Slashing" } }` is invented: item 0 is undefined. The attack's `AttackType` becomes "weapon", not "unarmed", and proficiency/PB for item 0 is unknown. "INT" is hard-coded. Variant names nest parentheses: "Alter Self (Natural Weapons (Slashing))". |
| S Animal Messenger | A | Assist (CHA DC, hours) + Track | better (was a stub) | `2 - 48 * 24 +` hours is correct. Relies on the first-pushed value filling the first `%d`. |
| S Arcane Lock | B | Track | better (material, duration) | The generic "Spell (Arcane Lock)" row is `unique`, so a second lock collapses into the first. The guide's policy table names Arcane Lock as `many`, which needs a `policy: many` companion. The guide's tier table says the opposite, and the author flagged the contradiction (GUIDE). |
| S Arcane Vigor | C | Automate (ask N, heal N×HitDie + SpellMod, spend dice) | worse | **Off-by-one cap:** `onuse: 1 - NumHitDie [ …min… ] .` allows level − 1 dice, which is 1 at level 2. The text allows "one or two", +1 per level above 2, so the cap is `level`. The comment itself says "slot level − 1 (two at level 2)". The `res/` card had the right cap. Otherwise good: a `cast.before` warning when no dice are left, and a dismissed heal spends nothing. |
| S Augury | A | Automate (counts casts, rolls cumulative 25%) | better | Traced: `25 * 100 ^Rand <` gives the answer with probability 1 − 0.25×prior. It has a `longrest.end` reset and an `onedit`. |
| S Barkskin | A | Assist (self/other) | better (2024 Bonus Action, M) | None. |
| E Barkskin *(added)* | A | Automate (ACFloor 17) | new | Uses set-with-restore as the guide says, so the stale-restore risk with overlapping floors comes from the GUIDE. **MODEL:** `max(…, ACFloor) + ACBonus` with a Shield gives 19, where RAW gives 17. |
| S Beast Sense | A | Track (Concentration) | better (stub alert dropped) | None. |
| S Blindness/Deafness | A | Assist (L−1 targets, CON DC) | better | No row for a 1-minute effect on others, which is one valid reading of the guide (`res/` had E). |
| S Blur | A | Track | same | No incoming-attack hook (MODEL). |
| S Calm Emotions | A | Assist | better | None. |
| S Cloud Of Daggers | A | Assist ((2L)d4) | better | None. |
| E Cloud Of Daggers *(added)* | A | Assist (Use rolls; Magic-action move offer) | new | A hand-added row has lvl 0, which gives 0 dice. This inherits the GUIDE's Cloudkill pattern, so it isn't marked down. |
| S Continual Flame | B | Track | better (material 50, consumed) | Repeat casts collapse into one generic row; until-dispelled lights accumulate. Same `many` issue as Arcane Lock (GUIDE). |
| S Cordon of Arrows | A | Track (E row) | better (was a stub) | None. |
| E Cordon of Arrows *(added)* | A | Assist (DC, 2d4) + Automate (ammo count, ends at 0) | new | `(L−2)*2+4` is correct. It has `viewdef`, `onedit` and `longrest.end`. Hand-added: n = 0 (fixable via Edit). |
| S Crown Of Madness | A | Assist (WIS DC) | same/better | None. |
| E Crown Of Madness *(added)* | A | Assist (turn-start "maintain control?") | new | Ends the spell with `"Concentration" ^RemoveEffect`. `^RemoveSelf` would do the same through the bound E row (§8.3) without depending on a name. |
| S Darkness | A | Track (Concentration) | better (V,M; `res/` lacked M) | None. |
| S Darkvision | B | Track | same | It points at a companion that can't exist (below). It should add the shared sense effect with its range: `"150 ft" "Darkvision" ^AddDependent`. |
| E Darkvision *(added)* | **F** | Track | worse | **Identity clash:** `=E Darkvision` already exists ROM-wide (`res/Effects/Other/darkvision.txt`, the shared sense card that species use; the model's Senses row puts the range in the variant). Identity (kind, name) must be unique, so the packer rejects it, or it shadows the shared card. The author's note assumed it was legal. GUIDE: there is no list of shared effect names. |
| S Detect Thoughts | A | Track (C + E) | better | None. |
| E Detect Thoughts *(added)* | A | Assist (probe: WIS DC, ends the spell on success) | new | Same `"Concentration" ^RemoveEffect` note as Crown. The target's Arcana check against your DC could mention the DC. |
| S Dragon's Breath | A | Assist (ally: DC and (L+1)d6) / mode at cast | better (`res/` chose in `onadd`) | Traced both branches; contract OK. |
| E Dragon's Breath | A | Assist (exhale: DC, (lvl+1)d6 of the variant type) | better | Hand-added: lvl 0 gives 1d6 (pattern). |
| S Enhance Ability | A | Assist | better | Correctly omits CON. Extra targets L−1. |
| E Enhance Ability | A | Automate (mandatory Adv in `roll.before`, gated on the variant ability) | better (`res/` was an optional offer) | None. Initiative is covered (a DEX check). |
| S Enlarge/Reduce | A | Assist | better | The rows come from `^AddDependent`, so they aren't bound. Removing Enlarge by hand leaves "Concentration (Enlarge/Reduce)" (the `res/` card's `onremove` handled this). |
| E Enlarge | A | Automate (Adv on STR checks/saves; +1d4 of the roll's type on weapon/unarmed damage) | better | None. |
| E Reduce | B | Automate (Disadv; −1d4) | better | `0 0 0 4 ^Rand - 0 ^AddDice` rolls the d4 privately and hides it as a flat −r. The model allows a negative `num` ("A negative num subtracts (Bane, Mind Sliver)"), so `0 1 - 4 0 0 ^AddDice` would roll it visibly. The guide never says so (GUIDE). The "minimum 1" isn't enforced. The description still says "(manual)". |
| S Enthrall | A | Assist | better (no C, as in 2024/2014) | None. |
| S Find Steed | A | Assist (stat-block level) + Track | better | E on an `Inst` spell is reasonable here. The generic row's `unique` policy matches "replaced". |
| S Find Traps | A | prose (Inst) | better (stub dropped) | None. |
| S Flame Blade | A | Track (C + E) | better (M) | None. |
| E Flame Blade *(added)* | A | Automate (melee spell attack (lvl+1)d6 + SpellMod) | new | `^SpellAttack` can't mark the attack melee (MODEL). |
| S Flaming Sphere | A | Track (C + E) | better (no damage on creation; the `res/` card wrongly rolled at cast) | None. |
| E Flaming Sphere *(added)* | A | Assist (Use: DC + lvl d6; Bonus Action ram offer) | new | None. |
| S Gentle Repose | A | Track | same/better (M) | Repeat casts collapse into one row (finite duration, so minor). |
| S Gust of Wind | A | Assist | better | The Bonus Action direction change is prose (fine). |
| S Heat Metal | A | Assist (CON DC, L d8) | better (was a stub) | None. |
| E Heat Metal *(added)* | A | Assist (Bonus Action repeat in the cast context) | new | None. |
| S Hold Person | A | Assist (L−1 targets, WIS DC) | better | None. |
| S Invisibility | A | Assist (targets, self gate) | better | None. |
| E Invisibility | A | Automate (Invisible dependent; ends after an attack/damage roll or a cast) | better | When it ends, Concentration stays because the row isn't bound (fine for multi-target, a leftover for single-target). |
| S Knock | A | Assist (reminder) | same | None. |
| S Lesser Restoration | A | Automate (`^Choose`, with absent conditions dimmed) | better (was a stub) | Traced the `^Choose` argument order: correct. |
| S Levitate | A | Assist | same | None. |
| S Locate Animals or Plants | A | prose (Inst) | better (stub dropped) | None. |
| S Locate Object | A | Track (Concentration) | same | None. |
| S Magic Aura | A | Track | same/better (M) | Repeat casts collapse (24 hr, minor). |
| S Magic Mouth | B | Track | better (material 10, consumed) | Until dispelled and typically cast several times, so the row should be `many` (the `res/` comment already called the singleton "the known cost"). GUIDE. |
| S Magic Weapon | A | Assist | better | "Ends early if you cast it again" is handled with `"Magic Weapon" ^RemoveEffect` first. |
| E Magic Weapon | A | Automate (identifies the weapon once, then a flat +1/+2/+3 on its attack and damage) | better (`res/` was an optional offer) | Neat workaround for "spell can't pass the item". `onedit` resets it. The description says "press when using it" (stale, from the blank). |
| S Melf's Acid Arrow | A | Automate (attack, (L+2)d4) + Assist (miss half, delayed L d4) | better | Traced all three verdict paths (miss, dismissed, hit/crit); the aux stack is balanced. |
| S Mind Spike | A | Assist ((L+1)d8) | same | None. |
| S Mirror Image | A | Track/Automate via companion | better | None. |
| E Mirror Image *(added)* | A | Automate (with a confirm per damage entry) | new | Clever d6 loop, traced correct; `0 \ -` returns −amount. Model-forced weaknesses: it confirms on every damage entry; a two-type hit can cost two duplicates; the d6s are private `^Rand`. |
| S Misty Step | A | prose (Inst) | same | None. |
| S Moonbeam | A | Assist (L d10) | better (was a stub) | None. |
| E Moonbeam *(added)* | A | Assist (Use roll; Magic-action move offer) | new | None. |
| S Pass without Trace | A | Track (C + E) | same | None. |
| E Pass without Trace | A | Automate (Stealth +10 delta) | same | None. |

## Grade counts

| Grade | Spells (48) | Blank companions (9) | Added companions (12) | Total (69) |
|---|---|---|---|---|
| A | 43 | 6 | 10 | **59** |
| B | 4 (Arcane Lock, Continual Flame, Magic Mouth, Darkvision) | 3 (Witch Bolt, Alter Self, Reduce) | 0 | **7** |
| C | 1 (Arcane Vigor) | 0 | 1 (Aid) | **2** |
| F | 0 | 0 | 1 (Darkvision) | **1** |

## Patterns

1. **Captured CastLevel with no fallback for hand-added rows** (GUIDE, and partly MODEL).
   - Every added companion reads `"CastLevel" ^Context` in `onadd`. Added from the Effects page, the level is 0.
   - In most cards that is harmless: 0 dice in Cloud of Daggers, Moonbeam and Heat Metal; 1d6 in Dragon's Breath and Flame Blade; 0 ammunition in Cordon.
   - It is harmful in **Aid: −5 MaxHP.** A Wizard usually receives Aid from an ally, so that is the main path.
   - The guide's Cloudkill pattern and the model's Magic Weapon example have the same blind spot. Neither says what a hand-added row should do. Fix: "default a missing CastLevel to the spell's base level", or have the engine seed it.
2. **No catalog of shared effect cards** (GUIDE; AUTHOR misread the rule).
   - The guide never lists the effects that already exist ROM-wide: the senses (Darkvision with a range variant), the conditions, Concentration, the generic Spell row, Bless and Cover.
   - The author created a duplicate `=E Darkvision`, an F. They correctly guessed `Invisible` and `Concentration`.
   - The author also misread the uniqueness rule, thinking a same-name effect was legal.
3. **Generic "Spell (Name)" row policy** (GUIDE contradiction).
   - The tier table says Arcane Lock leaves a "Spell (Arcane Lock)" row. The policy table says Arcane Lock is `many`.
   - The generic row is `unique` per spell, so every until-dispelled, cast-it-on-several-objects spell (Arcane Lock, Continual Flame, Magic Mouth) collapses repeat casts into one row.
   - The guide should say: "multi-target lasting spells need an `=E` companion with `policy: many`".
4. **Choosing a mode at cast, and ending a concentration spell** (GUIDE, plus MODEL).
   - Alter Self, Dragon's Breath, Enhance Ability and Enlarge/Reduce all use the same good undocumented pattern: `^Menu` in `onuse`, then `variant name ^AddDependent`, without E.
   - Rows made this way aren't **bound** to Concentration. Removing Enlarge or Invisibility therefore leaves "Concentration (…)" behind. That is a model gap: an E row can't take a variant, and only E rows are bound.
   - The author also used `"Concentration" ^RemoveEffect` to end spells (Crown of Madness, Detect Thoughts), though §8.3's bound-row rule makes `^RemoveSelf` on the E row the cleaner exit. The guide never states it as the recipe for ending the spell.
5. **Roll primitives the model has but the guide doesn't document** (GUIDE), and some it lacks (MODEL).
   - The model allows a negative `num` and a `num`-0 flat group. The guide documents neither, so Reduce hid its −1d4 in a private `^Rand`, and Magic Weapon guessed `0 0 N 0 ^AddDice` (correct, as it turns out).
   - Genuinely missing (MODEL):
     - an unarmed-strike record with a custom die and ability (Alter Self guessed `{ "weapon" 0 "INT" "melee" … }`);
     - a melee flag on `^SpellAttack` (Flame Blade);
     - individual dice from a visible pool roll (Mirror Image);
     - a "you are attacked / hit by an attack roll" hook or flag (Blur, Mirror Image);
     - a "spell ends" verb;
     - passing data (an item, a count) from a spell's `onuse` to its effect.
6. **Formatting with several arguments** (GUIDE). `%d` ordering with two arguments is unspecified. The author consistently assumed the first-pushed value fills the first `%d`, in Animal Messenger, Blindness/Deafness, Hold Person and Dragon's Breath. If the engine pops the top value first, all four alerts swap their numbers.
7. **Once-per-turn and correction for plain state** (GUIDE).
   - Witch Bolt hand-rolled a `used` flag with `turn.start`, set it before the roll (so a dismissed roll burns the use), and gave no `onedit`.
   - Elsewhere the author did add `onedit` (Augury, Cordon, Mirror Image, Magic Weapon).
   - A built-in once-per-turn gate, or a `pool [1] turn` reset, would remove this class of bug.
8. **Expiry by rest** (GUIDE gap, consistently handled). The author approximated durations by rests: 1 hr ends on a short or long rest; 8 hr ends on a long rest; 1 min offers removal at `combat.end`. This is applied consistently and is sensible. The guide should endorse it or forbid it.
9. **Upcast arithmetic: one author error** (AUTHOR).
   - Correct everywhere else: L d6, (L+1)d12, (2L)d4, (L+2)d4, (L+1)d8, L d10, L−1 targets, `(L−1)*5`, `(L−2)*48+24` hours, `(L−2)*2+4` ammo, and +1/+2/+3 bands.
   - Wrong in Arcane Vigor, which gives L−1 dice instead of L. Its own comment contradicts the code's arithmetic.
10. **Stale companion descriptions** (GUIDE). The blanks carry old-engine one-liners: Reduce's "(manual)" and Magic Weapon's "press when using it". The guide says to keep descriptions as given, so automated cards now describe a manual flow. The guide should let authors rewrite a companion's short description.
11. **MODEL issues surfaced incidentally.**
    - The AC formula `max(…, ACFloor) + ACBonus` lets a Shield stack on top of Barkskin's floor of 17, giving 19 where RAW gives 17.
    - `turn.start` exists only in combat, which limits per-turn gates.

**Author quality overall:** high. Metadata is 48/48 correct for 2024. Every stack contract I traced holds on every guard path. Choices are kept out of `onadd`. Mandatory effects are automatic and optional ones are offers. Deltas are reversed. The author notes are accurate and identify most of the guide gaps above. The two real author errors are the Arcane Vigor off-by-one and the Darkvision identity clash; the Aid −5 bug is shared with the guide's own pattern.

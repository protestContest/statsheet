# Batch 02 evaluation

Scope: the 48 files in `batches/batch-02.txt`: 9 Epic Boons, 12 Fighting Styles and
27 General Feats. That's 49 cards, because the author added one companion effect
(`=E Nimble`, in `boon-of-speed.txt`).

Method:
- I traced the stack contract of every code attribute on every guard path. That
  includes the 40 copies of the ASI setup block, the Boon of Skill 18-flag bitmask
  loops, the GWF and Elemental Adept die loops, the HAM 3-way menu, and the Fortitude
  min/clamp chain.
- I checked every multi-argument `^Format`/`^Alert` against the engine's argument
  order (`src/traps.c` `FormatArgs`: the first value pushed fills the first `%d`).
- I checked `NumHitDie` semantics against `res/Stats.txt` and `src/views/action_menu.c`.
  It's the number of dice remaining, which is how the author used it.
- I checked that every description line in `blank/` survives unchanged in
  `authored/`. All of them do.

Overall, the code is clean and the stack discipline is excellent. There's one display
bug (Inspiring Leader) and no stack-contract bug. Every card is at least as good as
its `res/` original, except Inspiring Leader, whose core alert is now wrong. All 21
Epic Boon and Fighting Style originals are stubs (`featoffers: 0`, or a prereq line
only), so those cards are pure gains. Most deductions come from:
- model gaps (no way to read weapon properties, armor category, a Hit-Die heal source,
  or an "action taken" hook);
- one recurring author habit: once-per-turn flags in plain state with no way to
  reset them outside combat mode.

## Per-card table

Tier key: **Au** = Automate, **As** = Assist, **Tr** = Track. A card's mechanics are
listed in rules order.

| Card | Grade | Tier reached | vs original | Issues |
|---|---|---|---|---|
| Boon of Fate | A | ASI Au; Improve Fate As (offer on your d20 once rolled; Use rolls 2d4 for others) | better (stub) | The penalty is rolled privately: `4 ^Rand 4 ^Rand + ( 0 0 0 ) - 0 ^AddDice`, so the player never sees the 2d4. The model allows negative `num` (`0 2 - 4 0 0 ^AddDice`), but the guide doesn't say so. `combat.start` as "roll Initiative" is right. |
| Boon of Fortitude | A | ASI Au; +40 MaxHP Au; Fount As (`damage.before` confirm, roll, clamp) | better (stub) | Traced every path, including the Hit-Dice re-use (`AskNumber`, then lowering `NumHitDie`, then a min with the damage). Each path leaves one delta. Reaction use isn't tracked (no verb for it). The confirm fires on every damage instance. **The input text isn't the 2024 PHB** (PHB: +40 HP and +CON on heals once per turn; model.md even lists Fortitude under `heal.before`). Not the author's fault. |
| Boon of Irresistible Offense | A | ASI Au; Overcome Defenses As (reminder); Overwhelming Strike As (offer on Crit damage, flat bonus of the raised score) | better (stub) | The Overcome Defenses `^Alert` is modal and fires on **every** B/P/S damage roll, which is noisy. Using an offer instead of automatic for "roll a 20" is well argued. The flat bonus isn't doubled on a crit, which is correct. |
| Boon of Recovery | B | ASI Au; Restore Health Au (Use + Bonus Action offer, 1/LR pool); Draw From the Well As | better (stub) | Draw From the Well is a **parallel** short-rest row ("Spend Hit Point Dice (Draw From the Well)"), so the player must bypass the engine's own Hit Dice row. The model makes Hit-Dice heals "heal rolls, source Hit Die" with riders (Chef, Durable), so this should be a `roll.after` maximizing fresh dice on Hit-Die heal rolls. The guide exposes no context key for that (GUIDE gap). `onuse` and the offer duplicate code. Input text isn't the PHB 2024 version (Last Stand / Recover Vitality). |
| Boon of Skill | A | ASI Au; all skills Au; Expertise Au (choice slot) | better (stub) | The 18-iteration bitmask loop (`1 0 [ : 18 = [ _ _ ] ? … 1 + \ 2 * \ $ ] .`) traces correctly in both `onadd` and `onremove`. It only clears flags this card set, as the guide requires. Correct, but it's the hardest code in the batch to review: a "grant fixed flags" slot type is missing (MODEL). |
| Boon of Speed | A | ASI Au; Speed +30 Au; Disengage As (Bonus Action reminder); Nimble Tr (Dash offer leaves a row) | better (stub) | `0 "Nimble" ^AddDependent` gives correct ownership. The row ends at `turn.start` / `combat.end`. The invented ROM-global name "Nimble" risks a collision; "Nimble (Boon of Speed)" would be safer. The normal Dash doesn't trigger it (no hook, MODEL). |
| Nimble (E, companion) | A | Tr | new | Fine. `category: Other`, expiry hooks correct. |
| Boon of Spell Recall | A | ASI Au; Free Casting Au (`cast.after`, d4, refund by `LnSlotsUsed − 1`) | better (stub) | Traced: `\ _`, then guards for 1–4 and the d4 match, then the list lookup `\ 1 - @`. Correct. The d4 is private (`4 ^Rand`), which hides it from the player. The author chose that deliberately. |
| Boon of the Night Spirit | B | ASI Au; Merge with Shadows As (BA offer adds Invisible as a dependent); Shadowy Form As (confirm + `^Resist`) | better (stub) | Invisible only ends on `cast.after`. **Attacks, a wizard's other main action, don't end it**, though `roll.after: "Kind" ^Context "Attack" = [ "Invisible" ^RemoveDependent ] ?` would (Invisible's Advantage is already applied in `roll.before`). Shadowy Form confirms on every non-Psychic/Radiant damage (noisy; lighting isn't modeled). Contract `\ _ … ^Resist 0` traced OK. |
| Boon of Truesight | B | ASI Au; Truesight Tr (feature row only) | better (stub + ASI) | The model makes senses effect rows whose variant carries the range, and Truesight's confirm auto-succeeds vs illusions. `res/Effects/Other/truesight.txt` exists. So `onadd: "60 ft" "Truesight" ^AddDependent` was available. The guide never lists the existing effect cards or mentions senses (GUIDE gap). |
| Archery | A | Au (`roll.before` +2 flat on ranged weapon attacks) | better (stub) | Over-applies to thrown melee weapons (no property reader, MODEL). The author flagged it. Writing a flat bonus as `0 0 2 0 ^AddDice` was a correct guess; the guide never documents flat modifiers. |
| Blessed Warrior | A | As (setup learns 2 cantrips; level-up swap row; `cast.before` shows WIS attack/DC) | better (stub) | The picker allows any cantrip (no class lists, MODEL). It assumes the `^PickSpell` predicate format (undocumented). The level-up row has empty slots, so it's unclear when it counts as done (GUIDE). Stack traces OK, and the two-value Format order is correct. |
| Blind Fighting | B | Tr (row) + As (alert when attacking while Blinded) | better (stub) | It should add the Blindsight sense effect (`"10 ft" "Blindsight" ^AddDependent`; the card exists in res). GUIDE gap, as for Truesight. It can't clear the Blinded Disadvantage because there's no `^ClearFlag` (MODEL). |
| Defense | A | Au (ACBonus +1 synced to `WearingArmor` on add and `equip.after`) | better (stub) | Correct sync logic, and the delta is reversed in `onremove`. |
| Druidic Warrior | A | As | better (stub) | Same as Blessed Warrior. |
| Dueling | A | As (once-per-roll offer +2) | better (stub) | Mandatory text, but "one hand, no other weapon" is unknowable, so an offer is reasonable. |
| Great Weapon Fighting | A | Au after a confirm (mark + `roll.after` sets fresh 1–2 to 3) | better (stub) | The die loop traces correctly. Confirming on every melee weapon damage roll is noisy but defensible (no property reader, MODEL). |
| Interception | A | As (Reaction offer rolls 1d10+PB) | better (stub) | Fine. The equipment requirement is shown as detail. |
| Protection | A | As (Reaction reminder, enabled by `WieldingShield`) | better (stub) | Fine. |
| Thrown Weapon Fighting | A | As (offer +2 on ranged weapon damage) | better (stub) | Fine (can't tell Thrown from Ranged, MODEL). |
| Two-Weapon Fighting | A | As (offer: add the ability mod) | better (stub) | Correct `( 0 0 ) 0 ^AddDice` shuffle. It relies on `Ability` being visible in the damage roll (the guide implies it). |
| Unarmed Fighting | A | As (two `attack.list` entries, d6/d8; turn-start confirm rolls 1d4) | better (stub) | A weapon record with item `0` isn't documented (GUIDE). It's unknown whether PB is added. The built-in 1+STR entry remains. The confirm every combat turn is noisy, but the feat is unreachable for a wizard. |
| Ability Score Improvement | A | Au (two +1 setup rows; same ability twice = +2) | better (same function; `policy: many` replaces `repeatable`) | Correct per-row cap and revert. `policy: many` matches the guide. |
| Actor | A | CHA Au; Impersonation As (confirm then Advantage); Mimicry As (DC alert) | better | Uses a confirm where the original used an offer. Either is fine. |
| Athlete | A | ASI Au; Standing Up As (`turn.start` reminder while Prone); rest Tr | better | Climb Speed and Jumping stay prose (no stat, MODEL). |
| Charger | B | ASI Au; Improved Dash As; Charge Attack As (menu offer, once per turn) | better | **Once-per-turn flag in plain state** (`turn.start: 0 "charge" ^SetState`, `combat.end: …`) with no `onedit`. Outside combat mode `turn.start` never fires, so after one use the offer is gone until a combat. The model keeps Attack available out of combat. Gate on `"Combat" ^Context` or add an `onedit`. |
| Chef | A | ASI Au; Cook's Utensils Au (flag with remember); Replenishing Meal As (row heals 1d8); Treats Au (PB/LR pool, Use → temp HP or alert) | better | It isn't a Hit-Die rider for you (same GUIDE gap as Recovery). The slotless rest row's completion semantics are unclear (GUIDE). No `pinned: 1` despite a Use. |
| Crossbow Expert | A | DEX Au; Dual Wielding As (BA offer runs `^PickAttack`/`^Attack`) | better | Ignore Loading and Firing in Melee correctly need nothing. |
| Crusher | B | ASI Au; Push As (offer, once per turn); Enhanced Crit As (reminder on Crit B damage) | better | Same once-per-turn plain-flag lockout as Charger (`push`). |
| Defensive Duelist | A | DEX Au; Parry As (Reaction offer shows AC+PB) | better | Fine. |
| Dual Wielder | A | ASI Au; extra attack Au (BA offer; `offhand` state makes `roll.before` subtract a positive mod) | better | Clever and correct: `: 0 > 0 = [ _ ] ? ( 0 0 0 ) - 0 ^AddDice` removes only a positive modifier. |
| Durable | A | CON Au; Defy Death Au (Advantage on `DeathSave`); Speedy Recovery Au (Use + BA offer; spends a Hit Die only if not dismissed) | better (the original couldn't decrement Hit Dice) | Duplicated code in `onuse`/offer. |
| Elemental Adept | B | ASI Au; type via variant; 1→2 Au (`roll.after`); Ignore Resistance As (alert) | better on mechanics, **worse on repeatability** | No `policy:`. The comment relies on the default `unique` keyed by (name, variant), but guide §5 says repeatable feats use `many`. Every new copy is added with variant 0 *before* its setup row runs, so a second take before the first's setup collides with it. Nothing stops picking an already-taken type (`: ^SetVariant "type" ^SetState 1`). The `type` slot duplicates `^Variant`. The Ignore Resistance alert is modal on every matching spell damage roll. |
| Fey Touched | A | ASI Au; always-prepared Au; free casts Au (two LR pools in `cast.methods`); spell ability As (`cast.before` alert) | better (pools replace hand-written toggles) | Traced `cast.methods` on both branches, including `-1` on an empty pool. Correct. The PickSpell predicate (level 1 and Div/Ench) is right. Preparing a spell that isn't learned relies on the undocumented "claimed" concept (GUIDE). |
| Grappler | B | ASI Au; Attack Advantage As (offer before the d20); Punch and Grab As (once per turn, shows GrappleDC) | better | Same once-per-turn lockout (`grab`). |
| Great Weapon Master | B | STR Au; Heavy Weapon Mastery As (offer +PB, once per turn); Ferocity As (BA attack offer) | better | Same once-per-turn lockout (`hwm`). |
| Heavily Armored | A | STR Au; HeavyArmorTraining Au | better (the original couldn't set training) | The prereq `MediumArmorTraining 0 >` is now enforced. |
| Heavy Armor Master | A | STR Au; reduction As (menu: nonmagical / magic / not a hit, then `^Resist` and −min(PB, amount)) | better | The `( … ) |` triple-type test and the menu branches trace correctly. Heavy armor is detected by `ArmorDexCap 0 =` (heuristic, MODEL). **The input text isn't the 2024 PHB** (PHB: B/P/S from an attack hit reduced by PB, no Resistance clause). The author followed the given text and said so. |
| Inspiring Leader | C | ASI Au; self temp HP Au (SR pool); others As (alert) | **worse** (core alert wrong) | **Swapped Format arguments**: `… Level + : PB "Inspiring Speech: up to %d creatures gain %d Temporary HP" ^Alert` pushes (tempHP, PB). The engine fills the first `%d` from the deepest value, which is also the author's stated assumption, so it displays "up to *tempHP* creatures gain *PB*". The original did `PB \` to get the order right. The bug is duplicated in `onuse` and `action.list`. |
| Keen Mind | A | INT Au; Quick Study As (BA offer, menu of Study skills, `^CheckRoll`); Memory Au (+ `onedit` toggle) | better | Correct skill list for Study. |
| Lightly Armored | A | ASI Au; LightArmorTraining Au | better | Follows the given text. The 2024 PHB also grants Shield training; that's input data, not the author. |
| Mage Slayer | B | ASI Au; Guarded Mind Au-on-offer (`1 ^EndRoll`, SR pool); Concentration Breaker As | better (`^EndRoll` replaces "alert, then press Pass") | Same once-per-turn lockout (`broke`). |
| Martial Weapon Training | A | ASI Au; MartialWeaponProf Au | better | Fine. |
| Medium Armor Master | B | ASI Au; DEX-cap +1 Au (synced on add, `equip.after`, `levelup.after`) | better (the original couldn't model it) | **Misses its own ASI**: the typical pick is DEX 15→16 from this feat's setup row, but `onadd` runs *before* setup, and the setup action never re-syncs. So the +1 cap doesn't apply until the next equip or level-up. The three identical 4-line sync blocks also invite drift. Medium armor is detected by `ArmorDexCap − on = 2` (heuristic, MODEL). |
| Moderately Armored | A | ASI Au; Medium and Shield training Au | better | Prereq `LightArmorTraining 0 >` is now enforced. |
| Mounted Combatant | A | ASI Au; Mounted Strike As (Advantage offer); Veer/Leap Aside Tr | better | Fine. |
| Observant | A | ASI Au; skill choice Au (`choice 1 … "*Prof"`); Quick Search As (BA offer, WIS skills) | better (choice slot replaces ~15 lines) | Fine. |
| Piercer | B | ASI Au; Puncture As (offer: `^PickDie ^UnrollDie ^RollDice`); Perforate Au | better | **Perforate over-applies on crits**: `1 0 ^DieSize 0 "Piercing" ^AddDice` runs in `roll.before` of a Crit roll, and per the model "Crit doubles every damage die, rider dice included", so this adds 2 dice instead of 1. Fix: `0 0 0 ^DieSize ^Rand "Piercing" ^AddDice` (private roll as a flat). The guide doesn't state the doubling rule (GUIDE). It also has the once-per-turn lockout (`punct`). |
| Poisoner | A | ASI Au; kit proficiency Au; Prepare Poison Au (PB/SR pool, BA "Apply poison", next weapon damage +2d8 and DC alert, `onedit`) | better | Correct DC (max of DEX/INT idiom traced). Doses don't accumulate across rests, and the kit isn't checked (noted). |

## Grade counts

| Grade | Count |
|---|---|
| A | 36 |
| B | 12 |
| C | 1 |
| F | 0 |
| **Total** | **49** |

The B cards: Boon of Recovery, Boon of the Night Spirit, Boon of Truesight, Blind
Fighting, Charger, Crusher, Elemental Adept, Grappler, Great Weapon Master, Mage
Slayer, Medium Armor Master, Piercer.

The C card: Inspiring Leader.

## Patterns

### 1. "+1 to one ability of your choice" has no slot type (40 of 49 cards): MODEL/GUIDE
The guide's `bump` is the background +2/+1 picker; `choice` only sets flags to 1. The
author wrote one 7-line setup block and pasted it 32 times (plus 8 fixed-ability
`onadd` variants and a two-row ASI). I traced the block: it handles cancel, revert,
the cap, and the row's slot correctly, every time. The cost is review burden and
drift risk, not bugs. Needed: `asi: increase 1 {"STR" "DEX"} 20`, with the engine
handling picker, cap, apply, revert and Edit.

### 2. Once-per-turn limits in plain state lock up outside combat mode (6 cards): AUTHOR (MODEL contributes)
Charger, Crusher, Grappler, GWM, Mage Slayer and Piercer use
`turn.start: 0 "x" ^SetState` / `combat.end: …`. Turn events fire only through Take
Turn, but the model keeps Attack available at any time. A player who attacks without
Begin Combat sees the offer once, then never again until some later combat. None of
these cards has an `onedit`, even though guide §6 says plain state the player might
need to fix must have one. The author used `onedit` correctly elsewhere (Keen Mind,
Poisoner). Fixes:
- gate the flag on `"Combat" ^Context`;
- or add an `onedit`;
- best, a `pool [1] turn` reset (MODEL).

### 3. Weapon properties, hands and armor category are unreadable (≈12 cards): MODEL
Archery, Dueling, GWF, TWF, Thrown Weapon Fighting, GWM, Dual Wielder, Crossbow
Expert, Defensive Duelist and Unarmed Fighting all had to turn mandatory bonuses into
offers or confirms. HAM and MAM detect armor category through `ArmorDexCap`
heuristics. Needed:
- `item "heavy" ^WeaponHas`, or a properties bitmask in context;
- an `ArmorType` stat.

The author handled each case consistently and documented it.

### 4. The guide omits things the model already has: GUIDE
- **Hit-Die heal source.** The model says Hit-Dice heals are heal rolls with source
  Hit Die and Chef/Durable riders. The guide has no context key for it, so Boon of
  Recovery and Chef add parallel rest rows instead of a `roll.after` rider.
- **Existing effect cards.** Senses as effect rows with range variants (Truesight,
  Blindsight), and the Resistance and Invisible cards. Truesight and Blind Fighting
  ended at Track on the feature row.
- **Negative dice and flat groups.** The model has `num` < 0 and `num` 0 = flat. The
  author guessed the flat form (correctly). Boon of Fate rolled its penalty privately
  because it didn't know about negative dice.
- **Crit doubles rider dice.** The model states it; the guide doesn't. This caused
  the Piercer bug.
- **Undocumented formats.** `^PickSpell`'s filter format, a weapon record with item
  0, checklist rows with no slots, `prereq` = 0 (block or warn?), "claimed" spells in
  `spells.prepared`.

### 5. Modal prompt fatigue on unknowable conditions (≈9 cards): GUIDE + MODEL
"Mandatory → `roll.before`" collides with "the app can't know the condition". The
author picked confirms for facts about you (Actor, GWF, Night Spirit, HAM,
Fortitude) and offers for facts about the target (Dueling, Grappler, Mounted
Combatant), which is sensible but not something the guide prescribes. Some reminders
are modal on *every* damage roll of a type (Irresistible Offense, Elemental Adept,
Night Spirit). The guide should state the rule. The model would benefit from a
non-modal roll note (`text ^Note`).

### 6. `^Format` argument order is ambiguous: GUIDE (AUTHOR slip)
"Consumed from the stack in order" doesn't say which end comes first. The author
assumed first-pushed fills first `%d`, which matches `FormatArgs`. They applied it
correctly in Blessed Warrior, Druidic Warrior and Fey Touched, but inverted it in
Inspiring Leader. Add an explicit two-argument example to the guide.

### 7. Missing "action taken" and "attacked" hooks: MODEL
These would cover Night Spirit's "ends after an action", Nimble and Charger's
"when you take Dash", Interception, Protection and Parry's "when a creature
attacks", and tracking Fount of Vitality's Reaction (no verb spends the reaction). The author
substituted Action/Bonus-Action/Reaction list offers. That's the right fallback, but
Night Spirit also missed an available partial fix (ending Invisible on attack rolls).

### 8. Re-sync triggers for derived deltas: AUTHOR (MODEL contributes)
MAM and Defense re-sync on `onadd`/`equip.after`/`levelup.after`. MAM misses the most
common trigger, its own DEX ASI. A stat-change hook, or an `ArmorType` stat that lets
AC math express "medium cap 3 if DEX ≥ 16", would remove the need.

### 9. Repeatable feats and variants: AUTHOR (GUIDE unclear)
Elemental Adept used the default `unique` instead of the guide's `many`. Separately,
the guide never says what `^SetVariant` does on a (name, variant) collision, or how
to refuse a duplicate pick in setup.

### 10. No code reuse: MODEL
`onuse` is duplicated in `action.list`/`bonusaction.list` (Inspiring Leader, Boon of
Recovery, Durable). The MAM sync block appears 3 times. The ASI block appears in
both setup and `onremove`. A card-local named quote, or "offer action = this card's
Use", would remove it. The Inspiring Leader bug was copied into both places.

### Minor and stylistic
- No card sets `pinned: 1`, though six have a Use (Boon of Fate, Boon of Recovery,
  Actor, Chef, Durable, Inspiring Leader). AUTHOR, minor.
- **Guide inconsistencies the author correctly flagged:**
  - The Shield example writes `"Shield" ^RemoveSelf` while the verb table takes no
    argument.
  - `#` is both the comment marker and the length op (the Lucky example).
  - The hash-sign question behind the guide's `0 >` presence tests.
- **Input text vs the 2024 PHB.** These differences are in the shared `res/` text
  too, so they aren't the author's fault:
  - Boon of Fortitude, Boon of Recovery and HAM are not the PHB versions.
  - Lightly Armored omits Shield training.
  - Several prerequisites lack their ability minimums: Crusher STR/CON 13, Piercer
    STR/DEX 13, Dual Wielder STR/DEX 13, Inspiring Leader WIS/CHA 13.

  The `res/` comments already mark many of these as "verbatim text pending source
  doc".

## Top 5 patterns

1. **ASI "+1 to one of N" has no slot type** (40 cards). The code is correct
   everywhere but hand-copied; a slot type is needed. (MODEL/GUIDE)
2. **Once-per-turn plain flags with no reset outside combat and no `onedit`** (6
   cards, all graded B). (AUTHOR; MODEL should add `pool … turn`)
3. **Weapon properties, hands and armor category are unreadable**, forcing offers,
   confirms and `ArmorDexCap` heuristics (≈12 cards). (MODEL)
4. **The guide omits model capabilities**: the Hit-Die heal source, sense and other
   effect cards, negative/flat dice, and crit doubling of rider dice. These caused
   Boon of Recovery, Truesight, Blind Fighting, Piercer and the Fate penalty. (GUIDE)
5. **Modal prompt fatigue and an ambiguous `^Format` order.** The guide gives no rule
   for "mandatory but unknowable", and no two-argument Format example. The second
   produced the batch's only C (Inspiring Leader's swapped numbers). (GUIDE, plus an
   AUTHOR slip)

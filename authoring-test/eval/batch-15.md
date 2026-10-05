# Batch 15 evaluation

Scope: the 56 level 6–9 spells in `batches/batch-15.txt` (Word of Recall … Wish). The
blank files held 60 cards (the 56 spells plus the Sword, Mind Blank, Foresight and
Wish Stress effects). The author added 24 companion effects, for 84 cards in total.

What I checked:
- **Rules text.** Every blank description is preserved line for line. The only diffs
  between `blank/` and `authored/` are added attributes and added companion cards.
- **Metadata.** I checked level, school, casting time, range, duration, components and
  material cost on every spell against the 2024 PHB.
  - One error: **Sword** has `range: 60 ft`. That is the 2014 Mordenkainen's Sword
    value. The 2024 Arcane Sword has 90 ft, and `res/` agrees.
  - One value I couldn't confirm: Glibness `time: Bonus Action` (`res/` has Action).
    I believe 2024 made it a Bonus Action, but this should be double-checked.
  - Everything else is correct, and often better than `res/`. About 25 original cards
    leave out `M` or the `material:` cost (Plane Shift, Regenerate, Resurrection,
    Sequester, Simulacrum, Sword, Symbol, Antimagic Field, Befuddlement, Clone, Control
    Weather, Earthquake, Holy Aura, Sunburst, Telepathy, Astral Projection, Foresight,
    Gate, Imprisonment, Shapechange, True Polymorph, True Resurrection, Project Image,
    Delayed Blast Fireball, Magnificent Mansion).
  - The author also fixed other `res/` errors:
    - Forcecage is wrongly `C` in `res/`; it isn't Concentration in 2024.
    - Holy Aura's range is `30 ft` in `res/`; 2024 has Self.
    - Tsunami's range is `1 mi` in `res/`; 2024 has Sight.
    - Divine Word has `time: Bonus` in `res/`; the guide's vocabulary is Bonus Action.
- **Stack contracts.** I traced every code attribute on every path, including:
  - the menu loops (`( [ … $ ] . ) _` in Conjure Celestial, Prismatic Spray and
    Teleport);
  - the Glibness index loop over `^TestDice`;
  - Teleport's nested Mishap guard (`[ "Force" 0 ^Damage ] ? _`, where the guard skips
    the trailing `_` correctly);
  - Wish's three-level menu dispatch, including the empty-guard early exit inside the
    Resistance branch;
  - Wish Stress's `cast.after`;
  - Mind Blank's `damage.before` (`\ _ "Psychic" = [ "Psychic" ^Immune 0 ] ? 0`).

  I found **no contract violations**. Dominate Monster deliberately keeps `level` and
  consumes it with `9 = [ … ] ?`, which is correct.
- **`^Format` order.** Tsunami's `SpellSaveDC "dice" ^State "…%d…%dd10"` relies on the
  first-pushed value filling the first `%`. That matches the engine (`FormatArgs` in
  `src/traps.c`, as noted in the batch-14 evaluation).
- **Verbs.** Every verb used is in the guide. None are invented. `^PickSpell`'s filter
  and cancel value and `^RollPool`'s dismiss value are assumptions, and the author
  flagged both.

## Per-card grades

| Card | Grade | Tier reached | vs original | Issues |
|---|---|---|---|---|
| S Word of Recall | A | Assist | better (stub) | Keeps `sanctuary: 0/1` plain state on the spell instance with an `onedit`. The guide doesn't say whether spells may have state, but it's correct here. The first cast designates the sanctuary instead of teleporting. |
| S Conjure Celestial | A | Assist | better (stub) | Light-per-creature loop until Done. Upcast `level 3 -` gives 4d12 and `level 1 -` gives 6d12, both +1/level, which is right. Healing uses `SpellMod`, which is right. |
| E Conjure Celestial (added) | A | Assist | new | Captures the context and `lvl` for later baths. Its Use gets a generic "Use" label (model gap). |
| S Delayed Blast Fireball | A | Assist | better (`res` used the dead `onunconcentrate` and could only roll a base 12d6) | Adds the missing M. |
| E Delayed Blast Fireball (added) | A | Automate (dice accumulate) / Assist (roll) | new | Dice = `CastLevel 5 +`, +1 on `turn.end`. The explosion rolls in `onremove` behind Roll/Skip, so clean-up removals (rests, Concentration) can skip it. Use = `^RemoveSelf`, which also ends the bound Concentration. Nit: added by hand, `CastLevel` is 0, so dice = 5. |
| S Divine Word | A | Assist | better (stub; `time: Bonus`) | — |
| S Etherealness | A | Track (+ E) | better | Upcast for others is prose, which is fine. |
| E Etherealness (added) | A | Assist | new | The shunt damage `AskNumber … 2 * "Force" 0 ^Damage` in `onremove` is a good use of the effect's last word. Depends on `onremove` being allowed to open dialogs (guide gap). |
| S Finger of Death | A | Assist | same | — |
| S Fire Storm | A | Assist | better (stub) | — |
| S Forcecage | A | Assist + Track (E row) | better (`res` wrongly C, no material) | `material: 1500 consumed`. |
| S Magnificent Mansion | A | Track | better (adds M / 15 GP) | — |
| S Mirage Arcane | A | Track | same | — |
| S Plane Shift | A | n/a (nothing lasting) | better (M 250) | — |
| S Power Word Fortify | A | Automate (your share) | better (stub) | Uses the "your share of a pool" pattern, `AskNumber : 1 < [ _ ] ? ^GainTempHP`. |
| S Prismatic Spray | A | Assist | better | Per-target d8 via `^RollPool`, with the type indexed from a list. Indigo and Violet get reminders; 8 says "roll twice more". |
| S Project Image | A | Assist + Track (Concentration) | better (M) | `24 hr` for "up to 1 day" is fine. |
| S Regenerate | A | Automate (on You) | better (stub, no M) | The You/Other heal is correct: 4d8+15. |
| E Regenerate (added) | A | Automate (combat) | new | `turn.start: 1 ^Heal` only runs in combat mode. That's a model limit, and it's commented. |
| S Resurrection | A | Assist | better (stub, no M) | The 365-day toll is behind a confirm. |
| E Resurrection Toll (added) | A | Automate | new | The `cast.before` gate and Disadvantage on D20 Tests (Check / Save / Attack / DeathSave) are both correct, and it ends at `longrest.end`. |
| E Resurrection Penalty (added) | A | Automate | new | `0 0 0 "penalty" ^State - 0 ^AddDice` is a flat −p group, the same pattern as Exhaustion. It drops by 1 each Long Rest and removes itself at 0. Nit: this is an "add by hand" card for when *someone else* revives you, which the guide has no convention for. It probably belongs with Raise Dead too. |
| S Reverse Gravity | A | Assist + Track | better (M, DC) | — |
| S Sequester | A | Automate (on You) | better (material; real self case) | With "Other" there's no row. `res` kept one as a reminder; the guide allows none. |
| E Sequester (added) | A | Automate | new | Adds Invisible and Unconscious as dependents, and `damage.after: 0 > [ … ^RemoveSelf ] ?` ends it. Both condition cards exist in `res/Effects/Conditions`. |
| S Simulacrum | A | Track + Assist | better | Recasting refreshes the E row, which triggers the `onrefresh` alert. |
| E Simulacrum (added) | A | Assist | new | `longrest.rows` repair returns `-- done` correctly (`… : 1 < [ _ 0 ] ? 100 * ^Pay`). The `{}` slots are a guess about recurring-row semantics (guide gap). |
| S Sword | **B** | Assist | better mechanically, worse on range | **`range: 60 ft` is the 2014 value. 2024 has 90 ft** (`res/` has 90). The rest is good: `attack.list, prepared:` with a spell record, `SpellMod` instead of `res`'s `SpellSaveDC 8 - PB -`, and M added. |
| E Sword | A | Assist | better | Bonus Action repeat attack through `^WithContext`. Nit: the offer also shows on the casting turn ("on your later turns"). |
| S Symbol | A | Assist + Track | better | Follows the Glyph pattern: menu → `variant "Symbol" ^AddDependent`. A cancelled menu still leaves a row (variant 0) that can be fixed with Edit. |
| E Symbol (added) | A | Assist | new | `policy: many`, `variants:`, Use branches on `^Variant`, `onedit` sets the variant. The 6-name list is repeated three times (guide/model gap). |
| S Teleport | A | Assist | better (none) | Outcome menu loop. Off Target rolls 2d12 miles and 1d8 direction. Mishap rolls 3d10 Force, offers to apply it to you, and repeats. |
| S Animal Shapes | A | Assist | better (stub) | Asks the form's HP → `^GainTempHP` → `^AddDependent`, a reasonable departure from "E + companion" because the number can't be passed. Nit: the comment says "owned by the Concentration", but the spell isn't C, so the effect is owned by the spell. |
| E Animal Shapes (added) | **B** | Assist | new | The removal hack: `onadd: TmpHP "thp" ^SetState` and `onremove: TmpHP − min(TmpHP, thp)`. It's wrong when you already had more Temporary HP than the form (`^GainTempHP` keeps the larger, so it records and later strips your old pool), and when a later larger gain replaces them. Beast STR/DEX/CON/AC/Speed aren't modeled or reminded at a moment. The `cast.before` "can't cast" gate and the Bonus Action end are good. Root cause: no way to pass parameters (MODEL). |
| S Antimagic Field | A | Track + Assist | better (M) | — |
| E Antimagic Field (added) | A | Assist | new | `cast.before` confirm because you're inside your own aura. Item suppression stays prose (model gap). |
| S Antipathy/Sympathy | A | Assist + Track | better (M, mode row) | — |
| E Antipathy/Sympathy (added) | A | Track | new | Nit: no `onedit`, so a cancelled menu leaves variant 0 with no way to fix it (Symbol has one). |
| S Befuddlement | A | Assist | same (+M) | — |
| S Clone | A | Track | better (M, row) | Only one of the two costs fits in `material:` (guide/model gap, commented). |
| S Control Weather | A | Assist | better | Self-gate `cast.before, prepared: _ "Control Weather" = […] ?` works, but the guide doesn't say what form `spell` takes. |
| E Control Weather (added) | A | Assist | new | — |
| S Demiplane | A | Track | same | — |
| S Dominate Monster | A | Assist + Track | same+ | The level-9 reminder correctly consumes `level`. |
| S Earthquake | A | Assist | better (stub) | Rolls 1d6 fissures. Nit: the 1d10×10 ft fissure depth isn't rolled. |
| E Earthquake (added) | A | Assist | new | The `turn.end` save reminder matches "at the end of each of your turns". Use = collapse damage 12d6. |
| S Glibness | A | Track (E) | better (stub) | `time: Bonus Action` needs checking (see above). |
| E Glibness (added) | A | Automate | new | Always-beneficial "can replace with 15" → automatic in `roll.after`, a correct reading of the guide. The index loop over `^TestDice` traces cleanly, leaving the stack and aux stack empty. |
| S Holy Aura | A | Track (E) | better (range fixed, stub) | `material: 1000` (not consumed). |
| E Holy Aura (added) | A | Automate (saves) + reminder | new | Advantage on Save/DeathSave. Nit: the `damage.after` Fiend/Undead reminder fires on every combat hit; the app doesn't know who hit you (model gap). |
| S Incendiary Cloud | A | Assist | same+ | — |
| E Incendiary Cloud (added) | A | Assist | new | The `turn.start` reminder that the cloud moves is a nice touch. |
| S Maze | A | Assist + Track | same+ | — |
| S Mind Blank | A | Automate (on You) | same (port of `res`) | — |
| E Mind Blank | A | Automate | same | `damage.before` follows the contract exactly, unlike the guide's own example. |
| S Power Word Stun | A | Assist | same | — |
| S Sunburst | A | Assist | same (+M) | — |
| S Telepathy | A | Track | same (+M) | — |
| S Tsunami | A | Assist | better (stub; range fixed) | `duration: 6 rounds` isn't in the vocabulary (guide gap). |
| E Tsunami (added) | A | Automate (dice) / Assist | new | `moved` flag so the casting turn's `turn.end` doesn't decrement; 5d10 → −1d10 per turn. Wall height isn't tracked (it's commented). |
| S Astral Projection | A | Track | better (M) | The per-target cost stays prose (gap). |
| S Foresight | A | Automate (on You) | better | `"Foresight" ^RemoveDependent` before re-adding implements "ends if you cast it again". |
| E Foresight | A | Automate | better (`res` made mandatory Advantage an offer) | — |
| S Gate | A | Track | better (M) | — |
| S Imprisonment | A | Assist + Track | better | Confirms failure → restraint menu → row. |
| E Imprisonment (added) | A | Track | new | Nit: no `onedit` for the variant (same as Antipathy/Sympathy). |
| S Mass Heal | A | Automate (your share) | better (stub) | Heals your share and removes Blinded, Deafened and Poisoned only if you were healed, which is correct. |
| S Meteor Swarm | A | Assist | same | Two typed rolls. |
| S Power Word Heal | A | Automate (on You) | better (stub) | `MaxHP HP - ^Heal`, removes the five conditions, Prone → Reaction reminder. |
| S Power Word Kill | A | Assist | better (rolls only when needed) | — |
| S Prismatic Wall | A | Track (E) | better | No `onuse`, which is correct ("nothing happens at cast"). |
| E Prismatic Wall (added) | A | Assist | new | Per-layer menu. The layer index is staged in state because `^WithContext`'s stack sharing is undocumented. |
| S Shapechange | A | Assist | better | Same TmpHP-at-cast pattern as Animal Shapes. No casting gate (you keep Spellcasting), which is correct. |
| E Shapechange (added) | **B** | Assist | new | Same TmpHP min-hack edge-case bug as Animal Shapes. The form's STR/DEX/CON/AC/Speed aren't modeled (the description only). |
| S Storm of Vengeance | A | Assist | better (stub) | — |
| E Storm of Vengeance (added) | A | Assist | new | Turn counter with per-turn announcements and Use rolls the current turn's damage. Nit: past turn 10 the Use still rolls 1d6 Cold. |
| S Time Stop | A | Track (E) | better | — |
| E Time Stop (added) | A | Assist | new | Rolls 1d4+1 with a hidden `^Rand` in `onadd` plus an Alert. That's defensible but borderline against "a grant is silent". The countdown logic (turn.start −1, turn.end removes at 0) gives exactly N turns. |
| S True Polymorph | **B** | Assist + Track | same (+M) | Self-targeting (allowed: "one creature") isn't handled, though the same author handled it for Animal Shapes (Temp HP, can't cast). "If you maintain Concentration for the full duration, it lasts until dispelled": once the Concentration row goes, nothing tracks the now-permanent transformation, which violates "lasting things leave a row". |
| S True Resurrection | A | n/a | better (stub, material) | — |
| S Weird | A | Assist | same+ | — |
| E Weird (added) | A | Assist | new | — |
| S Wish | **B** | Assist | much better | Very good overall: duplicate via `8 ^PickSpell … ^Resolve` (no Stress), Instant Health heal, permanent `type "Resistance" ^AddEffect`, Stress, 2d4, d100 → the `lost` state gates `cast.before`. Issues: (1) Instant Health's "end all effects listed in Greater Restoration" is left by hand (alert), though Charmed and Petrified could use `^RemoveEffect` like Power Word Heal. (2) Spell Immunity on yourself lasts 8 hours and leaves no row. (3) `^PickSpell` filter and cancel semantics are assumed (guide gap). Wish can duplicate *any* spell, not only ones `^PickSpell` might offer (model). |
| E Wish Stress | A | Automate | much better | STR 3 by stored delta (`3 STR - : "str" ^SetState STR + "STR" ^SetStat`, reversed in `onremove`). `cast.after` rolls `CastLevel`d10 Necrotic with flags 3 (unpreventable + ignores resistance); cantrips are skipped. A `rested` flag separates the Long Rest part from the by-hand 2d4-day STR part. `onrefresh` restarts it. |

## Grade counts

| Grade | Count |
|---|---|
| A | 79 |
| B | 5 (Sword, E Animal Shapes, E Shapechange, True Polymorph, Wish) |
| C | 0 |
| F | 0 |

84 cards in total (60 given and 24 added). Every card reaches at least Track. Compared
with `res/`:
- Every graded spell is the same or better. Sword is mixed: better mechanics, worse range.
- About 18 `res/` cards were "Unimplemented" stubs.
- About 25 `res/` cards had missing or wrong component, concentration or range metadata.

## Patterns

**1. No way to pass parameters from a spell's `onuse` to the effect it adds (MODEL).**
This was the biggest source of contortions:
- Animal Shapes and Shapechange gain Temporary HP in the spell, then the effect reads
  `TmpHP` back in `onadd`. This is the only real (edge-case) bug class in the batch.
- Time Stop rolls in `onadd`.
- Tsunami can't record the wall height.
- Symbol, Antipathy/Sympathy and Imprisonment work around it with `variants`.
- Delayed Blast Fireball works around it via `CastLevel`.

Fix: `value … ^AddDependentWith` or a `Param` context key readable in `onadd`. A
"temporary HP owned by an effect" concept would remove the TmpHP hack entirely.

**2. Effect `onuse` as the "later roll" button, with a generic "Use" label
(MODEL + GUIDE).** About 12 added companions use the effect's `onuse` for later
damage or saves, because the trigger is other creatures moving or ending turns, not
your action:
- Conjure Celestial, Earthquake, Incendiary Cloud, Weird, Prismatic Wall, Storm of
  Vengeance, Tsunami, Symbol, Control Weather, Delayed Blast Fireball.

The guide's only worked example (Cloudkill) uses `action.list`, and it never says
which to choose. The label can't be named ("Detonate", "Roll damage"). Add a
`uselabel:` attribute and a sentence in §8.3 or §12.

**3. Undocumented lifecycle and verb semantics the author had to assume (GUIDE).**
- Whether `onremove` may open dialogs or roll, and whether it runs on clean-up
  removals (Delayed Blast Fireball, Etherealness). The author added Skip / 0 = none.
- `^RollPool`'s dismiss value.
- `^PickSpell`'s filter and cancel value, and `^Resolve`'s output.
- Whether `^WithContext`'s quote shares the data stack. Prismatic Wall stages a value
  in state to avoid relying on it.
- `^Format` order with several `%`. It's correct per the engine but not stated.
- `cast.before`'s `spell` operand form.
- What `{}` slots mean in a recurring rest row (Simulacrum).

None of these caused a bug, but each was a guess.

**4. The guide's own examples are inconsistent with its contracts (GUIDE).** §8.4's
`damage.before: "Fire" ^Resist 0` and `_ ^Variant ^Resist 0` leave extra values under
the delta when the contract is `amount type -- delta`. The author noticed and wrote
the contract-exact form (Mind Blank). Other batches may copy the broken example.
Related: the Lucky example uses `#` both as the length op and as an inline comment,
and the guide never says how to tell them apart.

**5. Vocabulary and data-shape gaps in metadata (GUIDE / MODEL).**
- Durations: `6 rounds`, "Until dispelled or triggered", "1 day".
- Ranges: `1 mile`, `500 miles`, `Sight`, `Unlimited`.
- `material:` can hold only one cost, so it can't express Clone's two items or Astral
  Projection's per-target cost.

The author picked sensible spellings, but the linter needs a closed vocabulary.

**6. Self-gating a spell's own cast (GUIDE).** Control Weather ("must be outdoors")
and Wish ("lost") use `cast.before, prepared:` on their own card, filtered by spell
name. It works, but the pattern is undocumented. A `self` scope, or a documented
idiom, would help. Etherealness's "ends instantly on the Ethereal Plane" is the same
need.

**7. Combat-only time (MODEL, accepted).** Regenerate, Time Stop, Tsunami, Delayed
Blast Fireball and Storm of Vengeance count on `turn.start` / `turn.end`, which only
fire in combat mode. Out of combat these degrade to by-hand. That's correct per the
guide ("time and durations aren't modeled"), and the author commented each one.

**8. Effects you receive from others' spells (GUIDE).** Resurrection Penalty is an
"add by hand" card for being revived by someone else. The guide's buff patterns only
cover you casting on yourself, and the descriptions of Wish Stress and Resurrection
Penalty say "add by hand" even when the card adds them itself. A convention, and a
place to put such cards (shared with Raise Dead and Revivify), is missing. Condition
card names (Invisible, Unconscious…) are also never listed in the guide; the author
guessed correctly.

**9. Lasting outcomes that outlive the tracking row (AUTHOR).** True Polymorph's
permanent transformation and Wish's 8-hour Spell Immunity on yourself leave nothing
behind. The author applied "lasting things leave a row" well everywhere else:
- generic E rows on non-concentration spells (Forcecage, Mansion, Clone, Telepathy,
  Astral Projection);
- variant rows on Symbol, Imprisonment and Antipathy/Sympathy.

**10. Uneven depth on self-targeting and automatable removals (AUTHOR).** Animal
Shapes handles the self case, but True Polymorph doesn't. Power Word Heal removes
conditions with `^RemoveEffect`, but Wish's Instant Health leaves Greater
Restoration's list to the player. Small inconsistencies, not errors.

**11. Metadata from memory (AUTHOR).** Only one confirmed miss in 56 spells (Sword's
2014 range of 60 ft). Glibness's casting time should be verified.

### Attribution summary
- **GUIDE:** patterns 2 (when to use `onuse` vs `action.list`), 3, 4, 5, 6 and 8.
  These caused no wrong cards here, but this author worked around each one
  explicitly; a less careful author would trip on them.
- **MODEL:** patterns 1, 2 (no use label), 5 (`material:` shape) and 7. Pattern 1 is
  the only one that produced incorrect behavior (the Temporary HP edge cases).
- **AUTHOR:** patterns 9, 10 and 11. They're minor: one metadata slip and two
  missing rows or automations.

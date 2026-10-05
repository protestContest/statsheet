# Batch 08 evaluation (Whip, 34 cantrips, 13 level-1 spells; 58 cards)

Scope: the 48 files in `authoring-test/batches/batch-08.txt`. That makes 58 cards: 48 primary
cards, the 2 effects the blanks already had (Guidance, Resistance), and 8 companion effects the
author added (Dancing Lights, Friends, Mage Hand, Produce Flame, Shillelagh, Thaumaturgy, Armor
of Agathys, Compelled Duel).

Cross-checks done on every card:
- **Metadata** (level, school, time, range, duration, V/S/M/C/R, material cost) against the 2024
  PHB and the `res/` originals. The author fixed many errors that were in the originals:
  - Missing **M** components added on Dancing Lights, Friends, Light, Mending, Message, Minor
    Illusion, Thorn Whip, True Strike, Word of Radiance, Alarm, Animal Friendship, Armor of
    Agathys, Bane, Bless, Color Spray, Comprehend Languages, Shillelagh and Chromatic Orb.
  - Range corrected to `Self` (Emanation) on Word of Radiance (was `5 ft`) and Arms of Hadar (was
    `10 ft`). Word of Radiance also gained its missing M.
  - `time: Bonus` corrected to `Bonus Action` on Produce Flame, Shillelagh, Armor of Agathys and
    Compelled Duel.
  - `material: 50` added to Chromatic Orb.
  - Whip `price: 2` and its weapon line are correct.
- **Stack contracts:** every `onuse`, hook and offer action was traced by hand, including the
  loops in Eldritch Blast, Sorcerous Burst and Chromatic Orb, the `min` idiom in Resistance, and
  the record edits in True Strike and Shillelagh. **No contract violations were found.** Every
  cantrip `onuse` drops `level` correctly with a leading `_`. The guide's own Fire Bolt example
  doesn't (see Patterns).
- **Originals:** 16 of the `res/` cards are "Unimplemented" stubs: Eldritch Blast, Produce Flame,
  Sacred Flame, Shillelagh, Sorcerous Burst, Spare the Dying, Starry Wisp, Thorn Whip, Vicious
  Mockery, Word of Radiance, Animal Friendship, Armor of Agathys, Arms of Hadar, Bane, Bless,
  Command and Compelled Duel. Every new version beats its stub.

## Per-card grades

| Card | Grade | Tier reached | vs original | Issues |
|---|---|---|---|---|
| Whip (I) | A | Assist (engine attack) | better | None. `1d4 Slashing martial finesse reach`, 2 GP. Mastery (Slow) is correctly left as prose: the `weapon:` grammar has no mastery property. |
| Acid Splash | A | Assist | same | None. DC reminder plus `CantripBonus 6 0 "Acid" ^DamageRoll`. |
| Blade Ward | A | Track | same | None. C+E gives a generic row bound to Concentration. No "you are attacked" hook exists, so Track is the ceiling (model gap). |
| Chill Touch | A | Assist | better | None. The rider alert on `0 >` (hit or crit) is a good addition. |
| Dancing Lights (S) | A | Track (+ reminder) | better | M added (correct for 2024). |
| Dancing Lights (E) | A | Assist (bonus-action reminder) | better (new) | None. The `bonusaction.list` offer label differs from the spell name, so it doesn't collapse into the spell's own entry. |
| Druidcraft | A | n/a (nothing lasting) | same | None. No code is right, but the guide's "every card must reach at least Track" conflicts with this (see Patterns). |
| Eldritch Blast | A | Assist | better (stub) | Loop traced: aux holds the beam count, and the dismiss path `[ ) _ ] ?` cleans up. Beams = `CantripBonus` (1/2/3/4). Correct. |
| Elementalism | A | n/a | same | None. |
| Fire Bolt | A | Assist | same | None. The offer shape `{ { "Fire Bolt" { "spell" "Fire Bolt" } } }` matches section 10 and section 8.2. |
| Friends (S) | A | Assist | better | M added (2024: "some makeup"). Reminder with the DC and the auto-success cases. |
| Friends (E) | A | Assist (end-condition confirms) | better (new) | It works, but it's noisy. `cast.after` asks after **every** cast (Shield, Mage Armor…), and an attack confirm followed by a damage confirm asks twice. Both are model gaps: a cast has no "forces a save" fact, and a roll has no "dealt damage" marker. Self-removal correctly takes the bound Concentration with it. |
| Guidance (S) | A | Automate (on self) | better | Touch-buff pattern done right (confirm, `^Menu`, cancel path `[ _ _ ] ?`, `@ "Guidance" ^AddDependent`). The menu shows "AnimalHandling"/"SleightOfHand", which is cosmetic. |
| Guidance (E) | A | Automate | better | Implements the 2024 text (every check with the chosen skill), not the input description's 2014 one-shot wording, and says so. Its correctness depends on the `Skill` context spelling (`"AnimalHandling"` vs `"Animal Handling"`), which the guide doesn't define. |
| Light | A | Track | same | M added. "Ends if you cast it again" is left to the table because the generic row's re-add behavior is undefined (guide gap). A companion `=E Light` with `policy: replace` would have automated it. |
| Mage Hand (S) | A | Track | better | None. |
| Mage Hand (E) | B | Assist (action reminder) | better (new) | The `action.list` offer is labeled `"Mage Hand"`, the same label as the spell's own automatic Action-list entry (`time: Action`). "Same-label offers collapse", so the cast entry and the control-the-hand entry merge. It should use a distinct label ("Control Mage Hand"), as Dancing Lights does. |
| Mending | A | n/a | better | M added. |
| Message | A | n/a | better | S M is correct. Dropping the original's E is fine for a 1-round effect. |
| Mind Sliver | B | Assist | worse (metadata) | `duration: Inst` is wrong: the 2024 duration is **1 round** (the original had it right). Code is fine. Dropping E is fine because the -1d4 is on the target. |
| Minor Illusion | A | Track + Assist (DC at cast) | better | M added. Showing the Study DC at cast time is a nice touch. "Ends if cast again": same guide gap as Light. |
| Poison Spray | A | Assist | same | None (d12, 30 ft). |
| Prestidigitation | B | **none** | worse | The original's E flag was removed. The 1-hour Minor Sensation/Magic Mark effects and the "three at a time" cap are lasting things, and the guide says "Anything lasting must leave a row". Keeping `E` would cost nothing. The author's note says the rule fits poorly, which is partly a guide ambiguity. |
| Produce Flame (S) | A | Track | better (stub) | None. |
| Produce Flame (E) | A | Assist | better (new) | Cloudkill pattern applied correctly: `^CaptureContext` in `onadd`, hurl via `"origin" [ … ^SpellAttack _ ] ^WithContext`. 2024's hurl doesn't end the spell, which is correctly reflected. No label clash (the spell isn't in the attack list). |
| Ray of Frost | A | Assist | better | Rider alert on hit. |
| Resistance (S) | A | Automate/Assist (on self) | better | Correct touch-buff pattern. The original put the type `^Menu` in `onadd` (guide violation); this one puts the choice in `onuse` and stores it as the variant. |
| Resistance (E) | B | Assist | better | The code is correct: `damage.before` traced, it leaves exactly one delta, uses the min idiom, clamps the dismissed `-1` to 0, and returns `0 \ -`. But **the identity `=E Resistance` collides with `Effects/Other/resistance.txt`** (the generic damage-type resistance). The collision was inherited from the blanks and `res/`. The author flagged it correctly; it's a data/guide problem, not an author error. "Once per turn" as a confirm is a reasonable Assist. |
| Sacred Flame | A | Assist | better (stub) | None. The cover rule is in the alert. |
| Shillelagh (S) | A | Track | better (stub) | M, Bonus Action, not Concentration: all correct for 2024. |
| Shillelagh (E) | A | Assist | better (new) | Record edit traced. Index 2 is the ability, set to `"INT"`. Index 4 is the dice list: `0` is the count (`CantripBonus 4 = 1 +` gives 1, or 2 at level 17) and `1` is the die from `{ 0 8 10 12 6 }`, so d8/d10/d12/2d6 is right. The Force choice edits `4 @ 2`. Model limits: Club/Quarterstaff isn't enforced, and `equip.after` confirms on **any** unequip. Both are documented. The model text endorses building from the `^PickAttack` record, but the guide doesn't document mutating it. |
| Shocking Grasp | A | Assist | same | Rider alert added. |
| Sorcerous Burst | A | Assist + Automate (exploding d8s) | better (stub) | Both loops traced. The counting loop keeps `i` on aux. In the explode loop, `8 ^Rand : ^DieCount 1 - \ ^SetDie` leaves `r` for the chain test. The SpellMod cap and chaining are right, and "you can" on an always-beneficial roll is automatic per the guide. It relies on three undocumented behaviors: `^AddDice` in `roll.after`, the new die's index, and the first-step timing. Plain `state` is used as scratch without `onedit`, which is justified. |
| Spare the Dying | A | n/a | better (stub alert removed) | None. |
| Starry Wisp | A | Assist | better (stub) | None. |
| Thaumaturgy (S) | A | Track (rows for 1-min effects) | better | Menu ordering trick `: 3 > [ _ _ ] ?` traced: it's correct. The 3-at-a-time cap isn't enforced (4 variants can coexist), which is minor and visible in the rows. |
| Thaumaturgy (E) | A | Automate (Booming Voice Adv) | better (new) | Correct `roll.before` gate on variant + Check + Intimidation. |
| Thorn Whip | A | Assist | better (stub) | M added. |
| Thunderclap | A | Assist | same | None. |
| Toll the Dead | A | Assist | same | A `^Confirm` replaces the original's menu (no cancel path needed). Correct. |
| True Strike | A | Assist | better | It edits the picked record (`2 "INT" !`, optional Radiant on `4 @ 2`) and adds the `(CantripBonus-1)d6` Radiant through a `roll.before` gated on `"Spell" ^Context "True Strike" =`. That's equivalent to the model's "second group in the record". M added. |
| Vicious Mockery | A | Assist | better (stub) | None. |
| Word of Radiance | A | Assist | better (stub) | Range `Self` and M corrected. |
| Alarm | A | Track | better | M added. |
| Animal Friendship | A | Assist + Track | better (stub) | `SpellSaveDC "...%d Beast(s)...%d"` assumes the first `%d` takes the deeper argument (level). The guide doesn't define this order. E is a sensible choice for a 24-hour charm. |
| Armor of Agathys (S) | A | Track | better (stub) | M, Bonus Action correct. |
| Armor of Agathys (E) | A | Automate (temp HP, auto-end) + Assist (retaliation reminder) | better (new) | `onadd`/`onrefresh` grant `5 × CastLevel` temp HP (clamped to ≥1 for a manual add), `onedit` corrects `lvl`, and it ends on `TmpHP 0 =` in `damage.after`. The retaliation reminder fires on every damage taken, including falls and spells. That's a model gap (no "hit by a melee attack" event). |
| Arms of Hadar | A | Assist | better (stub) | `level 1 +` d6 is correct. Range Self is correct. |
| Bane | A | Assist + Track (Concentration) | better (stub) | `2 +` targets is correct. Same `%d` order assumption as Animal Friendship. |
| Bless | B | Automate (on self, via `=E Bless`) | better (stub) | Missing **`material: 5`**: 2024 Bless needs a Holy Symbol worth 5+ GP. The author added `material: 50` for Chromatic Orb but missed this one. The pattern is right: an "Are you one of them?" confirm, then `0 "Bless" ^AddDependent`. `=E Bless` exists in `Effects/Other/bless.txt`, so the reference resolves. |
| Burning Hands | A | Assist | same | `level 2 +` d6. Equivalent to the original. |
| Charm Person | A | Assist + Track | same/better | Upcast target count added. Same `%d` order assumption. |
| Chromatic Orb | B | Assist + Automate (leap detection) | better | Traced and correct: level+2 d8, leaps = slot level, and the leap is offered only when hit and matched, with the `seen[value]` loop. **But `onuse` keeps `lvl`/`type`/`left` in Self's state.** Per model.md, a spell cast from a scroll and not learned has **no Self**, so the `^SetState`/`^State` calls have no instance. The aux stack would have worked for those three; only `leap` needs state. It also depends on `roll.after` finishing before `^SpellAttack` returns, and on list ids stored in state staying valid. Both are flagged by the author. |
| Color Spray | A | Assist | better | M added. |
| Command | A | Assist | better (stub) | `level` targets and the five commands are in the alert. |
| Compelled Duel (S) | A | Assist | better (stub) | V, Bonus Action, C+E correct. |
| Compelled Duel (E) | A | Assist (end-condition confirms) | better (new) | `roll.before` on Attack, `cast.after`, and `turn.end` confirms. Contracts are fine (`cast.after: _ _ …`). Same noise as Friends (every attack, every cast, every turn end): a model gap. |
| Comprehend Languages | A | Track | better | M added. It correctly does **not** set language stats. |

## Grade counts

| Grade | Count |
|---|---|
| A | 52 |
| B | 6 (Mage Hand E, Mind Sliver, Prestidigitation, Resistance E, Bless, Chromatic Orb) |
| C | 0 |
| F | 0 |

Total: 58 cards.

## Patterns

### Author: careful, contract-clean work with a few slips
1. **The stack discipline is excellent.** No contract violations anywhere, including three
   non-trivial loops. The author also spotted that the guide's own examples violate contracts
   (see 5).
2. **Metadata slips.** These are not systematic, but they show up on cards whose blanks give no
   hint:
   - Mind Sliver's duration (`Inst` instead of `1 round`).
   - Bless's costly component (`material: 5`).
   - On the other side, the author fixed about 18 missing M flags and 2 ranges from the originals.
3. **Offer labels that collide with the spell's own automatic entry** (Mage Hand). Nothing in
   the guide warns that a companion's `action.list` label equal to the spell's name collapses
   with the cast entry. Mostly author, partly guide (the collapse rule is stated only in section
   10, with no warning about companions).
4. **Dropping a row where the original had one** (Prestidigitation). This is the author leaning
   on "no code for narrative spells". The guide's "every card must reach at least Track" /
   "anything lasting must leave a row" rule should have kept the `E`.

### Guide (unclear, wrong, missing)
5. **The guide's examples break their own contracts.** Fire Bolt leaves `level` on the stack in
   section 8.3. Shield's `onuse: _ "Shield" ^AddDependent` has no variant, and
   `turn.start: "Shield" ^RemoveSelf` leaves a stray string (section 2). The author compensated;
   a less careful author would copy the bug.
6. **`%d` order with several arguments is undefined.** This affects every upcast "up to N
   targets, DC D" alert (Animal Friendship, Bane, Charm Person, Command, Bless). The author
   assumed first pushed = first placeholder.
7. **Generic-row semantics are missing.** It's undefined what a second cast does to a "Spell
   (Name)" row. That covers "ends if you cast it again": Light, Minor Illusion (and Mage Hand,
   Produce Flame, Shillelagh via `unique`). A generic row also can't hold a detail such as a
   DC. The guide should also say whether narrative or instantaneous spells are exempt from
   "at least Track" (Druidcraft, Elementalism, Mending, Message, Spare the Dying,
   Prestidigitation).
8. **Undocumented attack-record editing.** `^PickAttack`'s record layout, its index meanings,
   whether `!` on it is allowed, and what the ability field means are all inferred (True Strike,
   Shillelagh). model.md endorses the approach but gives no worked example.
9. **The Scope and Self rules for spells are incomplete:**
   - Are cantrips "prepared" (all attack cantrips use `attack.list, prepared:`)?
   - When should a spell's hook use the default scope instead (True Strike, Sorcerous Burst)?
   - There's no Self during a scroll cast. model.md says this; the guide doesn't, and that's
     what caught Chromatic Orb.
10. **Naming and ownership of shared effects.** `=E Resistance` exists twice (cantrip companion
    and generic damage resistance). That's a real duplicate identity in the input data. Nothing
    says where shared effects like Bless live; the author guessed right.
11. **Roll-flow sequencing isn't specified:**
    - whether `^AddDice` is valid in `roll.after`, and where the new die lands;
    - when the first `roll.after` fires;
    - whether `^SpellAttack`'s damage roll and its hooks finish before it returns;
    - list-id lifetime;
    - scratch state versus "plain state needs `onedit`".

    Sorcerous Burst and Chromatic Orb depend on all of these.
12. **Smaller gaps:** canonical skill hashes for the `Skill` context; hash signedness (`0 >` on
    a hash); `$` semantics in nested quotes; and a counted-loop idiom.

### Model (missing capability)
13. **No incoming-attack event.** Blade Ward stops at Track. Armor of Agathys' retaliation turns
    into a reminder on every `damage.after`. The same gap will hit Shield, Mirror Image, Blur,
    Dodge and Warding Bond.
14. **There's no fact about what a cast or an attack did.** Friends and Compelled Duel need
    "this cast forced a save" or "targeted an enemy other than X", so they fall back to a confirm
    on every cast, attack, damage roll or turn end. That's correct but noisy.
15. **No item identity or name filter in `^PickAttack`, or in `equip.after` against a remembered
    item.** So Shillelagh can't restrict to Club/Quarterstaff, and it asks on every unequip.
16. **No pickers** (`^PickSkill`, `^PickDamageType`). The `{…} : ^Menu : 0 < [ _ _ ] ? @`
    boilerplate is copied into Guidance, Resistance, Sorcerous Burst and Chromatic Orb.
17. **No weapon mastery property.** That's harmless for a Wizard, but the weapon grammar should
    either list mastery as prose-only or add it.

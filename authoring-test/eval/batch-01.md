# Batch 01 evaluation

Scope: the 48 cards in `batches/batch-01.txt`. That's 15 conditions, 14 other effects,
16 backgrounds and 3 epic boons. The author added no companion cards to these files.
(The other 9 boons in `authored/Features/Epic-Boons/` belong to another batch and
aren't graded here.)

Method:
- I traced the stack contract of every code attribute on every guard path.
- I checked every background's ability list, feat, skills, tool and Equipment A list
  against the 2024 PHB. All 16 are correct.
- I checked every `^AddItem` name against the `=I` cards under `res/Items`.
- I checked that every description line from `blank/` survives unchanged. All of them
  do. The author added a blank line before each description.

Overall, the code is very clean. There are **no stack-contract bugs** in this batch,
including the long hand-written ones (the Concentration DC max/clamp, the Energy
Resistance list-membership quote, the Wayfarer nested menu, the Exhaustion
`onedit`). The author's notes are unusually accurate: almost every real problem below
was already flagged there. Most of the defects trace back to gaps or contradictions in
the guide.

## Per-card table

| Card | Grade | Tier reached | vs original | Issues |
|---|---|---|---|---|
| Blinded | A | Automate (attack Disadv) + Assist (shared `ReliesOn` → auto-fail confirm) | better | Matches the model's "Relies on → auto-fail reminder". It skips Initiative (`"Skill" ^Context "Initiative" = [] ?`), which is sensible but is the author's ruling. Treating `"Both"` as "needs sight" is a guess, because the guide doesn't define it. The original only alerted. |
| Charmed | A | Track + reminder | same | An `^Alert` on every attack roll. Not reminding on damaging spells is justified in the comments (no signal). |
| Deafened | A | Assist | better | Same structure as Blinded. |
| Exhaustion | B | Automate | mixed | The logic is correct: `onrefresh` adds a level, `0 0 <-2L> 0 ^AddDice` applies the flat group on Check/Save/Attack/DeathSave, the Speed delta is reversed in `onremove`/`onedit`, and level 6 confirms then calls `^Die`. Two issues. (1) `longrest.end: "level" ^State 1 - …` decrements the level itself, but guide §8.8 and the model's rest table say the engine's long rest already does "Exhaustion −1". One of them is wrong, so there's a double-decrement risk. The author flagged this, and the root cause is the guide (it doesn't say where the level lives). (2) There's no `viewdef`, so the row never shows the **level**. The original had `viewdef: ^Spacing ["rank" ^State] ^Value`. Plain state gets no widget automatically, so this is a Track regression. |
| Frightened | A | Assist (confirm → Disadv) | better | A card-local line-of-sight confirm on checks and attacks, exactly as the model specifies. The original applied Disadvantage unconditionally. |
| Grappled | A | Automate (CantWalk) + Assist | better | A "Grappler / Other" confirm on each attack, as the model specifies. |
| Incapacitated | A | Automate (CantSpeak, ends Concentration, Initiative Disadv) + reminders | better | `policy: per-source` is the correct fix for a real model gap. Under `unique`, a second `0 "Incapacitated" ^AddDependent` (Stunned + Unconscious) is a no-op, and ending the first source removes the shared row. The fix matches the original's intent ("instances from independent sources coexist"). Costs: duplicate rows, `turn.start` alerts and `cast.before` confirms. The `cast.before` contract `_ _ … ^Confirm 0 = [ ^Prevent ] ?` is correct. |
| Invisible | A | Automate | same | Attack and Initiative Advantage. |
| Paralyzed | A | Automate + Assist (auto-fail) | better | It follows the guide pattern exactly. The original only alerted, while this one can `0 ^EndRoll`. |
| Petrified | A | Automate + Assist | better | `damage.before: _ _ 0 ^Resist 0` is the right contract (the guide's own example is wrong; see Patterns). The Poisoned immunity confirm uses `effect.before: _ "Poisoned" =`. |
| Poisoned | A | Automate | same | — |
| Prone | A | Automate + Assist (Use = stand) | better | `onuse` refuses at Speed 0 and reports `Speed 2 /`. `turn.start` reminder (as the model lists). |
| Restrained | A | Automate | same | It's the guide pattern verbatim. |
| Stunned | A | Automate + Assist | better | Correctly has no Speed 0 clause (2024 text). |
| Unconscious | A | Automate + Assist | better | It adds Prone with `^AddEffect` so it outlives the condition, which is correct. Minor: `heal.after: HP = [ ^RemoveSelf ] ?` duplicates engine behavior. Model "Healing" stage 3 already removes Unconscious when you're healed from 0. It's harmless (the instance is gone before `heal.after`), but the guide never says the engine does this. |
| Bless | A | Automate | better | It fixes a guide bug. Under `per-source`, the guide's pattern adds 1d4 per caster, but PHB "Combining Effects" says same-name effects don't stack. The `"Bless" ^Applied [] ?` … `"Bless" ^SetApplied` gate gives one d4 per roll. It also adds `"DeathSave"`, which the model lists as a Bless rider. |
| Blindsight | A | Track | better | It uses range variants (`"10 ft"`…), which matches the model ("the variant carries the range"). The guide gives no convention, so granting cards elsewhere must use the same strings. |
| Concentration | B | Automate | mixed | The DC computation (`2 / 10 [max] . [clamp 30] .`) is correct and adds the 30 cap that the original lacked. The `^SaveRoll` info text uses `^Variant` and `%s`. `policy: replace`. **Missing: removal at a long rest.** The model says "Concentration … removed at a long rest" (execution rule 3 also relies on it), and the original had `onlongrest: "Concentration" ^RemoveEffect`. The fix is one line, `longrest.end: ^RemoveSelf`. The guide never mentions it. |
| Darkvision | B | Track | better | `variants: {"60 ft" "120 ft"}` lacks **"150 ft"**, which is the 2024 *Darkvision* spell's range and the model's own example ("Darkvision (150 ft)"). |
| Dodging | A | Automate | better | It checks `"Incapacitated" ^HasEffect Speed 1 <` at roll time, so it loses the benefit only while those conditions apply. Removed on `turn.start` and `combat.end`. |
| Fire Resistance | A | Automate | same | `_ _ "Fire" ^Resist 0`. |
| Greater Comprehension | A | Track | same | It's correct not to set `Lang*` (those mean full knowledge of a language). |
| Half Cover | A | Automate (ACBonus +2, DEX save +2) | better (orig. empty) | The model wants one `Cover` card with variants and `policy: replace`, but the blank gave two named cards. The author's workaround (`"Three-Quarters Cover" ^RemoveEffect` in `onadd`, latest wins) is the best available. Uses a flat `0 0 2 0 ^AddDice` and a `combat.end` confirm. |
| Hidden | B | Automate (Adv, ends on attack) + Assist | worse | `cast.after: _ _ "Hidden: a spell with a Verbal component reveals you." "Revealed" "Still hidden" ^Confirm …` asks on **every** cast, even non-Verbal ones. The original tested `^SpellFlags 1 &` and only reminded on V spells. The new `"flags" ^SpellInfo` encoding is undocumented (a guide gap). There's no `combat.end` cleanup, which the model lists for Hidden. |
| Resistance | A | Automate | better (orig. empty) | `_ _ ^Variant ^Resist 0`, with a variants list of all 13 damage types. |
| Spell | A | Track | same | `policy: many` is a reasonable unstated decision: two Arcane Locks get two rows. |
| Three-Quarters Cover | A | Automate | better (orig. empty) | It mirrors Half Cover. |
| Tremorsense | A | Track | better | Range variants. |
| Truesight | A | Assist (offer: auto-success) + Track | better | It uses a `roll.actions` offer `{ "Truesight: illusion" [ 1 ^EndRoll ] … }` on every save. The model says this should be a card-local *confirm* that passes the roll. The guide allows "your own ^Confirm, or an offer button", and the author argues the offer is less noisy, so this is acceptable. Range variants. |
| Acolyte | B | Automate (bump, profs, feat) + Assist (equipment row) | better | All data is correct. Shared background issue (S1): the equipment row isn't idempotent. |
| Artisan | B | same | better | S1 and S2 (`tool: choice 1 {"Alchemist's Supplies" …} "*Prof"` relies on the engine stripping spaces and apostrophes; undefined). The Equipment A row correctly refuses when the tool slot is empty. |
| Charlatan | B | same | better | S1 only. |
| Criminal | B | same | better | S1 only. |
| Entertainer | B | same | better | S1, S2. |
| Farmer | B | same | better | S1 only. |
| Guard | B | same | better | S1, S2. Wrong item names: `"Bolts" 20 ^AddItem` (no such item; ammunition isn't tracked per guide §1), and gaming-set options `"Dice Set"` / `"Playing Cards Set"` (res items are `Dice` and `Playing Cards`). This breaks both `^AddItem` and the derived `*Prof` stat. `"Three-Dragon Ante Set"` also contains a hyphen, which can't appear in a stat name. |
| Guide | B | same | better | S1, plus `"Arrows" 20 ^AddItem` (no such item). |
| Hermit | B | same | better | S1 only. Book subject lost (noted). |
| Merchant | B | same | better | S1 only. |
| Noble | B | same | better | S1, S2, plus the same `"Dice Set"` / `"Playing Cards Set"` names as Guard. |
| Sage | B | same | better | S1 only. |
| Sailor | B | same | better | S1 only. |
| Scribe | B | same | better | S1 only. |
| Soldier | B | same | better | S1, S2, `"Arrows" 20`, and the gaming-set names. |
| Wayfarer | B | same | better | S1, and the gaming-set names in the nested `^Menu`. The nested-menu cancel path (`: 0 < [ _ _ 0 ] ?`) is correct. |
| Boon of Combat Prowess | B | Automate (ASI) + Assist (Peerless Aim offer) | better (orig. stub) | **ASI leak (S3):** the setup action `: "asi" ^SetState : ^GetStat 1 + \ ^SetStat 1` never reverts the previous pick, so re-running the row stacks another +1 and orphans the old one. The `onedit` path does revert correctly. Peerless Aim is right: an offer gated on a rolled attack d20, `1 "used" ^SetState 1 ^EndRoll`, with `used` cleared on `turn.start`, `combat.start` and `combat.end`. |
| Boon of Dimensional Travel | C | Track (reminder) | better (orig. stub) | `turn.rows: { { "Blink Steps" { "Teleport 30 ft after Attack or Magic action" } } }` misuses the hook. The second element must list Action-list entries (`"Attack" "Dash" …`). This creates a phantom "extra action" row whose [A] opens an empty, filtered Action list. The author flagged it as a misuse. A `turn.start` reminder (or just the feature row as Track) would be correct. Also has S3. |
| Boon of Energy Resistance | B | Automate (resistances) + Assist (redirection) | better (orig. stub) | `damage.before` (two `^Resist` reads with an early exit) and the `damage.after` membership quote both trace correctly. The redirection confirm then rolls `2 12 0 "DamageType" ^Context ^DamageRoll`. Issues: S3. `types: choice 2 {…}` has **no pattern**, and the guide's syntax doesn't say the pattern is optional (a guide gap). The chosen types don't show as Resistance rows. That's acceptable because the feature row tracks them. "Change after a Long Rest" is left to Edit at any time, which is acceptable. |

**Shared background issues**
- **S1:** The starting-equipment `setup` row adds items and Gold every time it runs:
  `: 1 = [ _ Gold 50 + "Gold" ^SetStat 2 "gear" ^SetState 1 ] ?` / `… Gold 8 + …`. The
  model lets checklist rows be re-picked ("re-picking replaces the subtree in place"),
  so a re-pick duplicates the gear and Gold. The action needs a guard such as
  `"gear" ^State [ "Starting equipment already taken" ^Alert 1 ] ?`. Otherwise the
  backgrounds are data-perfect and far better than the originals. The originals had no
  tool proficiencies, no tool choice, no option B, `category: Backgrounds` (the new
  guide says `Background`), and generic `"Artisan's Tools"` / `"Gaming Set"` items
  that don't exist.
- **S2:** Tool choice slots use display names ("Smith's Tools", "Three-Dragon Ante
  Set") with `"*Prof"`. That only works if the engine strips spaces, apostrophes
  *and hyphens*, and the guide doesn't say whether it does.
- **S3:** The epic-boon "+1 to one score" `setup` row doesn't revert the prior pick (see
  Combat Prowess).

## Grade counts

| Grade | Count | Cards |
|---|---|---|
| A | 25 | 14 conditions (all except Exhaustion); Bless, Blindsight, Dodging, Fire Resistance, Greater Comprehension, Half Cover, Resistance, Spell, Three-Quarters Cover, Tremorsense, Truesight |
| B | 22 | Exhaustion, Concentration, Darkvision, Hidden; all 16 backgrounds; Combat Prowess, Energy Resistance |
| C | 1 | Boon of Dimensional Travel |
| F | 0 | — |

Eleven of the 16 background B grades come only from the shared S1 issue (Acolyte,
Charlatan, Criminal, Farmer, Hermit, Merchant, Sage, Sailor, Scribe) or from S1 and S2
(Artisan, Entertainer). Their data and code are otherwise correct. The other five also
use wrong item names: Guard, Guide, Noble, Soldier and Wayfarer.

## Patterns

### Traced to the GUIDE (unclear, wrong or missing)

1. **The `damage.before` examples break their own contract.** The contract is
   `amount type -- delta`, but `damage.before: "Fire" ^Resist 0` and
   `_ ^Variant ^Resist 0` (§8.4, and `^Variant ^Resist 0` in the model) leave 3 or 2
   values. The stack effect and matching semantics of `^Resist` are never stated. The
   author consistently wrote `_ _ <type> ^Resist 0` (5 cards). This is the most
   important doc fix, because every resistance card hits it.
2. **The guide's Bless pattern double-counts.** `policy: per-source` plus an
   unconditional `^AddDice` gives two casters 2d4, which breaks the same-name
   no-stacking rule. The pattern also omits death saves. The author fixed both.
3. **Engine-owned behavior isn't pinned down**, so authors either duplicate it or
   miss it:
   - Exhaustion's long-rest decrement: the guide says the engine does it, but the
     level is card state. The result is a double-decrement risk.
   - Unconscious ending on heal: the engine does it, and the card duplicates it.
   - Concentration ending on a long rest: the model says it should, the guide is
     silent, and the card misses it (a regression vs the original).
   - The policy of engine-installed cards (Concentration, Spell).

   The guide should name the card or state behind each "the engine already does X".
4. **Fixed proficiencies are contradictory and underspecified.**
   - §4 says "clear it on removal only if your card set it", but §12 says "set in
     onadd, clear in onremove". Following §4 cost 6 lines of bitmask per background.
   - The tool `*Prof` name derivation from display names isn't defined. Apostrophes,
     spaces and the hyphen in "Three-Dragon Ante" are all unaddressed.
   - The `choice` slot syntax doesn't say whether the pattern is optional.
5. **There's no item catalog and no starting-equipment pattern.**
   - The author had to guess names, and 4 are wrong: `Dice Set`, `Playing Cards Set`,
     `Arrows`, `Bolts`.
   - The guide restricts `contains` to items, while the model says origin cards' gold
     moves into `contains`. The A/B `setup` row was invented, and it's non-idempotent
     on re-pick (S1).
6. **Small undocumented details:**
   - The `^SpellInfo "flags"` encoding. Because of it, Hidden confirms on every cast.
   - That a `num 0` `^AddDice` group is a flat modifier. The model says so; the guide
     doesn't.
   - A convention for sense-range variants. Darkvision missed 150 ft.
   - The parser's attributes/description boundary. Background text lines like
     "Feat: Magic Initiate (Cleric)" look like attributes.
   - The `roll.actions` offer-action contract.
   - Whether plain state needs a `viewdef` to be visible. Exhaustion lost its level
     display; the guide's "most cards need no viewdef" misleads for ranked state.

### Traced to the MODEL (missing capability)

7. **Multi-source dependents.** Under the default `unique`, the guide's own
   `0 "Incapacitated" ^AddDependent` pattern breaks when two conditions impose
   Incapacitated. `per-source` works but duplicates rows and prompts.
   Reference-counted dependents, or an explicit convention, are needed.
8. **No single "+1 to one ability, max N" slot type.** It forced a hand-rolled
   12-line setup row plus `onedit` on every boon, and that's where the S3 leak came
   from. Proficiency flags that are plain 0/1 rather than counters cause the
   proficiency boilerplate and cross-source clobbering (pattern 4).
9. **Missing events and information:**
   - Incoming attacks: "attack rolls against you…" stays prose on 9 cards. That's by
     design, but it's the most common prose clause.
   - "After you take the Attack/Magic action": this led to the `turn.rows` misuse.
   - No cancel or "didn't happen" verdict for rolls (Incapacitated can't gate
     attacks).
   - No unequip/drop verb (Unconscious).
   - No `turn` pool reset (Peerless Aim).
   - No list `^Contains` (Energy Resistance's 10-token membership quote).
10. **Content vs model mismatch.** The model specifies one `Cover` card with
    Half/Three-Quarters variants, but the card set still has two cards, so
    `policy: replace` can't make them exclusive. The cross-`^RemoveEffect`
    workaround is fine.

### Traced to the AUTHOR

11. **Re-run safety of `setup` rows** (S1, S3). The author reverted properly in
    `onedit` but not in `setup`, and gave the equipment row no "already taken"
    guard.
12. **A hook used against its contract.** Dimensional Travel's `turn.rows` puts free
    text where Action-list entry names belong. The author knew this and flagged it,
    but should have used a `turn.start` reminder or stayed at feature-row Track.
13. **Small data misses:** Darkvision's 150 ft variant, Concentration's long-rest
    removal, and Exhaustion's level display.

## Top 5 patterns

1. The guide's `damage.before` / `^Resist` examples violate the stated contract. The
   author worked around it consistently, but the guide must be fixed.
2. Behavior the engine already owns isn't pinned to concrete cards or state:
   Exhaustion's long-rest decrement, Unconscious ending on heal, and Concentration
   ending on a long rest. This produces duplicates (double-decrement risk) and
   omissions (a Concentration regression).
3. Non-idempotent `setup` rows (background equipment, the boon "+1" rows) re-apply
   on re-pick. The causes are a missing guide pattern, a missing model slot type,
   and the author not guarding the rows.
4. Proficiency and naming conventions are underspecified: the §4 vs §12
   contradiction, how tool `*Prof` names are derived, the missing item catalog (4
   wrong item names), and sense-range variants.
5. Model gaps that force workarounds:
   - multi-source dependent conditions (Incapacitated `per-source`);
   - no single +1 ASI slot;
   - no "after the Attack/Magic action" event (the `turn.rows` misuse);
   - no incoming-attack hook;
   - the guide's Bless pattern double-counts.

# Batch 04 evaluation

Scope: the 48 files in `batches/batch-04.txt`. That is 14 feature cards (13 Wizard plus
Heroic Inspiration) and 34 Adventuring Gear items. The author also added two companion
effects, `=E The Third Eye` and `=E Anchored`, for 50 cards in total.

Method:
- I traced the stack contract of every code attribute on every guard path. None is broken.
- I checked every price, DC, die, subclass level and 2024 metadata against the PHB.
- Every item name used in `contains:` and `^AddItem` exists as a card in `res/`.
- Every blank card's rules text is preserved verbatim.

The originals (`res/`) are almost all stubs for the items (no price, no code). The Wizard
features use removed verbs (`^RollResults`, `^Reroll`, `^FreeCast`, `castoffers`, `preroll`,
`onlongrest`). So most cards improve on their originals.

## Per-card table

| Card | Grade | Tier reached | vs original | Issues |
|---|---|---|---|---|
| Overchannel | B | Automate (maximize dice) + Assist (backlash roll applied to you) | better (orig prose) | The dice loop `0 ( [ ) : ^DieCount < 0 = [ _ ] ? : : ^DieSize ^SetDie 1 + ( $ ] .` is correct, and so are the backlash count and the use counter: `uses*CastLevel` d12 from the 2nd use, `"Necrotic" 2 ^Damage`. Flag 2 is correct per the model ("skips Resistance and Immunity"), though the guide doesn't say so. Problems: (1) the `"Overchannel" ^Applied` mark is per roll, so a spell with several damage rolls (Scorching Ray) counts each click as a new use and inflicts backlash on the 2nd ray; (2) the offer isn't gated on unrolled dice, so the player can roll first and then decide, while RAW decides at cast; (3) the author says "nothing says whether a slot was spent", but `cast.after` receives `spell slotLevel`, which could be stashed in state to exclude free casts (author miss). |
| Portent | A | Automate (replace the d20, both under Adv/Disadv) + Assist (Use for others' rolls) | better (orig used removed `^RollResults`/`^Reroll`) | This matches the model's worked example exactly: gated on an unrolled test d20, one button with a menu, both d20s set, then `^RollDice`. The full action trace is clean (`( 0 \ ^SetState )` keeps the value while clearing the slot). Minor: there are no dice until the first Long Rest after the grant (the orig rolled in `onadd`); `onedit` cancelling roll 1 also skips roll 2; once-per-turn stays prose (justified). |
| Potent Cantrip | A | Assist (reminders) | better (orig prose) | Gates are correct: cantrip via `"level" ^SpellInfo 0 =`; attack roll vs a damage roll with no `Attack` (save cantrip). This is the highest tier the model allows, since there's no attack-verdict hook and no "half" verb. It's a modal `^Alert` on every cantrip attack, so it's noisy (model gap). |
| Ritual Adept | B | Automate (cast method) | same | The contract is clean. But (1) the model's "Other spell flows" already gives an engine ritual offer "for ritual spells in the book, prepared or not", so this card adds a second, differently labelled offer; (2) the built-in "casting an unprepared spell" gate will still confirm on this path; (3) the `"flags" ^SpellInfo 16 &` bitmask is invented (flagged). (1) and (2) come from the guide saying only "rituals: the standard cast offers". |
| Scholar | A | Automate (choice → `*Exp`) | better (orig ~20 lines hand-rolled) | `choice 1 {…} "*Exp"` is exactly right. "In which you have proficiency" isn't enforceable (noted). |
| Sculpt Spells | B | Assist (reminder with count) | same | Level 6 and `CastLevel 1 +` are correct. The reminder fires on the damage roll, so it comes after Fireball's DC alert. It misses save-only Evocations (Gust of Wind) and fires on Magic Missile (no save). `cast.after` gated on Evocation (as the orig did) is the more timely place. The documented trade-off is reasonable. |
| Signature Spells | A | Automate (always prepared + free level-3 cast per short rest) | better | Two `pool [1] short` slots. The `cast.methods` action `[ _ "u1" ^Spend 0 = [ 0 1 - ] ? 3 ]` returns -1 or 3 as required. `spells.prepared` handles unset picks. `^PickSpell` with a predicate quote is an assumed signature (flagged; the guide gives none). `onedit` duplicates `setup` (guide-induced), and its re-pick of s1 doesn't exclude s2. |
| Spell Mastery | A | Automate (always prepared + at-will cast at the spell's level; long-rest swap row) | better (adds the swap) | The `cast.methods` OR-gate trace is clean. The swap row is re-armed in `longrest.start`, a sensible pattern the guide doesn't document. The "casting time of an action" filter is impossible (no `time` field in `^SpellInfo`; model gap). `pinned: 1` is questionable (not "used outright"). |
| Spell Resistance | A | Automate (Adv via `SaveSource`) + Assist (confirm → `^Resist`) | better | `roll.before` uses the shared question as the model intends. `damage.before: \ _ … ^Confirm [ ^Resist 0 ] ? _ 0` leaves exactly one delta on both paths. Confirming on every damage instance is noisy, but incoming damage has no source (model gap, same as orig). |
| Spellcasting | C | Automate (learn rows, cantrip swap, copy with `^Pay`) | same (more coverage, much worse structure) | Every contract traces clean, and the copy costs (50/10 GP per level) are right. Significant model error in `levelup.rows`: the picks live in plain state `lu1/lu2/luc`, and `levelup.before` zeroes them each level. Reopening an older level's checklist (model: "[A] on a level header reopens that level's checklist") then shows those rows unchecked, and re-picking runs `{ "lu1" ^State } ^ForgetSpells`, which forgets the most recent level's spell instead. The learned spells' Source is Spellcasting rather than the Level, so lowering a level won't remove them either (guide and model disagree here). Also: 9 copy-pasted rows (no `^ChooseSpells` in the guide); no prepare row at creation or level-up (the orig had one); the cantrip swap allows any known cantrip, not only "from this feature", and leaves `c1..c3` stale. |
| The Third Eye (F) | A | Automate (pool, bonus-action offer, adds benefit row) | same | `pool [1] short` is correct. The menu is cancel-safe, and the pool is spent only after a pick. Use and `bonusaction.list` duplicate the same code (no way to call own `onuse`). |
| The Third Eye (E, added) | B | Track (Darkvision, Comprehension) + Automate (free See Invisibility) | n/a (orig reused shared effects) | Ending at `shortrest.start`/`longrest.start` is exactly "until you start a rest". But it invents a variant row where `res/` already has `Darkvision` and `Greater Comprehension` effects, and the model lists both (Senses / reminder rows). The guide gives no effect catalogue, so this traces to the guide. See Invisibility gets three paths (`cast.methods`, `onuse`, `action.list` with `^CastAt`), so it duplicates the spell's own Magic-action entry when the spell is known. |
| Wizard Subclass | A | Automate (sets `Subclass`, set-with-restore) | same | Setup row plus `onadd` stash and `onremove` restore are correct. The value of `Subclass` (a name hash) is assumed (guide doesn't define it). `onedit` duplicates setup. |
| Wizard | A | Automate (HitDieType, save/weapon profs, skill choice, equipment A/B) | better (orig had no option B and cleared flags it may not own) | The `abilities` 8/12/13/15/14/10 array is correct. The remember-slot pattern (`pint/pwis/psimple`) follows the guide's "clear only if you set it". The setup row handles A or B and refuses re-runs. The model expects starting gear as `contains:` (and defers option B), but the class-card contract is absent from the guide. Starting the description with `Key: value` lines is a parse risk (flagged; same in orig). |
| Heroic Inspiration | A | Automate (offer: pick die → `^UnrollDie` → `^RollDice`, spend) | better (orig used removed verbs) | Matches the model's worked example. `level: 1`, no class → universal. Use = gain (alerts if already held). There's no Use path to spend it outside a roll, so the player edits the stat. |
| Ammunition | A | Track | better (price) | Generic card, so 1 GP for the common bundle (sling bullets are 4 CP; noted). There's no item-variant mechanism (guide/model gap). |
| Arcane Focus | A | Track | better | `holdable`; 5 GP (cheapest variant; Orb is 20). Component substitution is engine-side. |
| Ball Bearings | A | Assist (Use alerts DC 10 DEX / Prone) | better | `… ^Alert 0`, not consumed. |
| Bedroll | A | Assist (confirm → `1 ^EndRoll` auto-succeed) | better | The model lists Bedroll as a card-local confirm. "In a bedroll" = `wearable` + `equipped` scope is a stretch but documented. CON save gate. |
| Bell | A | Track | better (price) | — |
| Blanket | A | Assist (confirm → Advantage) | better | 5 SP → 1 GP (guide's rounding). |
| Block and Tackle | A | Track | better (price) | — |
| Book | A | Assist (offer +5, once per roll) | better | The four-skill OR gate traces clean. `0 0 5 0 ^AddDice` is legal per the model ("num 0 is a flat modifier") but undocumented in the guide (flagged). |
| Bullseye Lantern | A | Track | better | No light model; there's no verb to consume Oil. |
| Burglar's Pack | A | Track (bundle) | same | Contents and 16 GP are correct. Flat `contains`, while the orig nested the gear inside the Backpack. The guide documents only the flat form. |
| Caltrops | A | Assist (alert DC 15) | better | — |
| Candle | A | Assist (Use consumes one) | better | 1 CP → 1 GP is a 100× error caused by the guide's rule. |
| Chain | A | Assist (DC 13 Athletics roll, then escape/burst DCs) | better | `1 = [ … ^Alert 0 ] ? 0` covers pass, fail and dismiss. |
| Climber's Kit | A | Track (adds Anchored row) | better | `0 "Anchored" ^AddDependent 0`; the row goes with the kit. |
| Anchored (E, added) | A | Track + bonus-action undo | n/a | `bonusaction.list` and Use both `^RemoveSelf`. |
| Component Pouch | A | Track | better | — |
| Costume | A | Assist (confirm on Deception/Performance → Advantage, while equipped) | better | A reasonable reading of "mandatory but situational". |
| Crowbar | B | Assist (offer: Advantage) | better | The action rolls the added d20 if the first is already rolled, so the player can see a bad roll and then claim leverage. That turns a pre-roll condition into a Lucky-style reroll. Batch 05's Pole/Magnifying Glass gate on an unrolled d20. It also doesn't check whether Advantage is already set. |
| Diplomat's Pack | A | Track | same | 39 GP; contents correct; flat (orig nested in Chest). |
| Druidic Focus | A | Track | better | Other class's rule stays prose; 1 GP (cheapest). |
| Dungeoneer's Pack | A | Track | same | 12 GP; correct. |
| Entertainer's Pack | A | Track | same | 40 GP; correct. |
| Explorer's Pack | A | Track | same | 10 GP; correct. |
| Fine Clothes | A | Track | better | `wearable`, 15 GP. |
| Grappling Hook | A | Assist (DC 13 Acrobatics roll) | better | — |
| Healer's Kit | A | Assist (pool of 10, consumed at 0) | better | `"uses" ^Spend 0 = [ 0 ] ? … "uses" ^Remaining 0 = [ 1 ] ? 0` is correct. Non-stackable because stackable items can't have state (guide rule, sensible). |
| Holy Symbol | A | Track | better | — |
| Hooded Lantern | A | Track | better | The hood toggle isn't tracked (light only). |
| Hunting Trap | A | Assist (menu: alert / 1d4 Piercing roll / DC 13 Athletics) | better | All three branches leave exactly one `consumed`. |
| Ink Pen | A | Track | better | 2 CP → 1 GP (guide). |
| Ink | A | Track | better | — |
| Iron Spikes | A | Assist (pool of 10) | better | Same pattern as Healer's Kit. |
| Ladder | A | Track | better | 1 SP → 1 GP (guide). |
| Lamp | A | Track | better | 5 SP → 1 GP (guide). |
| Lock | A | Track | better | — |

## Grade counts

| Grade | Count | Cards |
|---|---|---|
| A | 44 | 10 features, 34 items (incl. Anchored) |
| B | 5 | Overchannel, Ritual Adept, Sculpt Spells, The Third Eye (E), Crowbar |
| C | 1 | Spellcasting |
| F | 0 | — |

Total 50. No stack-contract errors anywhere. Every author assumption that touched an
undocumented verb was flagged in a comment or the notes.

## Patterns

**1. Undocumented verb signatures force guesses (GUIDE).**
- `^PickSpell`'s filter and its cancel value: Signature Spells, Spell Mastery and
  Spellcasting check both `0` and `-1`.
- The `^SpellInfo` encodings: Ritual Adept invents the `"flags"` bitmask
  `V=1 S=2 M=4 C=8 R=16 E=32`, and Sculpt Spells assumes `"school"` returns a name hash.
- `^Format`'s argument order with two `%d` (Portent).
- `^Damage` flag semantics: the model says flag 2 skips Resistance *and* Immunity, but
  the guide says only "ignores resistance".
- The flat modifier as a 0-dice group (Book): the model documents it, the guide doesn't.

The author handled all of these well, by flagging them, but every one is a single
missing line in the guide.

**2. Engine vs card responsibility is unclear (GUIDE).**
- **Ritual Adept** duplicates the model's built-in ritual offer ("prepared or not") and
  trips the built-in unprepared-spell gate.
- **Spellcasting** guesses what the engine does: prepare UI, prepared counts, slots.
- **Wizard** has no class-card contract. The model wants starting gear as `contains:`
  and defers option B. The guide says nothing about HitDieType, save profs or `Class`.

The guide's single line "rituals: the standard cast offers" hides the fact that Ritual
Adept's rule *is* the engine's ritual offer.

**3. Per-level memory and the Source of learned spells: guide and model disagree (GUIDE).**
- The guide says `^LearnSpell` stamps Source = Self.
- The model says spells learned at a level have the **Level** as Source, and
  `levelup.rows` memory is "per level for free".
- The guide never explains how a recurring row remembers per-level picks. The author
  used plain state reset in `levelup.before`, and that corrupts re-edits of older levels
  (the only C).

Related gaps:
- The guide omits `^ChooseSpells` (a multi-pick verb the model lists), so Spellcasting
  has 9 copy-pasted rows.
- The guide's "plain state must stay correctable → add `onedit`" contradicts the model's
  "the level header reopens the checklist". So Signature Spells, Spell Mastery and Wizard
  Subclass duplicate their setup code in `onedit`.

**4. No catalogue of reusable effects (GUIDE).**
- The Third Eye invents a variant effect for Darkvision and Greater Comprehension, while
  `res/Effects/Other/darkvision.txt` and `greater-comprehension.txt` exist. The model
  names them (Senses with a range variant; reminder rows).
- The same gap will recur for any feature or item that grants a sense, a resistance or a
  condition.

**5. Real model gaps cap tiers or cause noise (MODEL).**
- There's no attack-verdict hook and no "halve" verb, so Potent Cantrip can only remind.
- Incoming damage has no source key, so Spell Resistance confirms on every hit.
- `^SpellInfo` has no casting time, save ability or class list (Spell Mastery's filter,
  Sculpt Spells and Overchannel gating).
- There's no once-per-*cast* mark, so Overchannel's multi-roll spells double-count.
- There's no non-modal reminder, so Potent Cantrip, Spell Resistance, Costume and Sculpt
  Spells all use modal alerts or confirms on many rolls.
- There's no consume-another-item verb (lanterns and Oil).
- There are no item variants (generic Ammunition and the focus cards carry the lowest
  price).

**6. Price rounding loses cheap items (GUIDE).** "Round down, minimum 1 GP" makes the
Candle 100× too expensive, the Ink Pen 50×, the Ladder 10×, and the Lamp and Blanket 2×.
The author applied the rule correctly. Store prices in CP or SP.

**7. Offers not gated on dice state (AUTHOR).** The guide says to gate each offer on the
dice it touches. Crowbar (Advantage after the d20 is seen) and Overchannel (maximize
after seeing the roll) both skip that gate. Portent and Heroic Inspiration gate correctly,
so the author knew the rule but didn't apply it to Advantage or maximize offers.

**8. Missed available information (AUTHOR, minor).** Overchannel could tell slot casts
from free casts with `cast.after`'s `slotLevel`. Sculpt Spells would be more timely on
`cast.after` than on the damage roll.

**What went right:**
- Every contract is clean on every path.
- Deltas are reversed everywhere, and flags are cleared only when owned.
- Choices are never in `onadd`.
- Pools are used for uses, including `never` pools for consumable bundles.
- Mandatory → `roll.before`, optional → offer, and the "mandatory but situational" →
  card-local `^Confirm` choices match the model's own lists (Blanket, Bedroll, Crowbar).
- Shared questions are used where they exist (`SaveSource`).

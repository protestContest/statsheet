# Card Authoring Test: Report

> A record of the 2026-10-05 test. The guide and the model have since been revised to
> address the bugs and gaps below; `support/model.md` is current.

2026-10-05. Fifteen agents authored every card in `res/` from only the new authoring guide
(`support/card authoring.md`) and each card's title and rules text
(`authoring-test/blank/`). Fifteen more agents graded each authored card
(`authoring-test/authored/`) against its rules text, the guide, the model and the
original `res/` card. Per-batch authoring notes are in `notes/`, evaluations in `eval/`.

## Results

| Grade | Cards | Share |
|---|---|---|
| **A** (correct and complete) | 785 | 86% |
| **B** (minor issues) | 119 | 13% |
| **C** (significant error) | 12 | 1.3% |
| **F** (broken) | 1 | 0.1% |
| **Total** | 917 | 763 from the blanks + 154 companions the authors added |

- **Against the originals:** nearly every card is better; fewer than 15 are worse. About
  140 originals were "Unimplemented" stubs, and the authors fixed around 100
  metadata errors in `res/` (missing M components and material costs, wrong ranges,
  durations, concentration flags, schools).
- **Stack contracts:** evaluators traced every code path and found **one** real stack
  bug in 917 cards (Halfling Luck's reroll loop).
- **Tiers:** items and simple spells reached Automate or Assist almost everywhere.
  Most B grades are a missing row, a noisy prompt where the model lacks a fact, or a
  metadata slip.

The C and F cards:

| Card | Problem | Cause |
|---|---|---|
| 4 Savants (Abjuration, Divination, Evocation, Illusion) | the recurring free spell is never offered: `levelup.after` updates the gate before the rows are collected | guide never states level-up hook order |
| Feat (Wizard) | hard-coded feat list with 6 names that don't exist | guide omits `^ChooseFeat` |
| Halfling | reroll loop leaves the die index on the stack | author; no loop idiom in the guide |
| Spellcasting | level-up picks in plain state, zeroed each level, so an old level's row forgets the wrong spell | model doc contradiction (Source of level-up picks) |
| Inspiring Leader | two `%d` arguments swapped | guide doesn't state `^Format` order |
| Arcane Vigor | dice cap off by one | author |
| Aid (effect) | added by hand → cast level 0 → max HP −5 | no cast-level fallback convention |
| Boon of Dimensional Travel | free text in `turn.rows` | author misuse; no "after an action" hook |
| Improvised Weapon | marked `martial` to suppress PB | no "no proficiency" weapon form |
| Darkvision (added effect) — **F** | duplicates the shared Darkvision card | guide lists no shared effect cards |

## Bugs in the guide (fix first)

1. **`damage.before` examples break their own contract.** `"Fire" ^Resist 0` and
   `_ ^Variant ^Resist 0` leave extra values under `amount type -- delta`. Every author
   noticed and wrote `_ _ "Fire" ^Resist 0`. Also state `^Resist`'s stack effect and
   that it marks only on a matching type.
2. **Other broken examples:** Fire Bolt's `onuse` leaves the level; Shield calls
   `^AddDependent` without a variant, invents an `ac:` attribute, and leaves a value
   before `^RemoveSelf`; the Mage Armor pattern is cut off with `…`; Lucky uses `#`
   mid-line as both op and comment.
3. **`#` is both the comment marker and the list-length op.** Define comments as
   full-line only.
4. **The Cloudkill pattern is wrong.** Recurring damage on other creatures' turns
   doesn't spend your Action; authors independently used the effect's Use instead.
5. **Unstated orders:** `^Format` fills `%d` in push order (first pushed = first `%d`,
   per `FormatArgs`); level-up runs `levelup.before` → Level +1 → sweep →
   `levelup.after` → checklist; resolve order of `onuse`, the E row and
   Concentration.

## Things the guide must document (the model already has them)

- Flat-modifier groups (`0 0 N type ^AddDice`), negative dice, and that Crit doubles
  rider dice.
- The attack record shape and the `attack.list` offer shape.
- `^PickSpell` (filter, cancel value), the stored-spell slot, `^Resolve`'s output,
  `^SpellInfo` encodings, `^ChooseFeat`, `^ChooseSpells`, `^SwapSpell`, `^PrepareSpell`.
- **A catalog of shared effect cards** (conditions, senses with range variants,
  Concentration, the generic Spell row, Resistance / Immunity / Vulnerability, Bless),
  and that authors may add companion cards.
- Item flags (`container`, shields and tools: `holdable` or `wearable`), what
  `armor:` maintains (`WearingArmor`, `WieldingShield`, Stealth, STR), and what the
  engine does with each weapon property.
- Naming: stat names strip spaces, apostrophes and hyphens; how skills and tools are
  named for `^CheckRoll`.
- **Where the description starts** (a blank line ends the attributes): many
  descriptions begin with "Ability:", "Feat:", "Contains:", "Black: Acid".
- Conventions:
  - expiry idioms: 1 round = `turn.start`; end of next turn = flag + `turn.end`;
    1 minute ≈ `combat.end`; 1 hour ≈ a rest;
  - "mandatory, but only the table knows if it applies": an offer for broad cases, a
    confirm for narrow ones;
  - a cast-level fallback for hand-added companions;
  - sub-GP prices and magic-item prices;
  - the full duration, range and time vocabularies.

## Bugs in the model doc

1. **AC floor:** `max(base + DEX, ACFloor) + ACBonus` stacks a Shield on Barkskin's
   floor (19). By the rules it should be `max(base + DEX + ACBonus, ACFloor)`.
2. **`^CaptureContext` captures too much.** A smite cast inside a weapon damage roll
   captures the attack fields; replayed later, its burn damage looks like a weapon hit
   to Divine Favor and Hex. Capture should stop at the cast frame.
3. **Source of level-up picks.** "Spells learned at a level belong to that Level"
   contradicts "`^LearnSpell` makes Self the owner". Fix: `levelup.rows` actions run
   with the Level as the Source; `setup` rows keep Self.
4. **Dependent conditions from two sources.** Paralyzed and Stunned both add
   Incapacitated; under `unique` the second add does nothing, and removing the first
   source takes Incapacitated away. Conditions need `per-source`, plus the earlier
   design's rule that only the oldest instance of a (name, variant) group reacts
   (which also fixes Bless counting twice under `per-source`).
5. **Ally buffs cast on someone else leave no row,** against "at least Track". The E
   row (or a generic Spell row) should be added either way.
6. **Repeat casts of a spell with the generic row collapse** (Arcane Lock, Continual
   Flame, Magic Mouth). The generic row needs `policy: many`.

## Model gaps, by how many cards hit them

| # | Gap | Cards | Proposal |
|---|---|---|---|
| 1 | **Passing data from a spell to the effect it adds** (a cast-time choice, a rolled number, which weapon, a form's HP) | most spell batches; dozens of cards | parameters on `^AddDependent` readable in `onadd`, or `^AddDependent` returning the instance |
| 2 | **"+1 to one ability, max 20/30"** | ~60 feats | a choice shape like `bump`: `choice inc {…} [max]` |
| 3 | **Effects that fire on other creatures' turns** | ~25 | the effect's Use with a custom label (`uselabel:`) |
| 4 | **"You are attacked / hit"** | ~15 (Shield, Blur, Mirror Image, Blade Ward, Armor of Agathys, Fire Shield, Illusory Self, Parry) | an `attacked` hook, or a shared damage question "from an attack hit?" |
| 5 | **Ending a spell from code** | ~10 | `^EndSpell` (ends the Concentration or the spell's row) |
| 6 | **Once-per-turn limits** | ~10 | a `turn` pool reset |
| 7 | **The source of incoming damage** (spell, attack, falling) | ~8 | a shared damage question |
| 8 | **"Is the target your marked/outlined creature?"** | ~6 (Hex, Hunter's Mark, Faerie Fire, smites' creature types) | a shared attack question |
| 9 | **Reading weapon properties and armor category** | ~12 feats | readers on the attack's weapon and the worn armor |
| 10 | **Consuming an item from an offer; items in the action lists** | ~8 | `^Consume`, and `time:` on items |
| 11 | **Rolls made by other creatures** (summons) using your numbers but not your riders | ~10 | an "actor = other" roll mode |
| 12 | **Multi-type damage in one roll** | 4 | groups already carry a type; a builder that takes several groups |
| 13 | **"Your score becomes 19" items** | 2 | ability-score floor stats, like `ACFloor` |
| 14 | **Spellcasting ability per spell** (Magic Initiate, species spells) | 8 | a per-cast ability override |
| 15 | **Worn and attuned items** | 6 | a combined `active` scope |
| 16 | Smaller: Fly/Climb speeds and senses as stats, `^SpellInfo` time and class list, a `CantCast` counter, list-contains, `^RemoveItem` | — | — |

## Problems in the test data itself

- Two cards named `=E Resistance` (already in BUGS.md).
- Guidance's companion text is the 2014 one-shot wording.
- Some rules texts aren't the 2024 PHB versions: Tavern Brawler, Boon of Fortitude,
  Boon of Recovery, Heavy Armor Master; Goliath omits Speed 35; some feat
  prerequisites lack ability minimums.
- Spell rules texts don't include the stat block; authors supplied it from memory and
  got it right almost everywhere (a handful of school, duration and range slips).

## Conclusion

The model held up. Authors with only the guide produced correct cards 86% of the
time, and better than the hand-written originals almost everywhere. Most errors trace
to the guide (broken examples, missing documentation of things the model already
has) and to a small set of model gaps, chiefly passing data into effects, ability
increases, other creatures' turns, and being attacked.

# Batch 01 authoring notes

48 cards: 15 conditions, 14 other effects, 16 backgrounds, 3 epic boons.

## Per-card issues

### Conditions

**Blinded / Deafened**: The shared `ReliesOn` question fits well. Problems:
- Initiative is a `Kind "Check"` too, so a naive gate asks "does this rely on sight?" on
  every Initiative roll. I added `"Skill" ^Context "Initiative" = [] ?`. The guide could
  say whether `ReliesOn` is asked for Initiative at all.
- It isn't clear what `"Both"` means: the check relies on both senses, or on either one?
  I treated "Both" as "requires sight" (and "requires hearing").
- "Attack rolls against you have Advantage" (and the same clause on Invisible, Paralyzed,
  Petrified, Prone, Restrained, Stunned, Unconscious, Dodging) can't be expressed. There's
  no "being attacked" event. It stays prose on 9 cards in this batch. If the app ever
  records incoming attacks, it would need a hook like `attacked.before`.

**Charmed**: Almost nothing can be automated. I added an `^Alert` on every attack roll
("you can't attack the charmer"). The damaging-spell half isn't reminded: a cast.before
alert on every cast would be noise, and there's no "this spell deals damage" or "this
spell targets a creature" info.

**Exhaustion**: the hardest card in the batch.
- *Who owns the long-rest decrement?* §8.8 says "Long rests already ... reduce Exhaustion",
  but the card holds the level in its own state, so the engine can't know about it unless
  there's an unstated convention (a slot name? the variant? the instance count?). I wrote
  `longrest.end` on the card so the Speed delta stays in step with the level, and flagged
  it in a comment. If the engine also decrements, the level drops twice. **The guide
  needs to say how Exhaustion's level is stored and who decrements it.**
- *Levels*: I used one instance (`unique`), a plain `level` slot, and `onrefresh` for
  "each time you receive it, +1". An alternative is `policy: many` with one instance per
  level (each subtracts 2 and 5 ft, so it composes on its own), but there's no verb to
  count instances for the death-at-6 check.
- *Flat negative modifier*: `0 0 <-2L> 0 ^AddDice`. It isn't documented whether a group
  with 0 dice and only a mod is legal. Half Cover and Three-Quarters Cover need the same
  thing (+2/+5 on DEX saves). A `mod ^AddMod` verb, or a sentence confirming that num 0 is
  fine, would help.
- *"D20 Test"* has no predicate. I enumerated Kind Check/Save/Attack/DeathSave. `^TestDice`
  might work in roll.before, but the guide only shows it in roll.actions.
- *Speed deltas while CantWalk > 0*: a delta is read-modify-write (`Speed 5 - "Speed"
  ^SetStat`). If Speed reads as 0 because of CantWalk, writing 0-5 probably corrupts the
  adjustment. **The guide needs to say what `X d + "X" ^SetStat` does when the formula is
  being overridden or clamped.** A `d "Speed" ^AddStat` delta verb would remove the
  read-modify-write hazard everywhere.
- Death at level 6: I used `^Confirm`, then `^Die`, so a mistaken add can be backed out.

**Frightened / Grappled**: line of sight, and "is the target the grappler?", become a
`^Confirm` on each relevant roll. That's correct, but it's a prompt on every attack or
check. A shared question (like `ReliesOn`) such as `"TargetIs"` would let several cards
share one prompt.

**Incapacitated**:
- *Policy conflict with dependents.* Paralyzed, Petrified, Stunned and Unconscious all
  follow the guide's pattern `0 "Incapacitated" ^AddDependent`. Under the default `unique`
  policy, the second source's add is a no-op, and when the first source ends it removes the
  only instance, even though the second source still applies. I set Incapacitated to
  `per-source`. The cost is duplicate rows, duplicate turn.start alerts and duplicate
  cast.before confirms. **The guide's dependent-condition pattern needs to address multiple
  sources.** The model probably wants reference-counted dependents: one row, removed when
  its last owner goes.
- "Can't take actions/Bonus Actions/Reactions" has no gate. The turn checklist can't
  disable rows, and there's no `action.before`. I used a turn.start alert plus a
  cast.before confirm/`^Prevent`. Attacks aren't gated: `^EndRoll` can only record a hit or
  miss, not "this didn't happen". A way to cancel a roll or attack (as opposed to verdict
  0) is missing.
- A Verbal spell while Incapacitated gets two confirms: the engine's CantSpeak gate and
  mine.
- "Concentration is broken": I used `^RemoveEffect` in onadd, with an alert. This could
  equally go in Concentration's `effect.after`. The guide doesn't say which card owns the
  interaction.

**Invisible**: "unless a creature can somehow see you" depends on the other creature. I
applied Advantage automatically (the common case). The guide doesn't say whether the player
can clear a flag in the roll dialog. "Everything is editable" suggests yes.

**Paralyzed / Petrified / Stunned / Unconscious**: the auto-fail pattern from the guide was
straightforward.

**Petrified**: "Resistance to all damage" became `0 ^Resist` (the guide says type 0 = any).
See the `damage.before` contract issue under General. I didn't remove an existing Poisoned
on add, because only immunity is granted.

**Prone**: standing up is an `onuse` that alerts the cost (half Speed) and removes the
condition, and refuses at Speed 0. This is a good fit. The movement cost itself can't be
tracked.

**Unconscious**:
- Prone must outlive Unconscious, so it's added with `^AddEffect` (a plain fact) instead of
  `^AddDependent`. That works, but only because I noticed the "you remain Prone" clause.
  The guide could show this contrast next to the Paralyzed pattern.
- "Drop whatever you're holding": there's no verb to unequip or drop an item, so it's an
  alert.
- Ending on healing: §8.4 says the engine handles "consequences (Unconscious, death
  saves)", but not whether regaining HP removes Unconscious. I added
  `heal.after: HP = [ ^RemoveSelf ] ?` (you were at 0 HP iff HP now equals the amount
  healed), so Sleep-type unconsciousness isn't ended by healing. This may duplicate engine
  behavior.

### Other effects

**Bless**: the guide's pattern uses `per-source` "for Bless cast on you by two casters".
Under the PHB's "Combining Spell Effects" rule, two Blesses don't stack, but per-source
plus the pattern's hook adds 2d4. I added a once-per-roll mark (`"Bless" ^Applied`) so you
still get one row per caster but only one 1d4. **The guide's Bless pattern double-counts.**
I also included death saves ("saving throws"); the pattern lists only Attack and Save.

**Concentration**: the DC is max(10, half the damage) capped at 30, using the guide's max
idiom. Points that were unclear:
- Is `taken` in `damage.after` 0 when Arcane Ward absorbs everything? I guarded on
  `taken < 1`.
- The engine installs Concentration and replaces it with a confirm. I set
  `policy: replace` to match, but the guide doesn't say whether engine-installed cards
  should declare policy.
- The SaveRoll info string uses `^Variant` with `%s` (the spell name hash). I assume this
  formats as the spell name.

**Darkvision / Blindsight / Tremorsense / Truesight**: Track only. I gave them range
`variants` ("60 ft"…) so the row shows the range. The guide doesn't say whether variants
may be arbitrary labels like this, and granting cards in other batches won't know these
variant strings. The guide should fix a convention for sense ranges.

**Truesight**: "automatically succeed on saves against illusions" needs to know what the
save is against. `SaveSource` only gives Spell/Magic/Nonmagical, not the school or
"illusion". I made it a one-button offer on every save (`1 ^EndRoll`). The rule is
mandatory, but the needed info is missing, so an offer was the least noisy option.

**Dodging**: clean. "Lose this benefit if Incapacitated or Speed 0" is checked at roll time
(`"Incapacitated" ^HasEffect`, `Speed 1 <`). I also remove it on `combat.end`.

**Fire Resistance / Resistance / Petrified / Energy Resistance**: see the `damage.before`
contract issue under General.

**Half Cover / Three-Quarters Cover**: the guide (§5) names Cover as the example for
`policy: replace` ("Cover (Half vs Three-Quarters)"), which implies one card "Cover" with
variants. This batch has two differently named cards, so `replace` (keyed by name) can't
make them exclusive. Each card's onadd removes the other (latest wins). Either rename these
to `=E Cover` with variants, or document the cross-removal pattern. The DEX-save bonus needs
the flat-modifier `^AddDice` (see Exhaustion). I added a `combat.end` confirm to clear
cover.

**Hidden**:
- Revealed by attacking: done in roll.before (Advantage is set, then `^RemoveSelf`).
  Removing Self mid-roll seems fine, but the guide doesn't say so.
- Revealed by a Verbal spell: `^SpellInfo "flags"` exists but its return format isn't
  documented (a string? a bitmask? how do you test V?), so I used a confirm in cast.after.
  Spell attacks resolve after cast.after, so if the player answers "Revealed", the spell
  attack loses Advantage. **Document the `"flags"` encoding.**
- "A sound louder than a whisper" has no event.

**Spell** (the generic row): I chose `policy: many`. With `unique`, a second cast of the same
lasting spell (two Arcane Locks) would add no row. This is a guess; the guide doesn't say
which policy the generic row uses.

**Greater Comprehension**: Track only. `Lang*` stats mean full language knowledge, so I
didn't use them for "read only".

### Backgrounds (all 16)

- **Fixed proficiencies vs "clear only if you set it"**: §12 says "set the flags in onadd and
  clear them in onremove", but §4 says "Clear it on removal only if your card set it
  (remember in state…)". I followed §4, using a `mine` bitmask and a guarded quote per flag.
  It's correct but verbose: about 6 lines per background, and every species, feat and item
  granting a proficiency will repeat it. **Suggestion:** treat proficiency flags as counters
  (+1/-1, proficient while > 0) like `CantWalk`, or add a `"*Prof" {list} ^Grant` helper,
  or a slot type `fixed {"Insight" "Religion"} "*Prof"` that the engine applies and reverts.
  (`choice 2` over exactly two options might work, but it would show a pointless picker.)
- **Tool-choice stat names**: `choice 1 {...} "*Prof"` substitutes the option text. For
  tools the stat is "the tool's name with spaces and apostrophes removed", so is the option
  `"Smith's Tools"` (display text) or `"SmithsTools"` (stat fragment)? I used display names
  because Equipment A then needs the item name (`0 @ 1 ^AddItem`), and I assumed the engine
  strips spaces and apostrophes. **The guide must say.** `"Three-Dragon Ante Set"` has a
  hyphen, which a stat name (letters/digits) can't hold, so the stripping rule needs to cover
  hyphens too.
- **Item names**: I had no catalog of item names, so I guessed PHB names in singular form
  with counts ("Pouch" 2, "Dagger" 2, "Parchment" 10, "Oil" 3, "Arrows" 20, "Bolts" 20,
  "Book", "Holy Symbol", the Gaming Set names "Dice Set" etc.). Book subjects ("prayers",
  "history", "philosophy") are lost. Holy Symbol has kinds in 2024 (Amulet, Emblem,
  Reliquary). The guide needs at least a pointer to the canonical item-name list.
- **Equipment A/B**: a `setup` row with a `^Menu`. The pattern isn't in the guide (the
  checklist row format is), so I invented it. The "A" menu label can't list all the items
  (screen width), so it's "A: gear + 8 GP". Should items and Gold be removed if the
  background is removed? I said no (they're ordinary inventory).
- **Wayfarer's "Gaming Set (any)"** in A is picked with a nested `^Menu` inside the row's
  action. This works, but the cancel path then has to return 0 after the A/B choice.
- **Order dependency**: Equipment A for Artisan, Entertainer, Guard, Noble and Soldier
  needs the tool choice slot to be filled first. I don't know whether choice slots appear
  in the setup checklist before setup rows, so the row alerts and returns 0 if the slot is
  empty.
- **Description vs attributes**: the background text lines look like attributes ("Feat:
  Magic Initiate (Cleric)", "Equipment: Choose A or B…"). The guide says the description is
  "everything after the attributes" but not how the parser finds that boundary (a blank
  line? known keys?). The guide's own two examples disagree: the spell has a blank line
  before the description, and the effect has none. I put a blank line before every
  description. **Specify the boundary rule.**
- **Feat grants**: `"Cleric" "Magic Initiate" ^GrantFeature` in onadd, with no onremove
  needed (Source cascade). This was clear from the guide.

### Epic boons

- **"+1 to one ability score, max 30"**: no slot type fits. `bump` is +2/+1 or +1/+1/+1,
  and `choice` sets a stat to 1. I wrote a setup row with a menu, a +1 delta by computed
  name (`^GetStat`/`^SetStat`), the max-30 check, an `onremove` revert and an `onedit`
  re-pick: about 12 lines, copied on all three boons. Every half-feat and epic boon needs
  this. **Suggestion:** `asi: choice plus1 {"STR" …} 30` (options plus a cap).
- **`prereq: Level 18 >`** for "Level 19+": the guide's example is clear.
- **Boon of Combat Prowess / Peerless Aim**: there's no "on miss" moment. Hit/Miss is
  picked by the player after the roll, so the offer shows on any attack roll whose d20 is
  rolled and ends it with `1 ^EndRoll`. I'm unsure whether `^EndRoll 1` from an offer
  correctly makes the attack flow continue to damage. "Until the start of your next turn"
  isn't a pool reset (pools only reset on short, long or never), so it's plain state
  cleared on turn.start, combat.start and combat.end. A `turn` pool reset would be cleaner.
  The guide also doesn't define the action contract for roll.actions offers; I assumed
  `--`.
- **Boon of Dimensional Travel / Blink Steps**: positional, so the best possible is a
  reminder. There's no "after the Attack/Magic action" hook, and `^SpellInfo` has no
  casting-time field, so alerting in cast.after would also fire for Reactions and Bonus
  Actions. I used `turn.rows` to add a standing "Blink Steps" row to each turn's checklist.
  That's arguably a misuse (turn.rows is meant for extra actions like Haste's), but it's
  the least noisy reminder at the right moment.
- **Boon of Energy Resistance**:
  - The two-type choice has no stat to set (there are no resistance stats). I wrote
    `choice 2 {...}` with no pattern. **The guide doesn't say whether the pattern is
    optional.** The alternative is adding `"Fire" "Resistance"` dependents, which gives
    visible rows but needs custom pick, re-pick and long-rest code.
  - "Change at a Long Rest": choice slots are editable from Edit at any time, so I added no
    rest code. A `longrest.rows` row can't open a choice slot's editor; a
    `"slot" ^EditChoice` verb would enable a long-rest prompt.
  - Membership test ("is DamageType one of my picks?") took a hand-written list search
    with the aux stack. A `list value ^Contains` / `^IndexOf` verb would help a lot.
  - Energy Redirection: a `damage.after` confirm, then `^DamageRoll` with the incoming
    type, following the Hellish Rebuke pattern. This fit well.

## General

1. **The `damage.before` contract contradicts its own examples.** The contract is
   `amount type -- delta`, but the examples `damage.before: "Fire" ^Resist 0` and
   `_ ^Variant ^Resist 0` leave 3 and 2 values on the stack, not 1. I wrote `_ _ <type>
   ^Resist 0` everywhere, assuming `^Resist` is `type --` and applies only if the incoming
   type matches. The guide should state `^Resist`'s stack effect and matching semantics,
   and fix the examples. This affects every resistance card.
2. **Flat modifiers on a roll**: there's no documented way to add +N or -N without dice.
   I used `0 0 N 0 ^AddDice` (Exhaustion, both Covers). Confirm it or add `^AddMod`.
3. **Stat deltas are read-modify-write.** On stats that a counter overrides (Speed with
   CantWalk) or that are clamped, this is unclear. Add an explicit delta verb
   (`d name ^AdjustStat`) and recommend it.
4. **Multiple sources of one condition.** `unique` plus `^AddDependent` breaks when two
   sources impose the same dependent condition (Incapacitated). Reference-counted
   dependents, or a documented `per-source` convention for conditions, are needed.
5. **Missing hooks and verbs** I wanted:
   - `attacked`, or another way to remind about incoming attacks (9 cards).
   - a "did not happen" or cancel result for rolls/attacks (Incapacitated).
   - an `^SpellInfo "time"` field.
   - `^Contains` / `^IndexOf` on lists.
   - an unequip/drop-item verb (Unconscious).
   - a `turn` pool reset.
   - a single +1 ASI slot type.
   - a fixed-proficiency slot or helper.
   - an `^EditChoice` verb.
   - an `^AddMod` verb.
   - an `^AdjustStat` verb.
6. **Missing shared questions**: "is the target X?" (Charmed, Grappled), "is the source of
   fear in sight?" (Frightened), and "is this save against an illusion?" (Truesight). Each
   card asking its own confirm on every roll gets noisy when conditions stack.
7. **Comments inside code**: the guide's examples use trailing `# comment` inside code
   lines, but `#` is also the list-length op (`: # 0 =` is on the same line as a trailing
   comment in the Lucky example). I only put comments on their own lines before an
   attribute. The lexing rule should be stated (for example, "`#` followed by a space at
   line start only"), or the trailing-comment examples removed.
8. **Undocumented details I had to guess**:
   - the roll.actions offer action contract (assumed `--`).
   - whether a guard with an empty quote `[] ?` is idiomatic (I used it; the guide does in
     one pattern).
   - whether `^RemoveSelf` inside `roll.before` is safe.
   - whether `onrefresh` runs with Self = the existing instance (I assumed yes).
9. **Engine-owned behavior is under-specified**: who decrements Exhaustion, who ends
   Unconscious on healing, and what policy the engine's Concentration and generic "Spell"
   rows use. When the engine "already does X", the guide should name the card or state it
   touches, so authors know what not to write.
10. **Background boilerplate**: 16 backgrounds share about 90% of their code. A
    `background:` attribute (abilities, feat, skills, tool, equipment A list, gold) would be
    less error-prone than code, much as `weapon:` and `armor:` are for items.

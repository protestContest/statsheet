# Batch 11 notes (level 2–3 spells)

48 files, 73 cards: 48 spells, 5 companion effects that were in the blank files (Bestow Curse, Feign Death,
Gaseous Form, Haste, Lethargic), and 20 companion effects I added myself (Phantasmal Force, Protection from Poison,
Rope Trick, Silence, Spike Growth, Spiritual Weapon, Summon Beast, Warding Bond, Animate Dead, Aura of Vitality,
Beacon of Hope, Blink, Call Lightning, Clairvoyance, Conjure Animals, Crusader's Mantle, Elemental Weapon, Fly,
Glyph of Warding, Hunger of Hadar). Companion effects I added carry a short description I wrote.

## Per-card problems

**Phantasmal Force / Bestow Curse (single target, save or nothing).** The C flag installs Concentration at resolve
even when the only target makes its save. The guide doesn't say whether to drop it, or how (`"Concentration"
^RemoveEffect` inside `onuse`, while the resolve is still running?). I gated the companion row on a "Did it fail?"
confirm and left Concentration for the player to drop. Suggestion: a documented `^EndConcentration`, or a pattern
for "spell fizzles on a successful save".

**Phantasmal Force, Spike Growth, Conjure Animals, Hunger of Hadar, Web (damage on other creatures' turns or
movement).** Nothing fits "roll this damage at an arbitrary moment". The Cloudkill pattern puts it in `action.list`,
but it isn't an action. I used the effect's `onuse` (its Use entry) as a damage roller, or a `turn.start` confirm
when the rule says "on each of your turns" (Phantasmal Force). Suggestion: endorse "effect Use = roll the spell's
recurring damage" in the guide, or add an "Effect actions" hook (`use.list` → offers) so one row can carry several
labeled buttons. Hunger of Hadar needed a `^Menu` inside Use to choose Cold or Acid.

**Passing data from a spell's `onuse` to its companion (Call Lightning, Hunger of Hadar, Summon Beast,
Clairvoyance, Bestow Curse, Glyph of Warding, Animate Dead, Elemental Weapon).** The cast asks a question (storm?
environment? which curse? which damage type?) and the row has to remember the answer. The only channel is the
variant, so I dropped the E flag and used `variant "Name" ^AddDependent`. That works for one value only:
- Elemental Weapon needs the type *and* the weapon item. I couldn't pass the item, so the effect asks on the first
  weapon attack roll ("is this the weapon you enchanted?") and stores `"Weapon" ^Context`. Edit clears it.
- Glyph of Warding needs kind + damage type, or kind + stored spell. I folded the kind and damage type into one
  variant (`"Fire"` … `"Spell"`). The stored spell can't be chosen in the effect's `onadd` ("choices never go in
  onadd") and can't be written from the spell (`^SetState` acts only on Self), so the glyph's first Use stores the
  spell and the second triggers it. That splits one cast into two steps.
- The guide also doesn't say whether, with the E flag, the companion is added before or after `onuse` runs. If it
  were added first, `onuse` couldn't reach it anyway.
Suggestion: `^AddDependent` could return the new instance, plus `instance name value ^SetStateOf`; or a
"cast parameters" context the companion's `onadd` can read (`"Choice" ^Context`).

**Spell picker and stored spell (Glyph of Warding).** The guide never defines `filter` for `^PickSpell` (I guessed
`"prepared"`), what it returns on cancel (I check 0 and -1), how a `stored: spell` slot is written or read (I
stored the spell in `stored` and its level in a separate plain slot `slvl`), or what `^Resolve` leaves on the stack
(I assumed nothing). I also assumed `"NoConcentration" ^SetApplied` works outside `cast.before`, before `^Resolve`.

**Shape of `attack.list` offers for attack spells (Scorching Ray, Spiritual Weapon).** Section 8.2 says each offer's
*action* may be a spell record; 8.2's last line says cards "answer with `{"spell" "Name"}`". I wrote
`{ { "Scorching Ray" { "spell" "Scorching Ray" } 0 1 } }`. Please give one literal example.

**`damage.before` contract vs examples (Protection from Poison, Silence, Feign Death, Gaseous Form).** The contract
is `amount type -- delta`, but `damage.before: "Fire" ^Resist 0` leaves three values and
`_ ^Variant ^Resist 0` leaves two. I wrote code that matches the contract: `_ _ "Poison" ^Resist 0`. This assumes
`^Resist` is `type --` and only applies when the incoming type matches; the guide doesn't say. Feign Death
("all except Psychic") resists the incoming type: `\ _ : "Psychic" = [ _ 0 ] ? ^Resist 0`.

**Ally buffs without Concentration (Protection from Poison, Feign Death).** The guide says don't set E for spells
that can target an ally, and to add the effect only on "You". Cast on someone else, a non-concentration spell then
leaves no row at all, which breaks "every card must reach at least Track". There's no verb for the generic
"Spell (Name)" row. Suggestion: `^AddSpellRow`, or let E add the generic row when `onuse` didn't add the companion.

**Beacon of Hope (maximize healing).** Your own heal rolls work: `roll.after` sets fresh dice to `^DieSize`, gated on
`"Target"` not `"Other"`. With "Both", the other creature's healing is maximized too. For healing entered from
outside, `heal.before` can't know the dice, so I ask for the total with `^AskNumber`. I assumed heal rolls still
carry `"Kind" "Heal"` when `heal.before` runs, so their (already maximized) heals aren't asked again. If long-rest HP
restoration goes through `^Heal`, this would prompt on every long rest. Suggestion: a `"Max"` roll flag, and a
statement of which heals go through `heal.before`.

**Warding Bond.** "You take the same amount of damage": I used typeless damage (`0 0 ^Damage`) so your Resistances
don't apply. That's a ruling, not the text. The 60-ft separation end is positional and stays manual. The material
is "two rings worth 50+ GP each": I wrote `material: 100`. The guide doesn't say how to express "each".

**Lightning Arrow.** The spell replaces the weapon attack's damage. I offer it on a ranged weapon *attack* roll once
its d20 is rolled; `onuse` asks hit or miss, rolls both damages as separate rolls, then does `0 ^EndRoll` on the open
attack so no weapon damage roll follows. The guide doesn't confirm that `^EndRoll` called from a nested cast closes
the outer roll, or what a verdict of 0 means for the attack log (it records a miss even on a hit).

**Elemental Weapon (+N to attack).** I added a flat bonus as a dice group with no dice: `0 0 N 0 ^AddDice`. The guide
has no verb for a flat modifier on the open roll. Suggestion: `n ^AddMod`, or confirm the zero-dice group works.

**Smites (Shining Smite, Blinding Smite).** I followed the Searing Smite pattern and added an
`"AttackType" "spell" ≠` gate ("melee weapon or Unarmed Strike") plus a once-per-roll mark, set only if `^Cast`
didn't return -1. The pattern doesn't say whether `^AddDice` from an offer needs `^RollDice` afterwards when the
damage dice are already rolled (Lucky calls `^RollDice`; the smite pattern doesn't). The same question applies to
Bestow Curse's +1d8 offer.

**Haste → Lethargic.** "Until the end of its next turn" needs to know whether Haste ended during your own turn. There
is no "is it my turn" key. I used a `started` flag: `turn.start` sets it, `turn.end` removes the effect only if it
is set. Lethargic is added with `^AddEffect` in Haste's `onremove` so the cascade doesn't take it away. I
assumed `onremove` may add effects.

**Speed changes (Haste ×2, Gaseous Form "only 10 ft Fly").** There's no Fly Speed or Climb Speed stat (Fly, Spider
Climb, Gaseous Form). For Haste and Gaseous Form I applied a stored delta to `Speed`. That isn't really "Speed": if
`CantWalk` or another modifier changes Speed mid-effect, the stored delta is wrong. Suggestion: a `SpeedMult` or
`FlySpeed`/`ClimbSpeed` stat, or `SpeedOverride` with a floor like `ACFloor`.

**Gaseous Form.** "Can't talk" (`CantSpeak`) and "can't cast spells" (`cast.before` confirm) both fire for Verbal
spells, so you get two prompts. "Can't attack" is a `roll.before` confirm that ends the roll with `0 ^EndRoll`.
Ideally it would hide or dim attack entries. Suggestion: an `attack.before` gate with `^Prevent`, like `cast.before`.

**Silence, Conjure Animals (position-dependent effects on you).** Silence asks "are you inside?" once at cast. The row
applies Deafened, Thunder immunity, and `CantSpeak` (used as "no Verbal spells"). The player adds or removes the row
when moving. Conjure Animals asks "within 5 ft of the pack?" on every STR save. The guide has no pattern for "applies
while you're in an area". A documented toggle pattern (an effect with an on/off Check widget that gates its hooks)
would help.

**Summon Beast.** The summon is "another creature", but its attack uses your spell attack modifier. I gave the row a
Use that rolls Multiattack (half the spell level) Rend attacks with `^SpellAttack`, which counts as *your* spell
attack in context. `viewdef` shows AC and HP. The guide doesn't say whether widget verbs push views onto the stack,
or what `^Label` text for a `^Value` should look like.

**Animate Dead.** It's instantaneous, but the 24-hour control is worth tracking. I added a `policy: many` row per
casting with a count of creatures, plus a "Command Undead" Bonus Action offer that only shows a reminder. I don't
know whether an offer that does nothing is useful (does choosing it tick the Bonus Action checklist row?).

**Dispel Magic.** I loop with `^AskNumber` for each spell on the target. `$` inside a guard quote restarts the guard
quote, not the loop, so the branch had to be wrapped in an inner `[ … ] .` to keep `$` at loop level. This is easy
to get wrong: the guide's loop section should say that `$` binds to the innermost quote, including guard quotes.
The check uses `"INT"` as the ability because the guide never says what `^CheckRoll` takes for a plain ability check.

**Prayer of Healing.** "Gain the benefits of a Short Rest": there's no verb to grant a rest, so it's a reminder. The
once-per-Long-Rest limit is per target creature and stays a reminder.

**Create Food and Water.** Nothing to track: Instantaneous and not on you. I didn't add Rations to the inventory
(it's party food and spoils in 24 hours). The guide doesn't say whether a no-op spell meets "at least Track".

**Bestow Curse.** The upcast duration and Concentration rules: `cast.before, prepared:` compares its `spell` input with
`"Bestow Curse"`. I assumed `spell` is a name hash, as in the `Spell` context key. The guide says
"spell" without defining it. The "choose one ability" sub-choice of the first curse stays prose.

## General

1. **Spell → companion data passing is the biggest gap.** About a third of this batch needed a choice made at cast
   time to live on the row (environment, storm, curse, damage type, weapon, stored spell). Only the variant can
   carry it. I need either a way to write another instance's state, or a returned instance id.
2. **Stack-contract inconsistencies in the guide's own examples** (`damage.before`). The linter would reject the
   guide's own resistance snippets. Fix those examples first; authors copy them.
3. **Comment syntax is ambiguous.** `#` is both the list-length op and the comment marker, and the Lucky example has
   both on one line (`: # 0 =` … `# not a D20 test`). I only used full-line comments at column 0, between
   attributes. Please state the rule (e.g. "`#` followed by a space at line start or after two spaces").
4. **Undocumented verb details:** `^PickSpell` filter and cancel value, `stored: spell` read/write, `^Resolve`
   output, `^Resist`/`^Immune` stack effect, the `^CheckRoll` ability name form, whether `^WithContext` quotes share
   the data stack (I assumed yes: Spike Growth and Hunger of Hadar pass values in), `^Menu` label-list format,
   offer action contract in `roll.actions` (I assumed `--`), and what widget verbs leave on the stack.
5. **Missing hooks/verbs/stats:** flat roll modifier (`^AddMod`); `"Max"` roll flag; Fly/Climb speed or a speed
   multiplier; `attack.before` with `^Prevent`; an "is it my turn" context key; `^EndConcentration`; generic spell
   row for ally-targeted non-concentration spells; multi-button Use on effects; a positional toggle pattern.
6. **Recurring idiom worth adding to the idioms table:** "menu of labels → value from a parallel list, cancel =
   default": `{labels} ^Menu [ : 0 < [ _ 0 ] ? ] . {values} \ @`. I wrote it eight times. A `labels values ^Pick`
   verb would be clearer.
7. **"Cast on yourself?" when a Concentration buff targets someone else:** the Concentration row is the only track,
   which is fine. When the save succeeds, Concentration still lingers on nothing (see Phantasmal Force).
8. **Resolve order isn't specified:** onuse vs E row vs Concentration. It matters for what the companion's `onadd`
   can see (CastLevel context, marks set by onuse).

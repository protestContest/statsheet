# Batch 15 notes (spells 6–9: Word of Recall … Wish)

56 files, 84 cards: 60 that came in the blank files (56 spells plus the Sword, Mind Blank,
Foresight and Wish Stress effects) and 24 companion effects I added.

Most of these high-level spells affect other creatures, the battlefield, or the
planes. For those the honest tier is Assist (show the DC, roll the dice) or Track (a
row). The problems below are where the model or guide pushed back.

## Per-card issues

**Word of Recall.** The sanctuary is free text. I kept a `sanctuary: 0/1` plain state
on the *spell instance*, so a cast with no sanctuary designates one instead of
teleporting, and later casts ask Teleport/Designate. The guide never says whether
spells (learned instances) may declare `state:` or `onedit`. I assumed they can. Please
confirm.

**Conjure Celestial.** At cast, each creature gets its own light, so I loop a
Healing/Searing/Done menu. A `$` inside a guard quote would restart the guard quote,
not the loop. To loop on a condition I had to use the idiom `cond 0 = [] ? $`. The
guide should show the "loop until the player says done" idiom directly. Later baths go
through the effect's Use. Problem: an effect with `onuse` gets a generic **Use** label.
I'd like a `uselabel:` (e.g. "Bathe", "Detonate", "Roll damage"). This came up on 10+
effects in this batch.

**Delayed Blast Fireball.** The bead explodes "when the spell ends", so I put the
explosion in the companion's `onremove`, behind a Roll/Skip confirm. Use = `^RemoveSelf`
(detonate). Open questions:
(a) Can `onremove` open dialogs and roll dice? It is "its last word".
(b) Does `onremove` run on clean-up removals (rests, Concentration dropping)? That is
why I added Skip.
(c) Does `turn.end` on the casting turn count? I assumed yes, which matches the rules.

**Etherealness.** Shunting damage (2 Force per foot) is in the effect's `onremove` via
`^AskNumber` → `^Damage`. Same `onremove` dialog question. The upcast (others) is prose.

**Power Word Fortify / Mass Heal.** "Divide N among creatures": I ask for your share
with `^AskNumber`. That works, but it's a recurring pattern ("your share of a pool")
that the guide could name.

**Prismatic Spray.** One 1d8 per target, looped until Done. I used
`{ {1 8 0} } "…" ^RollPool` for a visible d8 and indexed a list of damage types.
The guide doesn't say what `^RollPool` returns when dismissed. I assumed -1 and
guarded `< 1`. Ray 8 ("roll twice, reroll 8s") is just a reminder to roll twice more.

**Regenerate.** "Regains 1 HP at the start of each of its turns" only fires in combat
turns. Outside combat the hour of regeneration is effectively full healing, and that
stays prose. A spell that lasts an hour out of combat has no hook.

**Resurrection.** The "taxes you" clause (no spellcasting, Disadvantage on D20 Tests
until a Long Rest) needs an effect with a different name from the spell. If it used the
spell's name it would be the E companion, but this is conditional. So I added
**Resurrection Toll**, added from `onuse` after a confirm. I also added
**Resurrection Penalty** (-4 to D20 Tests, -1 per Long Rest) for when *this character*
is revived. The guide says other creatures are the table's, but here the character is
the target of someone else's spell. Raise Dead and Revivify likely need the same card.
Suggestion: a convention for "effects you receive from others' spells" (added by hand),
and a shared flat-penalty pattern. I used `0 0 -p 0 ^AddDice`. Is a dice group with
0 dice and only a mod legal?

**Sequester.** If you sequester yourself, I add Invisible and Unconscious as dependents
of the Sequester effect, and `damage.after` ends it. I assumed condition effects named
exactly "Invisible" and "Unconscious" exist. The guide never lists the condition card
names; it only mentions Paralyzed, Incapacitated, Restrained and Poisoned.

**Simulacrum.** The Long Rest repair is a `longrest.rows` row (AskNumber → `^Pay` 100/HP).
Rest rows take a 5th element, "slots the row remembers its answer in, checked when
nonzero". For a row that repeats every rest, nothing should persist. I passed `{}`. The
guide should say how rest rows reset, or whether `{}` is valid. On a recast, the E
companion's `onrefresh` announces that the old simulacrum is destroyed.

**Sword.** Easy. I put it in `attack.list` with a spell record, and the Bonus Action
repeat is a `bonusaction.list` offer with the captured context. It's unclear whether
the effect should *also* answer `attack.list`, so the repeat attack shows in the attack
list. I didn't.

**Symbol.** This follows the Glyph of Warding pattern: no E flag, a menu in the spell's
`onuse`, then `variant "Symbol" ^AddDependent` with `policy: many` and `variants:`. The
effect's Use branches on `^Variant`. That gives three copies of the 6-name list (spell
menu, `variants:`, `onedit`). It would help to have a verb that reads the card's own
`variants` list, or a "pick variant" verb that uses it.

**Teleport.** The DM rolls the d100. The player picks the outcome from a menu. Off
Target rolls 2d12 miles and 1d8 direction. Mishap rolls 3d10 Force, offers to apply it
to you, and loops for the DM's reroll. Rolling damage with `^DamageRoll` and then
applying it with `^Damage` is clumsy. I'd like a verb that rolls damage *to you*
through the pipeline in one step (also used by Wish Stress).

**Animal Shapes / Shapechange.** Temporary HP equal to the form's HP must be asked at
cast. Two consequences:
1. The guide says self-only buffs use E plus a companion. But the companion's `onadd`
   can't receive a number, and "choices never go in `onadd`". So I skipped E and did
   `^AskNumber` → `^GainTempHP` → `^AddDependent` in the spell's `onuse`.
2. "These Temporary HP vanish when the spell ends" requires knowing how many there
   were. The effect's `onadd` records `TmpHP` (right after the gain), and `onremove`
   subtracts min(TmpHP, recorded). That's a hack. It's wrong if you already had more
   Temporary HP.

There is no way to pass parameters from a spell's `onuse` into the effect it adds.
That's the single biggest model gap in this batch. It also hit Time Stop (rolled
turns), Tsunami (wall height), Symbol (worked around with variants) and
Delayed Blast Fireball (worked around via CastLevel). Suggestion: `value slot variant
name ^AddDependentWith`, or let `onadd` read a "Param" context key.

The physical stat replacement (the Beast's STR, DEX, CON, AC, Speed, attacks) is not
modeled. Doing it would take set-with-restore on several stats from player-entered
numbers. That's possible but heavy, and I left it as prose.

**Antimagic Field.** The caster is inside their own aura, so I added a companion with a
`cast.before` confirm. Suppressing magic items' bonuses (Ring of Protection, +1
weapons) would need a global "suppress magic items" switch the engine doesn't have, so
that stays prose.

**Antipathy/Sympathy, Imprisonment.** Effects on others that last 10 days or until
dispelled. I left a variant row (policy many) so the player remembers the mode or the
restraint. It's unclear whether a "row about another creature" is wanted. The guide
says "no row needed unless you must track something", and these do need tracking.

**Clone, Astral Projection.** The `material:` key holds one cost. Clone has a consumed
1,000 GP diamond *and* a non-consumed 2,000 GP vessel. Astral Projection's cost is
*per target*. I recorded one number and commented the rest. The key needs
multiple entries and a per-target marker.

**Control Weather.** "You must be outdoors to cast" is a `cast.before, prepared:` gate
on the spell's own card, filtered by spell name. Is that the intended way for a spell to
gate its own cast? It's a common need (Word of Recall, Etherealness "ends instantly if
cast on the Ethereal Plane"). A `cast.before` that runs only for this spell (scope
`self`?) would be cleaner.

**Dominate Monster.** "Concentration can last up to 8 hours with a level 9 slot" is a
duration rule, so it's only a reminder.

**Earthquake, Incendiary Cloud, Weird, Storm of Vengeance, Tsunami.** All use the
Cloudkill pattern. One question: the guide's Cloudkill uses `action.list` for the later
damage, but these spells' later damage is triggered by *creatures moving or ending
turns*, not by your action. I used the effect's `onuse` (Use) instead. The guide should
say when to use `onuse` and when to use `action.list` for a spell effect's later rolls.

**Glibness.** "You can replace the roll with a 15" is optional but never worse, so per
the guide it's automatic in `roll.after`: every fresh test die below 15 becomes 15.
That needs a loop over `^TestDice`. Writing an index loop with the aux stack is
error-prone. A worked "for each fresh test die" loop in the guide, or a `^ForEachDie`
verb, would help a lot (the guide's Elemental Adept pattern elides it with "…").
I also wasn't sure of the 2024 casting time/school. I used Bonus Action, Enchantment.

**Holy Aura.** "Fiend or Undead hits you with a melee attack → it saves or is Blinded."
The app doesn't know who hit you. I used a combat-only reminder on `damage.after`.
That's noisy (it fires on every hit). A "were you hit by a melee attack" damage flag
would gate it properly.

**Mind Blank (damage immunity).** The guide is inconsistent about `damage.before`. The
contract is `amount type -- delta`, but its examples `"Fire" ^Resist 0` and
`_ ^Variant ^Resist 0` leave extra values on the stack. I wrote
`\ _ "Psychic" = [ "Psychic" ^Immune 0 ] ? 0` to follow the contract exactly. The
examples should be fixed, and the guide should say whether `^Resist`/`^Immune` are
type-matched by the engine.

**Time Stop.** The companion's `onadd` rolls 1d4+1 silently with `^Rand` and alerts
the result. I avoided a `^RollPool` dialog in `onadd` because of the
"grant is silent" rule. The rule is about *choices*, though, so is a visible roll
allowed in `onadd`? It counts down via `turn.start` and `turn.end`. That only works in
combat mode.

**Tsunami.** The duration "Concentration, up to 6 rounds" isn't in the duration
vocabulary. I wrote `duration: 6 rounds`. The wall's height (player-chosen) isn't
tracked, so the spell's end at height 0 is by hand.

**Power Word Kill / Stun.** The HP threshold belongs to the DM. Kill confirms which
case applies, then rolls 12d12 only if the target survives.

**Wish.** The most complex card in the batch.
- Duplicate: `8 ^PickSpell` → `spell level ^Resolve`. The guide doesn't document
  `^PickSpell`'s filter format, its cancel value, or whether `^Resolve` returns anything.
  I assumed: filter = max level, 0 on cancel, no output. Spell hashes can be negative,
  so I couldn't use `< 1` as a cancel test.
- The duplicated spell's cast level: I used its base level. The rules are unclear.
- Stress: the Wish Stress effect is added automatically (its description says "add by
  hand", which I left unchanged since descriptions are fixed). STR becomes 3 by
  set-with-restore. 1d10 Necrotic per spell level on each cast until a Long Rest uses
  `cast.after` with damage flags 3. "Per level of that spell": cast level or base
  level? I used CastLevel. The 2d4 days and the 33% loss are rolled. Loss sets a spell
  state that `cast.before` gates on.
- The two parts of Wish Stress have different durations: casting damage until a Long
  Rest, STR 3 for 2d4 days. I handled that with a `rested` flag in one effect. Day
  counting has no hook (only rests), so STR 3 is removed by hand.
- Instant Health and Resistance can target you. Resistance uses
  `type "Resistance" ^AddEffect` (a permanent plain fact). Sudden Learning (feat swap)
  and Roll Redo are by hand. Roll Redo could in principle be a `roll.actions` offer,
  but you cast it on your turn about a past roll, which doesn't fit.

**No mechanics (Track only via the Concentration or a generic E row):** Magnificent
Mansion, Mirage Arcane, Demiplane, Telepathy, Gate, Plane Shift, True Resurrection,
Clone, Astral Projection, Forcecage, Project Image, Reverse Gravity, True Polymorph,
Maze. For instantaneous ones with no lasting effect (Plane Shift, True Resurrection),
"at least Track" is satisfied trivially: there is nothing to remember.

## General

1. **Inline comments vs. the `#` op.** The guide's Lucky example uses `#` as the
   list-length op *and* as an inline comment on the same line (`: # 0 = … # not a D20
   test`). The rule for telling them apart isn't stated. I put all comments on their
   own lines before the attribute. The guide should say the rule (e.g. "`#` followed by
   a space at the end of code is a comment"), or ban inline comments.
2. **Guards abandon the rest.** This is easy to get wrong in "clamp then continue" code
   (`AskNumber : 0 < [ _ 0 ] ? ^GainTempHP` silently skips the gain). I had to rewrite
   several drafts to use the `[ … ] .` idiom. A lint warning when a guard's quote
   leaves values *and* is followed by more code would catch this.
3. **`$` inside guards.** `cond [ $ ] ?` restarts the guard's own quote. Say this
   explicitly and give the loop-until-done idiom (`cond 0 = [] ? $`).
4. **No way to parameterize an added effect** (Animal Shapes, Shapechange, Time Stop,
   Tsunami, Symbol). This is the biggest gap. See Animal Shapes above.
5. **Effect Use label.** Many spell effects need a named Use ("Detonate", "Roll
   damage", "Trigger"). Add `uselabel:`, or document using `action.list`/`onuse` for
   this.
6. **Undocumented verb details:** `^RollPool` dismiss value; `^PickSpell` filter and
   cancel value; `^Resolve` output; `^WithContext` (does the quote share the data
   stack? I avoided relying on it by passing values through state); `^Format`/`^Alert`
   argument order with several `%d` (I assumed first pushed = first `%`); whether `^Menu`
   labels can be formatted strings.
7. **Spell instance state and `onedit` on spells.** These are used (Word of Recall, Wish)
   but never explicitly allowed.
8. **Vocabulary gaps:** durations "6 rounds" and "Until dispelled or triggered"; ranges
   "1 mile", "500 miles", "Unlimited", "Sight" aren't in the examples; multiple or
   per-target `material` costs.
9. **"Damage to you, rolled":** `^DamageRoll` → `^Damage` is a two-step pattern that
   recurred (Teleport mishap, Wish Stress). A single verb would help.
10. **Rest checklist rows that recur every rest:** the guide should explain the slot and
    reset semantics.
11. **Effects received from others' spells** (Resurrection Penalty, being targeted by an
    ally's Foresight or Mind Blank): there is no convention for "add by hand" effects.
    The ally-buff pattern only covers *you* casting on yourself.
12. **Condition card names** should be listed in the guide, since cards add and remove
    them by name (Invisible, Unconscious, Blinded, Deafened, Charmed, Frightened,
    Stunned, Prone…).

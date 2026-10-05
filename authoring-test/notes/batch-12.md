# Batch 12 notes (spells levels 3-4, Meld into Stone .. Hallucinatory Terrain)

48 files, 67 cards: the 55 cards in the blanks plus 12 companion effects I added
(Meld into Stone, Spirit Guardians, Aura of Life, Aura of Purity, Black Tentacles,
Conjure Woodland Beings, Death Ward, Faithful Hound, Fount of Moonlight, Freedom of
Movement, Grasping Vine, Guardian of Faith). I added them because the guide says self
buffs and recurring-damage spells carry their mechanics on a companion (Mage Armor and
Cloudkill patterns). The guide never says whether an author may invent a new card, or
how to choose its name. If the reference set has no such companions, that's a
difference in policy, not in rules reading.

## Per-card problems

**Meld into Stone.** I added a companion with `CantWalk` and Perception Disadvantage
when the check relies on hearing (shared `ReliesOn` question). Two gaps:
- "Can't see outside" can't be auto-failed, because the app can't know whether a
  sight check is about something outside the stone. I left it as an alert.
- Expulsion deals damage *to you* from a roll. There's no "roll damage that I take"
  verb, so I used `{ {6 6 0} } title ^RollPool` and then `total "Force" 0 ^Damage`.
  A `num die mod type ^TakeDamageRoll` (or a pattern for it) would help. The
  leave/expel menu is the effect's generic **Use**. I'd like a label for an effect's
  `onuse` ("Leave / Expelled…").

**Protection from Energy, Aura of Life, Aura of Purity, Fount of Moonlight, Fire
Shield.** The `damage.before` contract is `amount type -- delta`, but the guide's own
examples (`damage.before: "Fire" ^Resist 0` and `_ ^Variant ^Resist 0`) leave 3 or
2 values. I followed the stated contract (`_ _ "Necrotic" ^Resist 0`). Either the
examples or the contract is wrong. I also assumed `type ^Resist` only applies when the
incoming type matches; the guide only says "type 0 = any", so it doesn't say this
outright.

**Spirit Guardians.** The damage type depends on alignment, which isn't modeled, so the
player picks it at cast. To put that choice on the companion as a variant, I couldn't
use the E flag: I don't know whether `onuse` runs before or after the engine creates
the E row, and there's no way to set the E row's variant from `onuse`. So the spell
has no E, and `onuse` does `variant "Spirit Guardians" ^AddDependent` (the effect
belongs to the Concentration). The guide should state the resolve order (onuse vs E
row vs Concentration) and say whether `onuse` can address the E row.

**Recurring area damage (Spirit Guardians, Black Tentacles, Conjure Woodland Beings,
Guardian of Faith).** These trigger on *other creatures'* movement and turns. No hook
fires then, and the guide's Cloudkill pattern uses `action.list`, which is wrong for
these: you don't spend an action. I used the companion effect's `onuse` (the row's Use
entry) as an "it triggered: roll now" button, with `^WithContext`. The guide should
name this pattern explicitly, and a custom label for effect Use would make it
readable.

**Vampiric Touch.** "Heal half the damage dealt" needs the damage total. `^SpellAttack`
returns only a verdict, so I called it with `num 0` (no damage roll) and rolled
`^DamageRoll` myself, doubling the dice count on verdict 2 (crit). Unknowns:
- Does `^DamageRoll` after a crit verdict already double dice through context? If so,
  I double-count.
- The heal uses the rolled total, not the damage actually dealt (resistance on the
  target). The player can edit it.

Suggestion: `^SpellAttack` could return the damage total, or a documented "on-hit
quote" argument. The attack code is duplicated between the spell's `onuse` and the
effect's `action.list`. There's no way to share a quote between a spell and its
companion, short of a named-quote/macro feature.

**Vampiric Touch, Grasping Vine.** "Answer `attack.list, prepared:` with
`{"spell" "Name"}`" is ambiguous. It could mean the whole hook value or the action of
an offer. I wrote a full offer list: `{ { "Name" {"spell" "Name"} 0 1 } }`. Also,
"on your later turns" can't be expressed: the repeat offer shows on the casting turn
too. There's no "turn the effect was created" fact.

**Conjure Minor Elementals.** The extra 2d8 is conditional on the target's position,
so I made it an offer on damage rolls of attacks (once per roll via `^Applied`), with a
`^Menu` for the damage type. The guide says "mandatory → roll.before", but this is
mandatory *if* a fact the app can't know is true. The guide should say whether that
case is an offer or a `^Confirm` in `roll.before`. I gated the offer on the damage
dice being unrolled (`0 ^DieValue 0 =`), because I don't know whether `^AddDice` on an
already-rolled roll needs `^RollDice`. The guide's smite pattern doesn't say. The
"Attack is set" test is `"Attack" ^Context 0 = 0 =`. A `not` op or an `^IsSet` idiom
would read better.

**Aura of Purity.** "Is the SaveCondition answer one of these seven" needs list
membership. There's no idiom or verb, so I wrote an OR-accumulator chain
(`: "X" = ; | \` per item). It works but is hard to read. Suggestion: add a
`x list ^Contains` verb, or a membership idiom to the idioms table.

**Death Ward, Freedom of Movement, Greater Invisibility, Protection from Energy
(ally-targetable buffs).** I followed the guide ("confirm, add the effect only on You,
don't set E"). But on **Other**, a non-concentration spell like Death Ward (8 hr) or
Freedom of Movement (1 hr) leaves **no row at all**, which contradicts "anything
lasting must leave a row". Concentration ones are fine (Concentration row). Needed: a
verb to add the generic "Spell (Name)" row (`^AddSpellRow`), or an E flag that means
"generic row on Other, companion on You".
- Death Ward's instant-death clause has no hook (no `death.before` / `^Die` hook), so
  it's a Use entry that alerts and removes itself.
- Freedom of Movement: "can't reduce your Speed" has no hook. There's no Swim Speed
  stat. Magical vs nonmagical Restrained/Paralyzed needs a confirm in
  `effect.before`, because there's no source-is-magical fact (like `SaveSource` for
  saves).
- Greater Invisibility: I relied on an "Invisible" condition card existing
  (`0 "Invisible" ^AddDependent`). The guide doesn't list which condition cards exist,
  so I couldn't verify it.

**Non-concentration spells that affect others or the world (Nondetection, Phantom
Steed, Speak with Dead, Speak with Plants, Tongues, Water Breathing, Water Walk, Charm
Monster, Hallucinatory Terrain, Tiny Hut).** The guide says both "effects on other
creatures: ... no row needed" and "anything lasting must leave a row". I chose the E
flag (generic row) for anything lasting 10 min or more. The guide should reconcile
these two rules.

**Fire Shield.** The two companion effects have names that differ from the spell, so
E would give a generic row. The spell has no E, and `onuse` picks the shield, removes
any earlier shield, and adds the dependent. "Hits you with a melee attack" has no hook
(there's no incoming-attack flow), so it's a `damage.after` confirm, which also asks
after unrelated damage. An "attacked/hit by" hook or a `DamageSource` context field
(melee/ranged/spell) would fix this, and Fount of Moonlight's reaction would also
benefit.

**Guardian of Faith.** The 60-damage budget is spent 20 or 10 at a time. Pools only
`^Spend` 1, so I used plain state `left: 60`, a `^Fraction` viewdef, a Use that
subtracts, and an `onedit`. A `n name ^SpendN` (or `^Spend` with an amount) would let
it be a pool with the free widget and Edit. Does plain state accept a non-zero initial
value (`left: 60`)? The guide's only example is `ward: 0`.

**Divination.** It counts casts since the last Long Rest in state on the *spell* card,
resets in `longrest.end`, and rolls d100 against 25 × (casts−1). The guide never says
whether spells may declare `state`, or which scope a spell's non-`prepared` hook uses.
I used the default `assigned` so the reset runs even when the spell isn't prepared,
since rituals can be cast from the spellbook.

**Sending.** I assist the 5% failure with a visible d100 `^RollPool` instead of a
hidden `^Rand`. The guide doesn't say which to use for percent chances; "the player
judges" suggests visible.

**Plant Growth.** It has two casting times (Action or 8 hours). `time:` takes one
value, so I declared Action and left Enrichment as prose. A list-valued `time` would
fix this.

**Remove Curse.** There's no unattune verb, so "breaks attunement to your cursed item"
can't be automated. It's a comment.

**Aura of Life.** "Your Hit Point maximum can't be reduced" has no hook. Nothing
lowers MaxHP through a flow, and there's no `maxhp.before`.

**Banishment, Charm Monster (and Black Tentacles' two %d).** For `^Alert`/`^Format`
with two args, the guide says args are "consumed from the stack in order" but doesn't
say whether the first `%d` takes the deepest or the topmost value. I assumed push
order = left to right (`count dc "…%d…%d"`). This needs one sentence and an example.

**Summon Fey, Summon Undead, Giant Insect.** These are summons, so they're Track only
(Concentration row). The spirits' attacks use *your* spell attack modifier and scale
with spell level, so the app could assist with them. The guide says summons are out of
scope, so I left them.

**Control Water, Compulsion, Arcane Eye, Dominate Beast.** Their repeatable Magic or
Bonus Action effects (change water effect, designate direction, move eye) have no
rolls, so they're prose. Only the DC is reminded. A `bonusaction.list` reminder would
need a companion card, and I judged it not worth it.

**Dimension Door.** The 4d6 Force to you on a failed arrival is left as manual damage.
Same missing "roll damage to me" verb as Meld into Stone.

## General

- **Contract inconsistencies in the guide's own examples**: `damage.before`
  (`"Fire" ^Resist 0`). Authors will copy the examples, so fix them or the contract.
- **Comment syntax vs the `#` op.** The guide's examples put inline `# comments`
  after code (`^TestDice : # 0 = …   # not a D20 test`), and `#` is also the
  list-length op. It's unclear when `#` starts a comment. I used only full-line
  comments between attributes, and none inside multi-line attribute values. The guide
  should state the rule. "`#` followed by a space is a comment" can't be it, because
  the Lucky example uses `: # 0 =` as the op.
- **Resolve order is undocumented** (spell `onuse` vs the E row vs Concentration
  install). Several design choices depend on it: setting the E row's variant, and
  whether the E companion's `onadd` sees `CastLevel`. I assumed it does.
- **Missing hooks:**
  - incoming attack/hit (Fire Shield, Fount of Moonlight)
  - instant death (Death Ward)
  - MaxHP reduction (Aura of Life)
  - Speed reduction (Freedom of Movement)
  - "something happened on another creature's turn". The answer is an effect Use
    button, but the guide should say so.
- **Missing verbs:**
  - roll damage that *you* take
  - `^Spend` with an amount
  - list membership
  - unattune
  - add the generic spell row explicitly
  - a damage total from `^SpellAttack`
- **Missing context:** whether incoming damage or effects are magical. `SaveSource`
  covers saves only, and Freedom of Movement needs it for effects.
- **Effect Use labels:** most companions here use `onuse` as a contextual button
  ("roll the aura damage", "leave the stone", "it negated instant death"). A
  `uselabel:` attribute would make these understandable on the row.
- **Policy questions the guide leaves open:**
  - may an author create companion cards that the source text doesn't list?
  - "lasting" vs "effects on others need no row" for non-concentration spells
  - ally-targeted non-concentration buffs cast on Other leave nothing
- **Format args order** for multi-`%d` strings needs one example.
- **Small things:**
  - a `not` op would simplify many gates (`0 = 0 =` for "is set")
  - whether plain state can have a non-zero initial value
  - whether `^AddDice` on an already-rolled roll needs `^RollDice`

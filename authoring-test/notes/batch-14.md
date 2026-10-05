# Batch 14 notes: level 5–6 spells (48 files, 76 cards)

48 spells plus 28 companion effects I added: Storm of Radiance, Summon Celestial,
Summon Dragon, Summon Fiend, Swift Quiver, Telekinesis, Tree Stride, Arcane Gate,
Blade Barrier, Bubbling Cauldron, Conjure Fey, Contingency, Create Undead, Eyebite,
Flesh to Stone, Forbiddance, Freezing Sphere, Globe of Invulnerability, Guards and
Wards, Heroes' Feast, Instant Summons, Magic Jar, Programmed Illusion, Sunbeam, True
Seeing, Wall of Ice, Wall of Thorns, Wind Walk.

Attributes (school, time, range, duration, components, material cost) come from my
own knowledge of the 2024 PHB. I'm unsure of some schools: Reincarnate (Necromancy
in 2024?), Heal (Abjuration), Contingency (Abjuration). Bubbling Cauldron isn't in the
2024 PHB; I used its Tasha's values.

## Per-card problems

### Contingency (the hardest card in the batch)
- The spell's `onuse` has to pick a spell, `^Prepay` it, and store the spell and level
  on the Contingency **effect**. But nothing passes data from a spell's onuse to the
  effect it adds: `^AddDependent` returns nothing, and an effect's state is private.
  "Choices never go in onadd" rules out picking in the effect's `onadd`.
- What I did: the spell adds the effect and alerts "use the row now". The effect's
  **first** Use picks, gates and prepays. Its second Use (after a confirm) does
  `^Resolve` and `^RemoveSelf`. It works, but it's two steps and the player could
  forget the first one.
- Also unclear or missing:
  - The `stored: spell` slot type has no documented way to write it (`spell level
    "stored" ^SetState`?), so I used two plain slots.
  - The stack effect of `^Resolve` isn't given. I assumed `spell level --`.
  - The `^PickSpell` filter format isn't documented. I passed 0 and checked the level
    with `^SpellInfo` afterwards.
  - `^SpellInfo` has no casting-time or "can target you" field, so the "casting time
    of an action" requirement can't be checked.
  - `^Prepay`'s maxLevel: does "level 5 or lower" cap the slot too? I passed 9.
- Needed: `^AddDependent` returning the instance plus a way to write its state, or
  `setup` rows for effects, or an `onadd` exemption for effects added by a cast.

### Heroes' Feast
- I rolled 2d10 privately with `^Rand` in `onadd`, which seems allowed (a roll isn't
  a choice). Same handoff problem as Contingency: rolling in the spell's onuse would
  give the player a visible roll, but the result can't reach the effect.
- Is `MaxHP` adjustable by `^SetStat` deltas? The table lists it, so I assumed yes.
  I gained the HP with `^Heal`, which runs through the heal pipeline (Chill Touch
  could block it). The rules say "gains the same number of Hit Points", so maybe a
  raw HP delta was intended.
- The guide doesn't say whether HP is clamped when MaxHP drops in `onremove`.
- The 1-hour meal delay and the 24-hour duration aren't modeled. The effect is added
  at once and removed by hand.

### Summon Celestial / Summon Dragon / Summon Fiend
- The card text doesn't include the stat block, but the stat block is where the useful
  mechanics are: attacks with your spell attack modifier, damage with
  `+ spell level`, Healing Touch, Breath Weapon, Death Throes. I wrote them from my
  memory of the 2024 PHB, so a reviewer should check the numbers. An author working
  from the card text alone could only reach Track here.
- **Summon Dragon's Shared Resistances** gives *you* a resistance, which can be
  automated. That's a real mechanic that's invisible in the card text.
- Rolling the spirit's attacks with `^SpellAttack` sends them through *your* roll
  hooks: your Bless or Bane, and condition Advantage/Disadvantage like your own
  Poisoned. That's wrong for another creature's attack. We need a way to roll "on
  behalf of another creature" that skips your `roll.before` hooks, or a context key
  such as `Roller: "Other"`.
- Multiattack (half the spell level) is a loop of `^SpellAttack`. It works but is
  verbose, and the loop idiom is copied into many cards. A `n quote ^Repeat` verb
  would help.
- I used a `turn.end` alert ("your spirit takes its turn now"). It might be noisy,
  but it is the moment the rules point to.
- The variant is chosen in the spell's `onuse` (Menu or Confirm) and passed as the
  `^AddDependent` variant. That works well as a "choice at cast time" channel, but
  only for one value.

### Steel Wind Strike / Conjure Fey
- `^SpellAttack` has no melee/ranged parameter. Both are *melee* spell attacks, and
  AttackKind can't be set, so a feature that cares (melee-only riders) can't tell.
- `attack.list` shape: the guide says to answer with `{"spell" "Name"}`, but the
  offer format is `{ label action detail enabled }`. I wrapped the record in an
  offer, `{ { "Name" {"spell" "Name"} 0 1 } }`. The guide should show the full line.
- Steel Wind Strike's material (a weapon worth 1+ SP) can't be written as `material:`
  because the attribute is in whole GP.

### Storm of Radiance
- The damage is two types in one roll (2d10 Radiant + 2d10 Thunder), but
  `^DamageRoll` takes a single type. I made two separate rolls, which loses the
  combined total. Needed: a multi-group damage roll such as
  `{ {n die mod type} … } ^DamageRolls`.
- The area conditions (Blinded, Deafened, no Verbal spells) apply to *you* if you're
  inside, which is positioning. Left as prose.

### Globe of Invulnerability
- The interesting effect protects *you*, but the app doesn't know whether incoming
  damage or a save comes from a spell, its level, or where it was cast from.
- For saves I used the shared `SaveSource` question (good fit). If the answer is
  "Spell", a confirm offers "Unaffected" (`1 ^EndRoll`).
- For damage, the only option was a `^Confirm` on **every** damage taken while it's
  up, which is noisy. A shared question for damage (`DamageSource`: spell, magic,
  nonmagical) and a `SpellLevel` context key when the damage is entered would make
  this clean.
- I didn't gate conditions from spells in `effect.before`, because every effect add,
  including your own spell rows, would prompt.

### Wind Walk
- Fly Speed and hover have no stat.
- "The only actions you can take are Dash or Magic" can't be enforced. `turn.rows`
  adds rows but can't restrict the default Action row.
- The 1-minute Stunned transformation has no timer. I add Stunned as a dependent
  when you start reverting, and you remove it by hand.
- I ask "are you one of the targets?" (like "Cast on yourself?") because the range
  is 30 ft with multiple targets.

### Magic Jar
- Possession replaces your HP, Hit Dice, STR/DEX/CON, Speed and senses with the
  host's. That would be set-with-restore of many stats using values the app doesn't
  have. Left as prose.
- "Can't take Reactions" has no counter stat (like `CantWalk`). A `CantReact` counter
  would let the reaction list grey out.
- I tracked the soul's location as plain state, with `onedit` and the counter delta
  idiom `: "injar" ^State - CantWalk + "CantWalk" ^SetStat`.

### Flesh to Stone
- A good fit for Track: the effect keeps the 3-success/3-failure tally, with Use to
  record, `onedit`, and a `viewdef` with two `^Charges`.
- I'm not sure `viewdef` may use several widgets plus `^Spacing` in one row. The
  guide shows the verbs but no complete example.

### Bubbling Cauldron
- The potion count is a pool with live max `[ SpellMod 0 > [ SpellMod ] ? 1 ]` and
  reset `never`.
- There's no item-picker verb, so a withdrawn potion can't be added to the inventory
  as a specific kind. "Which potion" would need a variant-from-item-list choice.
- An ally's withdrawal (not your Bonus Action) must be logged through the pool's
  Edit entry.

### Create Undead
- "Only at night": a `cast.before` confirm gated on the spell name. The guide doesn't
  say whether a spell card's `cast.before` fires for *every* cast (it does as a flow
  hook, I assume), so I gated on `spell "Create Undead" =`. A spell-scoped
  `cast.before` (only for this spell) would be simpler.
- I didn't use the `prepared` scope, so the gate also applies when casting
  unprepared. Which scope is right is unclear.
- The material cost is per corpse; `material:` holds one price.

### Scrying
- The knowledge and connection tables modify the *target's* save roll. I folded them
  into an "effective DC" (DC minus the modifier), which I think reads more clearly
  than a signed modifier.
- `^Menu` has no title, so the player sees bare labels. I made the labels
  self-describing. `^Choose` has a title, but its `info`/`disabled`/`current`
  arguments aren't explained well enough to use with confidence.

### Mass Suggestion / Chain Lightning / Seeming
- **`^Format` argument order is ambiguous:** "consumed from the stack in order" could
  mean push order or pop order. I assumed push order (first `%d` = deepest
  argument). Seeming uses the same value twice, so it's safe either way. Chain
  Lightning (targets, DC) and Mass Suggestion (DC, duration) depend on it.

### Freezing Sphere
- Holding the globe works well as a `many` companion effect, added only on "Hold",
  with captured context and level. Its Use throws it and removes it. The 1-minute
  fuse isn't tracked.

### Forbiddance / Summons (variant from a cast-time choice)
- These worked well: Confirm or Menu in `onuse`, then
  `variant "Name" ^AddDependent`. The guide could show this as a pattern ("a choice
  made at cast that the effect needs").

### Durations outside the list
- Move Earth ("up to 2 hours"): I wrote `2 hr`, which isn't in the duration list.
- Find the Path and Forbiddance ("1 day"): I wrote `24 hr`.

### Teleportation Circle / Transport via Plants
- "Until the end of your next turn" and "1 round" rows need a turn count to expire.
  Shield's `turn.start ^RemoveSelf` only covers "until the start of your next turn".
  I left them for manual removal.
- Idea: a `turn.end` hook with an "added this turn" mark, or an `expires:` attribute.

### Planar Ally
- I used `^Pay` with an `^AskNumber` amount. It's a reasonable use of Gold, but the
  payment is often not gold.

## General

1. **No handoff from a spell's onuse to the effect it adds** (Contingency, Heroes'
   Feast, and any spell whose effect needs a cast-time number or choice beyond one
   variant). This was the biggest structural gap.
   - Proposal: `^AddDependent` returns the instance, plus
     `inst value slot ^SetStateOf`.
   - Or: let `setup` rows work on effects.
2. **Contract contradictions in the guide's `damage.before` examples.** The contract
   is `amount type -- delta`.
   - `damage.before: "Fire" ^Resist 0` leaves three values.
   - `damage.before: _ ^Variant ^Resist 0` leaves two.
   - I wrote `_ _ "Fire" ^Resist 0` everywhere, which leaves exactly one delta.
   - Either the examples are wrong, or the inputs aren't on the stack. The guide
     should fix one or the other, since every resistance card copies this.
3. **`#` is both an op (list length) and the comment marker.** The Lucky example
   uses both on one line (`: # 0 = …   # not a D20 test`). I avoided inline comments
   and wrote comments only as full lines before attributes. The guide should state
   the rule, e.g. "a comment is `#` at line start or after two spaces".
4. **Rolls made for other creatures** (summons' attacks) go through *your* roll
   hooks. A context flag or a separate verb is needed.
5. **Multi-type damage** (`^DamageRoll` takes one type) and melee vs ranged for
   `^SpellAttack` are missing.
6. **"Triggered by others" recurring damage** (walls, storms, Forbiddance): the guide's
   Cloudkill pattern uses `action.list`. But these saves happen on other creatures'
   turns, not as your action, so I used the effect's `onuse` (Use entry).
   - The guide's §8.7 line "action.list: things you do as an action (an effect's
     Use, …)" blurs the two. It should say when to use Use and when to use an action
     offer.
7. **Loops are verbose.** The multiattack/"N targets" loop
   `( [ ) : 0 = [ _ ] ? 1 - ( … $ ] .` appears in five cards. A `n [quote] ^Times`
   verb, or a documented idiom in the common-idioms table, would help.
8. **Missing small things:**
   - a title for `^Menu`
   - a documented `^PickSpell` filter format
   - the stack effect of `^Resolve`
   - writing a `stored: spell` slot
   - a `CantReact` counter
   - senses (Truesight, Fly Speed) as stats or at least flags
   - durations outside the list (`2 hr`, `1 day`)
   - `material:` costs below 1 GP or per target
9. **Scope for gating hooks on spell cards:** the guide says spells' hooks are
   "almost always prepared", but for a `cast.before` gate on the spell itself the
   right scope (and whether you must gate on the spell input) isn't stated.
10. **Stat blocks for summons:** the guide says summons stay the table's, but much of
    the value is in "uses your spell attack modifier / your save DC". A short section
    saying whether to assist a summon's attacks (and how to avoid the hook problem in
    item 4) would make summon cards consistent across authors.

# Batch 13 notes (level 4–5 spells)

48 files, 52 cards in the blanks, plus 21 companion effects I added. 73 cards total.
I checked every code attribute with a small symbolic stack checker that walks every
guard path. It covers hook contracts, offer actions (`--`), `^WithContext` quotes
(`--`) and viewdef quotes (`-- value`). All pass. The checker assumed these
arities: `^Format` / `^Alert` / `^Confirm` take one arg per `%d`; `{ … }` collects
whatever its items push.

Companion effects I added (not in the blanks): Phantasmal Killer, Polymorph,
Resilient Sphere, Secret Chest, Summon Aberration, Summon Construct, Summon Elemental,
Vitriolic Sphere, Wall of Fire, Animate Objects, Cloudkill, Conjure Elemental, Contagion,
Dispel Evil and Good, Dominate Person, Dream, Geas, Insect Plague, Mislead, Raise Dead,
Regal Presence. The guide never says whether an author may add companion cards. Its
Cloudkill pattern implies they can, so I did.

## Per-card problems

### Ice Storm, Flame Strike, Destructive Wave: two damage types in one roll
- **Problem:** `^DamageRoll` takes one typed group. There's no verb for one roll with
  two typed groups (2d10 Bludgeoning + 4d6 Cold).
- **What I did:** two separate `^DamageRoll` calls. The table now sees two totals,
  and only one of them may scale with the slot (Ice Storm).
- **Need:** a list form, `{ {n die mod type} … } ^DamageRoll`, or a documented
  "open a damage roll, `^AddDice`, then roll" sequence for `onuse`.
- **Destructive Wave:** the second type is a choice at cast. `^Menu` gives an index,
  and I mapped it to the type with `@` on the label list.

### Phantasmal Killer: ending the spell from code
- **Ending the spell:** a successful initial save ends the spell. There is no
  "end this spell" or "end Concentration" verb. I used `"Concentration" ^RemoveEffect`
  inside the spell's own `onuse`.
  - It's unclear whether removing Concentration while the spell is still resolving
    is safe.
  - It's also unclear whether this is the intended idiom. I used it again in
    Polymorph, Dispel Evil and Good, and the Phantasmal Killer effect.
  - **Need:** `^EndConcentration`, or `^EndSpell` meaning "end the spell this
    instance belongs to".
- **Repeat save timing:** the save happens at the end of the *target's* turn, which
  the app never sees. I used a `turn.start` reminder as the nearest moment the app
  owns, the same compromise as the Cloudkill pattern.
- **No E flag:** I didn't set E, because the row must only exist if the target
  failed. I add the effect myself with `^AddDependent` after a Confirm. The guide
  should say this is fine for concentration spells: is the effect still owned by
  Concentration if it isn't created by E?

### Polymorph: casting on yourself
- **Self-target isn't covered:** the guide's "Cast on yourself?" rule is only for
  *buffs*. Polymorph (and Resilient Sphere) can target you with a big sheet impact,
  so I reused the pattern. The guide could say: "any spell that can target a
  creature, where targeting you changes your sheet".
- **Temp HP:**
  - **Asking for the value:** `onadd` mustn't ask questions, so the spell's
    `onuse` asks for the Beast's HP and grants Temp HP before adding the effect.
  - **Clearing them:** the Temp HP "vanish when the spell ends". I wrote
    `0 "TmpHP" ^SetStat` in `onremove`. That's an absolute set, which section 4
    forbids, but a delta makes no sense for a resource like this. **Need:** a ruling
    on resource stats (TmpHP, HP, Gold) versus modifier stats, or a `^LoseTempHP`
    verb.
- **Ending the spell:** "Ends when Temp HP are gone" uses `damage.after` checking
  `TmpHP`, then removes Concentration.
- **"Can't cast spells":** a `cast.before` confirm. The `CantSpeak` counter is also
  set, so a Verbal spell gets **two** confirms. **Need:** a `CantCast` counter.
- **Stat block:** the Beast's stats replacing yours (AC, Speed, attacks) are prose.
  The app can't swap a stat block.

### Resilient Sphere: damage from outside
- **Problem:** "Can't be damaged by effects from outside" needs to know where damage
  comes from. Damage entry has no "source" field.
- **What I did:** `damage.before` confirms on every hit and cancels the damage with
  a delta of -amount.
- **Need:** `damage.before` contract examples for "negate entirely". I assumed a
  delta of -amount is valid.

### Secret Chest: costly components and recasting
- **Material:** the components are a 5,000 GP chest plus a 50 GP replica, neither
  consumed. `material:` holds one number, so I wrote 5050.
- **Recasting:** "Ends if you cast the spell again" maps nicely onto
  `policy: replace` on the E companion.
- **Toggle:** I used `onuse` rather than `action.list` for the recall/send toggle.
  It's a Magic action, but I couldn't tell whether `action.list` offers exist outside
  combat mode. **Need:** say whether action offers can be used out of combat.

### Staggering Smite, Banishing Smite: the smite pattern
- **Unanswered questions:**
  - **Spell attacks:** a smite needs a hit "with a Melee weapon or an Unarmed
    Strike", so it shouldn't trigger on melee *spell* attacks. I added an
    `AttackType != "spell"` gate.
  - **Repeat offers:** the offer stays after the cast. I added a once-per-roll
    `^Applied` mark, set only if `^Cast` didn't return -1.
  - **Rolling added dice:** if the damage roll has already been rolled, does
    `^AddDice` from the smite get rolled automatically? The pattern doesn't say.
- **Duplicate entries:** the time is Bonus Action, so the engine *also* lists the
  smite in the bonus action list, where it rolls standalone damage. That's harmless,
  but probably redundant. Should smites suppress that entry?

### Stoneskin, Locate Creature, Antilife Shell: tiers and E rows
- **Stoneskin:** straightforward. I believe the 2024 school is Transmutation rather
  than 2014's Abjuration; that's from memory.
- **Locate Creature, Antilife Shell:** these have no mechanics. I assumed the
  Concentration row satisfies "Track" and didn't set E. The guide is ambiguous here:
  checklist item 9 lists "E flag, a companion effect, or the feature itself", but not
  Concentration.

### Summon Aberration, Summon Construct, Summon Elemental, Animate Objects: summons
- **Problem:** the guide says summons aren't modeled, but their attacks use *your*
  spell attack modifier, and the stat block scales with slot level. That's
  high-value Assist: the GBA could replace the stat block card.
- **What I did:**
  - **Recording the choice:** the kind is chosen at cast with `^Menu` and recorded
    as the companion row's **variant** (`@ "Summon X" ^AddDependent`).
  - **Showing the numbers:** the spell's `onuse` alerts AC, HP and attacks per
    Multiattack, computed from the slot.
  - **Rolling attacks:** the row's Use rolls the attack and damage. I used
    `^RollPool`, not `^SpellAttack`.
- **Why not `^SpellAttack`:** it would run *my* `roll.before` hooks. For example, Bless
  on me would add 1d4 to the spirit's attack. **Need:** a way to roll "as another
  creature" (e.g. `"Actor" "Other"` context so personal buffs skip it), or explicit
  guidance.
- **Stat blocks from memory:** the AC/HP/damage formulas are from my memory of the
  2024 stat blocks, which the blank text doesn't include. I'm unsure of Elemental
  Spirit HP (50 + 10/level) and the Animated Object Slam mods (+3, plus the
  spellcasting mod for Large and Huge). If the ROM won't ship stat blocks, the guide
  should say whether authors should do this at all.
- **Animate Objects:** the Bonus Action command is a `bonusaction.list` offer with
  an empty action. Is that the right way to "spend" a Bonus Action with no effect?

### Wall of Fire, Cloudkill, Insect Plague, Regal Presence, Conjure Elemental: recurring damage
- **Where the damage lives:** the guide's Cloudkill pattern puts the later damage in
  `action.list`. That damage happens on *other creatures'* turns and costs you no
  action, and an `action.list` offer would use up your Action in the turn checklist.
  I used `onuse` (a Use entry on the row) instead, still with `^WithContext`.
  **Please confirm or fix the pattern.**
- **Reminders:** I kept the `turn.start` reminder only for Cloudkill, because the
  cloud moves on your turn. For the others, no alert fires on your own turn; the row
  is the reminder.
- **Conjure Elemental:**
  - **Upcasting:** "The damage increases by 1d8" — I applied it to both the 8d8 and
    the 4d8.
  - **Restrained tracking:** I used plain state `held` (gates new engulfs) with an
    `onedit`.
  - **Damage type:** the variant maps to the damage type through an inline quote.

### Vitriolic Sphere, Dream, Geas, Contagion: effects on other creatures
- **Pattern:** for consequences that land on another creature later, I add a
  `policy: many` row (or a variant row) only after a "Did the target fail?" Confirm.
  That gives Track + Assist without E. The guide's "Effects on other creatures: no
  row needed unless you must track something" doesn't say how to decide; a short
  pattern would help.
- **Durations:** Contagion's `7 days` and Geas's `30 days` aren't in the listed
  `duration:` values. I wrote them as-is.
- **Contagion:**
  - The 3-success / 3-failure tracker uses two plain counters with a viewdef and an
    `onedit`.
  - A list of `^Value` widgets with labels: I assumed `viewdef` can push several
    views.

### Contact Other Plane: damage to yourself
- **Problem:** you take damage from your own spell. `^DamageRoll` is damage *you
  deal*, so it would trigger spell-damage features and be "read to the table".
- **What I did:** `^RollPool`, then `amount "Psychic" 0 ^Damage`.
- **Need:** guidance or a verb like `n die mod type ^TakeDamageRoll`.
- **Backlash:** added with `^AddEffect` (a plain fact) so it outlives the spell. It
  wraps the existing Incapacitated condition and ends at `longrest.end`.

### Commune: state and rest hooks on a spell
- **What I did:** automated the cumulative 25% no-answer chance. The spell keeps
  `casts` state, resets at `longrest.end` (default `assigned` scope), and rolls a
  d100 pool.
- **Unclear:** the guide never says a **spell** may declare `state:` or use rest
  hooks with assigned scope. Section 8 says spells' hooks are "almost always
  `prepared`".

### Greater Restoration: Exhaustion and stat reductions
- **Problem:** the guide doesn't say how Exhaustion is represented (effect with
  levels? stat?). There's no verb to lower it by one, and no stat for "Hit Point
  maximum reduction".
- **What I did:** when cast on you, a menu. It removes Charmed, Petrified, or Contact
  Backlash automatically, and alerts for the rest.
- **Need:** the Exhaustion representation in the stat namespace (`Exhaustion` stat?),
  and a convention for "reductions" (e.g. a `MaxHPReduction` component).

### Hand: when the E row exists
- **Problem:** the spell's `onuse` should run the same menu as the companion's Bonus
  Action. I couldn't tell whether the E companion already exists when `onuse` runs.
- **What I did:** duplicated the menu code in the spell and in the effect.
- **Need:** state the order at resolve: Concentration → E row → `onuse`?
- **Interposing Hand:** its Half Cover is conditional, so it's an alert, not a
  Cover effect.

### Circle of Power: half damage becomes none
- **Problem:** "Half damage on a successful save becomes none" needs the save's
  verdict linked to the damage that follows. Neither exists in context.
- **What I did:** a magical save (`SaveSource` Spell/Magic) sets plain state
  `pending`. The next `damage.before` asks once and can cancel the damage.
  `turn.start` clears stale state. It's a hack.
- **Need:** a damage-entry flag ("half on save, saved"), or a `SaveVerdict` context
  visible to the damage flow.

### Mislead: ending Invisible
- **What I did:** `roll.after` on Attack/Damage and `cast.after` remove the dependent
  Invisible, so the attack that breaks it still gets Advantage.
- **Unclear:** this assumes `^RemoveDependent` is a no-op when the instance is
  already gone.

### Raise Dead: a flat penalty
- **The effect:** the −4 to D20 Tests (reduced each Long Rest) is a separate
  `=E Raise Dead` card, for when someone raises *you*.
- **The verb problem:** there's no verb for a flat modifier. I used a dice-less group
  `0 0 -penalty 0 ^AddDice`. Is that supported? **Need:** `n ^AddMod`, or a statement
  that 0-dice groups are valid.
- **Which rolls count:** "D20 Tests" I mapped to Kind Check / Save / Attack /
  DeathSave. It would help to have a context key or helper `^IsD20Test`.

### Dream
- **Who's the messenger:** a choice made in `onuse` and passed as the effect's
  variant (`You`/`Other`). `onadd` reads the variant to apply Incapacitated and
  `CantWalk`. This "choice in onuse → variant → onadd branches" pattern worked well
  and is worth documenting.
- **Range:** `Special` isn't a listed range value.

### Legend Lore: partly consumed materials
- Incense (250, consumed) plus ivory strips (4×50, kept). `material:` can't express
  a partly consumed set, so I wrote `250 consumed` with a comment.

### Regal Presence: name and attributes from memory
- The 2024 name is "Yolande's Regal Presence". The header says "Regal Presence"; I
  kept it.
- From memory: L5 Enchantment, Action, Self, VSM (miniature tiara),
  Concentration 1 min.

### Hallow, Private Sanctum, Passwall, Creation, Planar Binding: no mechanics
- Area or object spells with lasting free-form results. I gave them the E flag for a
  "Spell (Name)" row (Track) and nothing else.
- Creation's `Special` duration is a listed value. Its description contains a line
  `Materials:`; I hope the parser doesn't read it as an attribute (see General).

### Stone Shape, Awaken, Commune with Nature, Legend Lore: instantaneous, no row
- I treated the cast itself as sufficient; there's nothing lasting on your sheet.
  The guide's "every card must reach at least Track" doesn't say what Track means
  for an instantaneous utility spell.

## General

1. **Missing verbs/keys** (most impact first):
   - **Multi-typed damage roll** (Ice Storm, Flame Strike, Destructive Wave).
   - **End this spell / end Concentration** (Phantasmal Killer, Polymorph, Dispel
     Evil and Good).
   - **Flat modifier on a roll** (`^AddMod`).
   - **Damage you take from your own roll** (Contact Other Plane).
   - **`CantCast` counter** (Polymorph).
   - **Exhaustion and max-HP-reduction representation** (Greater Restoration).
   - **A link between a save's verdict and the damage that follows** (Circle of
     Power; also Evasion-like features).
2. **"Other creature" rolls that use your numbers** (summons, Animate Objects,
   Spiritual-Weapon-like): the guide should say whether to roll them with
   `^SpellAttack` (and accept that your own buffs apply) or with `^RollPool`. Ideally
   add an actor flag so `roll.before` hooks can skip them. If authors should add
   stat-block numbers from memory, say so; otherwise say "remind only".
3. **The Cloudkill pattern's `action.list`** for damage on others' turns looks wrong.
   It spends your Action. Use `onuse` on the row, and state that in the guide.
4. **Timing of other creatures' turns:** many spells say "at the end of each of *its*
   turns". Document the convention: remind at your `turn.start`, or no alert and the
   row is the reminder.
5. **Resolve order** (Concentration, E row, `onuse`, `^AddDependent` ownership) isn't
   specified. Hand and Phantasmal Killer depend on it.
6. **Cast-time choice → variant pattern** (`{labels} : ^Menu : 0 < [ _ _ ] ? @ "Name"
   ^AddDependent`) came up 5 times. Add it to section 12, with the note that `onadd`
   may *read* the variant to branch (it isn't a choice in `onadd`).
7. **Syntax ambiguities:**
   - **`#`:** it's both the list-length op and the comment marker. The Lucky example
     has `^TestDice : # 0 =` *and* trailing `# comment`s. I avoided inline comments
     entirely.
   - **`^Format` with several `%d`:** argument order isn't specified. I assumed the
     first `%d` takes the deepest arg (push order).
   - **Where attributes end** isn't stated. Is it a blank line, or the first line that
     isn't `key:`? Description lines like `Materials:` could collide.
   - **Expressions inside `{ … }`** (`{ { 1 8 "lvl" ^State 3 + } }`): I assumed these
     work.
8. **Attribute value lists are incomplete:**
   - `duration` lacks `7 days` and `30 days`.
   - `range` lacks `Special`.
   - `material` can't express several components or a partly consumed set.
   - Nothing says whether "Concentration, up to 1 minute" is just
     `duration: 1 min` + `C` (I assumed so).
9. **Tier floor for instantaneous utility spells, and whether the Concentration row
   counts as Track:** please state both explicitly.
10. **Self-target spells that aren't buffs** (Polymorph, Resilient Sphere): extend the
    "Cast on yourself?" rule to any creature-targeting spell where being the target
    changes your sheet.
11. **Absolute sets on resource stats** (TmpHP): clarify that the "deltas only" rule
    is about modifiers, not resources, or provide verbs.

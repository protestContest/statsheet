# Batch 10 authoring notes

48 files, 69 cards in total: 57 cards from the blank files, plus 12 companion effects I added (see "Invented companions" below).

## Per-card notes

### Unseen Servant
- The servant is a creature, so it isn't modeled. I gave it E so a "Spell (Unseen Servant)" row appears.
- The Bonus Action command is something the player does every turn. It could be a `bonusaction.list` offer, but that needs a companion effect and the file had none. I didn't add one because the offer would only be a reminder. The guide could say whether a reminder-only offer is worth inventing a companion for.

### Witch Bolt
- **attack.list shape.** The guide says an attack spell "answers `attack.list` with `{"spell" "Name"}`", while §10 says an offer is `{label action detail enabled}`. I wrote `{ { "Witch Bolt" { "spell" "Witch Bolt" } 0 1 } }`, but it could also be read as a bare record. A literal example would settle it.
- **Once per later turn.** "On each of your subsequent turns" needed a hand-made `used` flag: it starts at 1, `turn.start` clears it, and the offer's `enabled` reads it. `turn.start` only fires in combat mode, so outside combat the offer stays disabled after the first use. A built-in "once per turn" helper would help, such as an offer flag or a `pool [1] turn` reset.
- **Ending the spell.** The spell ends when the target is out of range or behind Total Cover. That's positioning, so it's prose.

### Wrathful Smite
- **Metadata from memory.** I'm not sure of the 2024 school (I used Necromancy) or whether it needs Concentration (I used none, 1 minute). The blank file gives no metadata.
- **Gating the offer.** The guide's smite pattern gates only on `AttackKind` melee. Wrathful Smite needs "melee weapon or Unarmed Strike", so I also excluded `AttackType "spell"`.
- **Once per roll.** I added an `^Applied` gate and set the mark only after `^Cast` returns a level ≥ 0, so a cancelled cast doesn't hide the offer. The pattern in the guide has no once-per-roll gate, so you can cast the smite twice on one roll.

### Aid (companion added)
- **No companion in the file.** The MaxHP change has to be reversible, so I added `=E Aid`.
- **Raising current HP.** There's no verb that raises current HP outside the healing pipeline (`^Heal` would be blocked by Chill Touch, which is wrong for Aid). I used `HP amt + "HP" ^SetStat`. The guide says "use deltas", but it's unclear whether `HP` is an ordinary stat for `^SetStat`.
- **Clamping HP on removal.** When Aid ends, current HP has to drop to the new maximum if it's above it. That's an absolute set (`MaxHP "HP" ^SetStat`), which the guide says "never" to do. Does the engine clamp HP to MaxHP itself? The guide should say.
- **Recasting.** Aid doesn't stack with itself. I used `onrefresh` to raise the amount to the larger cast. This worked well, and the hook is documented.
- **Expiry.** The 8-hour duration is approximated by `longrest.end: ^RemoveSelf`. The guide says durations aren't modeled, but rest-based expiry seemed like the intended tool.

### Alter Self
- **Choosing the option.** The option is a choice made at cast. An E row can't be given a variant, so onuse uses a `^Menu` and calls `variant "Alter Self" ^AddDependent` without E. The guide gives no pattern for "a self spell with a mode chosen at cast"; it should (Alter Self, Dragon's Breath and Enhance Ability all need it).
- **Natural Weapons attack.** I built an `^Attack` record by hand: `{ "weapon" 0 "INT" "melee" { 1 6 "Slashing" } }`. The guide only shows that shape as `^PickAttack`'s return value. It doesn't say whether the item can be 0, or how to make an unarmed attack with a custom die and ability.
- **Spellcasting ability.** "Your spellcasting ability modifier" is a number (`SpellMod`), but a record needs an ability name. I hard-coded "INT". A `SpellAbility` stat or context value would fix this.
- **Variant names.** I split Natural Weapons into three variants by damage type so the attack can be built from `^Variant`.
- **Swim Speed.** There's no stat for swim speed or water breathing, so they're prose.

### Animal Messenger
- **Row or no row.** The guide conflicts here. "Effects on other creatures: … no row needed" points one way; "Anything lasting must leave a row" points the other. The effect lasts 24 hours or more, so I set E.
- **Two-argument alerts.** I assumed `%d` placeholders consume arguments in push order (first pushed = first `%d`). The guide says only "consumed from the stack in order". Many of my alerts with two values depend on this: Blindness/Deafness, Hold Person, Dragon's Breath and Animal Messenger.

### Arcane Lock, Continual Flame, Magic Mouth, Magic Aura, Gentle Repose
- **Inconsistent example.** In the guide's tier table, Arcane Lock leaves a generic "Spell (Arcane Lock)" row. The policy table lists Arcane Lock under `many`, which needs an effect card. I used E (the generic row) and added no companion.
- **Open question.** What policy does a generic row have? Does a second cast make a second row? Every "until dispelled" spell cast on several objects needs `many`.

### Arcane Vigor
- **What `NumHitDie` means.** I assumed `NumHitDie` is the unexpended count and spent dice with `NumHitDie n - "NumHitDie" ^SetStat`. The guide lists it under HP but doesn't say whether it's "remaining" or "total", and gives no verb for spending Hit Dice.
- **Warning before casting.** I added a `cast.before` warning when you have no dice, so a slot isn't wasted.
- **Hook input type.** I assumed the `spell` input to `cast.before` is a name hash I can compare with `"Arcane Vigor" =`. The guide doesn't say.

### Augury
- **State on a spell.** Counting casts since the last Long Rest needs plain state on the spell card itself, which the guide never shows; I assumed it's allowed. I reset it with `longrest.end`.
- **The no-answer roll.** The cumulative no-answer chance is the DM's secret roll. I automated it as an alert, and the DM can overrule.

### Barkskin (companion added)
- **AC floor.** I used set-with-restore on `ACFloor`, as the guide says to. This breaks when two floors overlap and are removed out of order: the first remover restores a stale value. A floor should be a max over its sources (for example, `ACFloor` contributions per source).
- **Metadata.** 2024 Barkskin is a Bonus Action and not Concentration, which I took from memory.
- **Expiry.** The 1-hour duration ends on short and long rests.

### Blur
- **No hook for attacks against you.** Disadvantage applies to attack rolls made against you, and there's no hook for "you are attacked". The card is Track only.
- **Proposed hook.** Blur, Mirror Image, Shield and similar spells all need a hook like `attacked.before` (with a "Was it an attack roll?" shared question).

### Cloud of Daggers, Flaming Sphere, Moonbeam, Heat Metal (companions added)
- **Pattern used.** I followed the Cloudkill pattern: capture context plus level, then roll later.
- **Where the reroll lives.** Cloudkill puts the reroll in `action.list`. These spells deal damage on *other* creatures' turns (entering, or ending a turn in, the area), so I put the reroll in the effect's `onuse` (the Use entry, available any time). The move actions (Magic action or Bonus Action) are separate offers that roll only after a "moved into a creature?" confirm.
- **What the guide should say.** Repeated damage should go in `onuse`, with `action.list` kept for things that really are your action.
- **Once per turn per creature.** This stays with the table.
- **Lowercase names.** The headers are "Cloud Of Daggers" and "Crown Of Madness" (capital O), and I matched the companion names exactly. Their PHB names use a lowercase "of", so I also used lowercase in the alert texts.

### Cordon of Arrows (companion added)
- **Ammunition count.** Ammunition depends on the cast level, but a `pool` max is a live quote that can't read the cast level later. I used plain state set in `onadd`, plus `onedit` and a `viewdef`. A pool whose max is fixed at add time would be cleaner.
- **Rolling the damage.** The damage roll is made whatever the save result; the player dismisses it on a success. There's no "save-gated damage" helper.

### Crown of Madness, Detect Thoughts (companions added)
- **Ending a spell.** Both need to end the spell: when you don't maintain control, or when the probed target succeeds. The guide has no verb for "end this spell / end Concentration", so I used `"Concentration" ^RemoveEffect`. That relies on the Concentration effect being named "Concentration" (it is, per §8.3) and on there being only one. A documented `^EndSpell` or `^EndConcentration` would help.

### Darkvision (companion added)
- **No senses stat.** Darkvision has no stat, so the companion is a pure row with a `longrest.end` expiry.
- **Naming clash risk.** An "Darkvision" effect may sit alongside a species "Darkvision" feature. That's legal (identity is kind plus name) but confusing.

### Dragon's Breath, Enhance Ability
- **Same problem as Alter Self.** The choice is made at cast, so I passed it as a variant via `^Menu` and `^AddDependent`.
- **Enhance Ability variant names.** I used ability codes ("STR"…) so they compare directly with the `Ability` context key. The row will read "Enhance Ability (STR)". If full names are wanted, a code↔name mapping would need documenting.

### Enlarge/Reduce
- **Companion names.** The companions are named "Enlarge" and "Reduce", not the spell's name, so the E flag can't find them. onuse adds the chosen one itself. The guide should say E only matches a companion with exactly the spell's name, and what to do otherwise.
- **Reduce: −1d4.** There's no verb to subtract dice. I added a zero-dice group with a negative modifier (`0 0 -r 0 ^AddDice`, with r from `4 ^Rand`). That isn't documented and may not be valid (num 0, negative mod). It also isn't doubled on a crit, and the "minimum 1" clamp isn't enforced.
- **Stale description.** The blank's description for Reduce says "(manual)"; I left it unchanged even though the code now automates it.
- **Size.** There's no stat for size category.

### Invisibility
- **Which card holds the mechanics.** The description says "Advantage on attack rolls", but that's the Invisible *condition*. I used `0 "Invisible" ^AddDependent`, following the Paralyzed→Incapacitated pattern. I couldn't confirm that a condition card named "Invisible" exists, because this test forbids reading `res/`.
- **Ending it.** It ends in `roll.after` on Attack or Damage rolls, so the attack keeps the condition's Advantage, and in `cast.after`.
- **Hook order.** I'm relying on the order "announce (`cast.after`) → resolve" so that the row doesn't end itself during its own cast. The guide gives this order in §8.3, which was useful.
- **RemoveSelf in a hook.** It's unclear whether `^RemoveSelf` inside a hook stops the rest of that hook.

### Lesser Restoration
- I used `^Choose` with a disabled list built from `^HasEffect`, which worked well. The guide never shows a `^Choose` example, so the argument order (`title info labels disabled current`) had to be taken on trust.

### Magic Weapon
- **Which weapon.** A spell's onuse can't hand data, such as an item, to the effect it adds. There's no `^AddDependent` with initial state, and the effect's `onadd` can't ask (no menus in onadd). As a workaround, the effect asks "is this the weapon?" on the first weapon attack roll and stores the `Weapon` context instance; Edit clears it.
- **What would fix it.** Either `state value name ^AddDependentWith`, or permission for `^PickAttack` in onuse with the result passed through context.
- **Flat bonus.** I added the +N as a zero-dice group (`0 0 N 0 ^AddDice`). The guide doesn't document flat modifiers on a roll; it should, because Bless-style dice are the only example.

### Melf's Acid Arrow
- **Delayed damage.** It lands "at the end of the target's next turn". I rolled it immediately on a hit, with an alert saying when it applies, rather than inventing a one-turn companion.
- **Half damage on a miss.** The app rolls the initial damage and the player halves it. There's no "half" helper for `^DamageRoll`.

### Mirror Image (companion added)
- **No hook for being hit.** This is the hardest card in the batch. There's no event for "a creature hits you with an attack roll". I used `damage.before`, which confirms on *every* damage entry whether it came from an attack roll that hit. That's noisy for falls, ongoing damage and so on. An "attack" flag on incoming damage (like the unpreventable and ignore-resistance flags) would remove the question.
- **Hidden dice.** I rolled the d6s privately with `^Rand` and reported the result in an alert. The table doesn't see the dice, which goes against "player judges". A roll dialog that returns individual dice would help; `^RollPool` returns only a total.
- **RemoveSelf in damage.before.** I couldn't remove Self there, because the hook still has to return a delta and `onremove` is the "last word". I clean up in `damage.after` instead, which may not fire when the damage was fully cancelled, with `combat.end` as a fallback.
- **Two cancelling hooks.** It's unclear what happens when two `damage.before` deltas both cancel the damage, for example resistance halving it and Mirror Image negating all of it. The guide should state the clamp.

### Pass without Trace
- I chose a `Stealth` stat delta (onadd and onremove) over `roll.before` adding +10. Both seem valid. The guide could say which to prefer for flat skill bonuses; I'd expect the stat, because it shows on the sheet.

### Find Steed
- **E on an instantaneous spell.** The duration is instantaneous, but the steed lasts, so I set E to get a row. It's unclear whether E on an "Inst" spell is allowed or sensible.
- **Recasting.** "Recasting replaces the steed" depends on the generic row's policy, which is unknown (see Arcane Lock).

### Levitate
- If you levitate yourself, you effectively can't walk (`CantWalk`). Detecting that needs a self/other confirm and a companion, so I left it as prose.

### Pure-prose spells (no code)
- Find Traps, Locate Animals or Plants, Misty Step, Beast Sense, Darkness and Locate Object have no code.
- **Tier question.** The guide says every card must reach at least Track, but an instantaneous spell with no lasting effect has nothing to track. The guide should say that's acceptable.

## Invented companions

I added 12 `=E` cards that the blank files didn't have:
- Aid
- Barkskin
- Cloud Of Daggers
- Cordon of Arrows
- Crown Of Madness
- Darkvision
- Detect Thoughts
- Flame Blade
- Flaming Sphere
- Heat Metal
- Mirror Image
- Moonbeam

Each one is needed to reach Assist or Automate: reversible stat changes, later damage rolls, counting, or turn-start reminders. The guide's patterns (Mage Armor, Cloudkill) clearly expect companions, but it never says whether an author may add a card that isn't in the source list. If the test intended "author only the given headers", most of these spells drop to Track or a single at-cast Assist.

## General

1. **`#` is ambiguous.** It's both the comment marker and the list-length op, and the guide's examples use trailing `# comment` after code (`… ] ?    # only on saves`). I put every comment on its own line at column 0, between attributes. The guide should state the rule for trailing comments, and whether a `#` line may sit between continuation lines.
2. **Descriptions can look like attributes.** Several original effect descriptions start with `Word:` ("Invisible: …", "Enlarged: …", "Reduced: …") and could parse as attributes. Augury's description has lines like "Weal: Good". The guide should say how the parser decides where the description starts (a blank line?). I always put a blank line before the description.
3. **No way to end a spell or Concentration** from card code (Crown of Madness, Detect Thoughts, Witch Bolt). I used `"Concentration" ^RemoveEffect`.
4. **No hook for incoming attacks.** Blur, Mirror Image, and likely Shield, need an `attacked` hook or an "attack" flag on incoming damage.
5. **A spell can't pass data to its effect,** beyond the variant and `CastLevel` (Magic Weapon's item, Cordon's count, Aid's amount). An `^AddDependent` variant that takes initial state would help.
6. **"Choose a mode at cast" for self or touch spells** needs a documented pattern: Menu in onuse, then `variant name ^AddDependent`, without E. This came up in Alter Self, Dragon's Breath, Enhance Ability and Enlarge/Reduce.
7. **Flat modifiers and subtracting dice** in an open roll aren't documented. I assumed `0 0 N 0 ^AddDice` and a negative mod.
8. **Format argument order** with several `%d` placeholders is unspecified.
9. **Missing stats:** senses (Darkvision), swim and fly speeds, size category, and the spellcasting ability *name*.
10. **Generic "Spell (Name)" rows:** their policy, whether E is allowed on Inst spells, and how they relate to the `many` example (Arcane Lock) are unclear.
11. **Repeated damage location.** The guide should recommend the effect's `onuse` for damage that recurs on others' turns, and `action.list`/`bonusaction.list` only for your own actions. The Cloudkill example uses `action.list`, which reads as "only on your turn".
12. **Expiry by rests** (1 hr → short or long rest, 8 hr → long rest) is a useful heuristic. The guide could endorse it, or say not to, to keep authors consistent.
13. **`HP` and `NumHitDie` semantics:** whether they can be set as deltas, whether the engine clamps HP to MaxHP, and whether `NumHitDie` is the remaining count.
14. **Once-per-turn offers** need a hand-rolled flag and `turn.start`, which only works in combat. A built-in once-per-turn gate would help (Witch Bolt; also Sneak-Attack-like features).
15. **Spell metadata.** The blank files carry no level, school, time, range, duration or components. The 2024 changes (Barkskin, Blindness/Deafness, Enthrall and smites dropping Concentration; Flaming Sphere's school) are easy to get wrong from memory.

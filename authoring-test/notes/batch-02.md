# Batch 02 notes

48 files, 49 cards (48 features plus one companion effect, `=E Nimble`, in boon-of-speed.txt).

## Per-card issues

### Ability Score Increase (40 of the 48 cards)
- **Problem:** almost every feat says "+1 to one of {X, Y[, Z]}, max 20 (or 30)". No state type does this. `choice` sets a flag to 1, which is useless for ability scores. `bump` is the background +2/+1 or +1/+1/+1 picker.
- **What I did:** a `setup` row that picks with `^Menu`, applies a +1 delta, and remembers the ability in a plain slot (`asi`). Re-running the row reverts the earlier pick first. It refuses (alerts, returns 0) if the score is already at the cap. `onremove` reverts the delta.
- **Fixed-ability feats** (Actor CHA, Crossbow Expert DEX, Defensive Duelist DEX, Durable CON, GWM/Heavily Armored/HAM STR, Keen Mind INT): a silent `onadd` delta, skipped at the cap, plus a flag so `onremove` only reverts what was applied.
- **Cost:** about 7 lines of identical code per card. The same code would also have to go in `onedit` if setup rows aren't reachable from Edit. The guide doesn't say whether they are, and there's no way to share code between `setup`, `onedit` and `onremove`. I didn't add `onedit`.
- **Needed:** a state type such as `asi: increase 1 {"STR" "DEX"} 20`, with picker, apply, revert, cap and Edit handled by the engine. The same goes for the ASI feat's "+2 to one or +1 to two".

### Ability Score Improvement
- **Problem:** "+2 to one or +1 to two, max 20" doesn't match `bump`.
- **What I did:** two "+1" setup rows (`asi1`, `asi2`). Picking the same ability twice gives +2, and each row checks the cap against the current score.
- `policy: many` for Repeatable. The guide's table says "repeatable feats" use `many`, but section 5 frames policy as "mostly effects". I assumed it applies to features.

### Boon of Fate
- **Problem 1:** a penalty of 2d4 can't be added as dice; `^AddDice` has no negative dice.
- **What I did:** the penalty is rolled with `^Rand` and added as a negative flat modifier (`0 0 -n 0 ^AddDice`). That flat-modifier form is my guess; the guide never says how to add a flat +N or -N to a roll.
- **Problem 2:** "until you roll Initiative". I assumed `combat.start` is the Initiative roll and refill with `^Restore`. Whether `^Restore` clamps to the max is unspecified, so I guarded it.
- Other creatures' tests: a Use that spends the benefit and rolls 2d4 with `^RollPool`.

### Boon of Fortitude
- The text says "spend **a number of** Hit Point Dice" without the number, so the player enters it (`^AskNumber`).
- There's no verb to spend Hit Dice, so I lowered `NumHitDie` directly. The guide doesn't say whether `NumHitDie` is dice remaining or the total.
- Reaction use isn't tracked anywhere in the model.

### Boon of Irresistible Offense
- Overcome Defenses affects other creatures, so it's a modal `^Alert` on every Bludgeoning/Piercing/Slashing damage roll. That's noisy; a non-modal roll annotation would be better.
- Overwhelming Strike triggers on "roll a 20", but the app only has a Crit flag, which can also come from a Paralyzed target. I made it an offer instead of automatic.
- I assumed the `Crit` flag and `DamageType` are visible on the damage roll.

### Boon of Recovery
- Draw From the Well: there's no hook for "regained HP from Hit Point Dice", and no way to change the engine's own Hit Dice roll.
- **What I did:** a separate `shortrest.rows` row that spends N dice and heals N × (HitDieType + ModCON). The player has to remember to use it instead of the engine's row.
- **Needed:** a `hitdice.roll` hook, or a context key on the heal roll (e.g. `HitDice` = 1) so `roll.after` can maximize the dice.

### Boon of Skill
- "Proficiency in all skills" while only clearing on removal the flags this card set (guide section 4) needed an 18-iteration loop with a bitmask in plain state.
- It works, but it's the hardest code in the batch to check.
- **Needed:** a "grant fixed flags" slot type (like `choice`, but with no picking) that remembers what it set: `profs: grant {"Acrobatics" …} "*Prof"`.

### Boon of Speed
- There's no hook for taking the Dash or Disengage action; they're checklist choices.
- **What I did:** added an Action-list offer "Dash (Nimble)" that adds a companion `=E Nimble` effect, and a Bonus-Action offer "Disengage" that only reminds.
- I invented the effect name "Nimble"; it has to be unique across the ROM.
- The Shield example in the guide writes `turn.start: "Shield" ^RemoveSelf`, but the verb table shows `^RemoveSelf` taking no arguments. I used `^RemoveSelf` with no argument.

### Boon of Spell Recall
- Fits well: `cast.after` gives the slot level, and I refund by decrementing `LnSlotsUsed` (looked up through a list of names).
- I rolled the d4 privately (`^Rand`) to avoid a dialog on every cast, and alert only on a match.

### Boon of the Night Spirit
- Lighting isn't modeled, so Shadowy Form asks (`^Confirm`) on every non-Psychic/Radiant damage. That's a lot of prompts.
- "Ends after you take an action, Bonus Action or Reaction" has no hook. I only end it on `cast.after` (casting covers most of a wizard's actions); attacks and other actions don't end it.
- **Needed:** an `action.taken` hook (kind: Action, Bonus Action or Reaction).

### Boon of Truesight / Blind Fighting
- Senses have no stat; the feature row is the only tracking.
- Blind Fighting: while Blinded, attack rolls get Disadvantage, but no verb clears a flag. I only alert.
- **Needed:** `^ClearFlag`, or a way to cancel another card's Advantage/Disadvantage.

### All Fighting Styles: prerequisite
- "Fighting Style feature" is a feature a wizard never has. I wrote `prereq: "Fighting Style" ^Granted`.
- The guide doesn't say whether `prereq` = 0 blocks the feat or only warns ("the player judges"), or how to name another class's feature.

### Archery, Dueling, Great Weapon Fighting, Thrown Weapon Fighting, Two-Weapon Fighting, Great Weapon Master, Dual Wielder, Crossbow Expert, Defensive Duelist
- **Problem:** no way to read weapon properties (Ranged vs thrown, Light, Heavy, Finesse, Two-Handed, Versatile, Thrown) or what's in each hand. `"Weapon" ^Context` gives the item instance, but nothing reads its `weapon:` data.
- **Workarounds:**
  - Archery: automatic on any ranged weapon attack, so it over-applies to a thrown Dagger.
  - Dueling, Thrown Weapon Fighting, TWF and Heavy Weapon Mastery: optional offers.
  - GWF: a Confirm on every melee weapon damage roll, then `roll.after` behind a mark.
- **Needed:** `item "heavy" ^WeaponHas` (or a `WeaponProps` context bitmask), and ideally "held two-handed" for Versatile.

### Defense and Medium Armor Master
- There's no armor-category stat. Defense uses `WearingArmor` (fine).
- MAM has to recognize *medium* armor by "ArmorDexCap = 2", and HAM recognizes *heavy* by "ArmorDexCap = 0". Both are heuristics.
- I re-sync on `onadd` / `equip.after` (and `levelup.after` for MAM).
- I assumed armor feeds the formula part of `ArmorDexCap`, so my delta survives equip changes. If equipping armor *sets* the stat outright, these break.
- **Needed:** an `ArmorType` stat (0 none, 1 light, 2 medium, 3 heavy), or `WearingLight/Medium/HeavyArmor` counters.

### Heavy Armor Master
- The rules text given differs from the 2024 PHB: it adds "Resistance to B/P/S from nonmagical weapons" on top of the PB reduction. I followed the text as given.
- `damage.before` has no information on whether the damage came from a hit or a magic weapon, so a 3-way `^Menu` asks.
- **Needed:** damage-entry flags (hit / weapon / magical) as context.

### Interception, Protection, Defensive Duelist (Parry)
- Reactions to attacks against you or others have no hook ("you are attacked / hit"), so these are always-available Reaction-list offers that roll or remind.
- Parry ideally needs an "incoming attack total" to say whether it misses.

### Unarmed Fighting
- I added two `attack.list` entries (d6, d8) built from `{"weapon" 0 "STR" "melee" {1 6 "Bludgeoning"}}`. The guide doesn't say whether item 0 is allowed in that record.
- The built-in "Unarmed Strike" (1 + STR) remains alongside them; there's no way to modify the built-in entry's damage.
- "Grappled by you" isn't tracked, so I ask at every turn start in combat. That's annoying for a wizard who never grapples.
- **Needed:** a Grappling state (Grapple attack → effect).

### Blessed Warrior / Druidic Warrior
- Spells have no class-list attribute, so the picker can only filter to cantrips.
- The `^PickSpell` filter format and its cancel return value aren't documented. I assumed a predicate quote `spell -- 0/1`, and 0 for cancel.
- "Wisdom is your spellcasting ability for them": there's no per-spell casting ability. `cast.before` alerts the Wisdom-based attack and DC instead.
- The level-up replacement is a `levelup.rows` row with empty slots. I don't know when a row with no slots counts as done.

### Fey Touched
- Same per-spell casting-ability gap.
- `spells.prepared` for a spell that isn't in the spellbook: section 5 mentions "claimed" spells but never explains them. I didn't `^LearnSpell` it, since feat spells don't belong in the wizard's spellbook.
- The free casts use two long-rest pools and `cast.methods`, which fits well.

### Elemental Adept
- Repeatable with a different type: `variants` plus the default `unique` policy keys on (name, variant).
- But the variant is set *after* the add (in setup), so picking a type another instance already has isn't caught. Nothing in the guide says what `^SetVariant` does on a collision.
- `DamageType` is the primary group's type, so on mixed spells (Ice Storm) all dice get 1→2. There's no per-group type reader (`^DieGroup` gives the group index, but nothing gives the group's type).

### Keen Mind
- Memory ("you can give yourself Advantage until the end of your next rest") is always beneficial and renews every rest, so it's effectively permanent after the first rest. I made it automatic, with an `onedit` toggle.
- Study and Search (Observant) aren't actions the app knows, so I used Bonus-Action offers that open a skill menu and `^CheckRoll`.

### Charger, Crusher, Grappler, Great Weapon Master, Mage Slayer, Piercer: once per turn
- There's no "turn" pool reset, so each uses a plain flag reset by `turn.start` and `combat.end`.
- Outside combat `turn.start` never fires, so the flag only resets at the end of combat.
- **Needed:** `pool [1] turn`.

### Piercer
- Perforate adds one die of the first die's size in `roll.before` on a Crit. I don't know whether dice added in `roll.before` get doubled by Crit (here they shouldn't be), or whether the dice exist yet in `roll.before`.

### Poisoner
- Doses are a short-rest pool of PB. The real rule lets doses accumulate across rests and requires the kit.
- The coating carries to the next weapon damage roll in plain state, with an `onedit` toggle.

### Chef
- Replenishing Meal's extra 1d8 applies only to creatures that spent a Hit Die. That isn't checkable (same Hit Dice hook gap), so it's a short-rest row that rolls one heal.
- I don't know if the row can be pressed again for each creature.

### Inspiring Leader
- Uses `onuse` plus an `action.list` offer with identical code, because there's no way to reference the card's Use from an offer.
- Same duplication in Durable, Boon of Recovery and Poisoner.

### Athlete
- Climb Speed has no stat; standing up from Prone is a `turn.start` reminder while Prone.

## General

**Recurring problems (by frequency)**

1. **"+1 to an ability of your choice" has no slot type.** This is the biggest issue: 40 of 48 cards, each with a hand-written menu, apply, revert and cap block.
2. **No code reuse.** `setup` / `onedit` / `onremove` / `onuse` / list offers often need the same code. A card-local named quote (e.g. `def: { name: [ … ] }` called with `"name" ^Call`), or "offer action = the card's Use", would remove most duplication.
3. **Weapon properties and hands are unreadable.** This affects 9 cards. Most "mandatory" weapon bonuses had to become offers.
4. **Armor category is unreadable.** Hence the `ArmorDexCap` heuristics.
5. **No once-per-turn pool reset.**
6. **Missing hooks:**
   - standard action taken (Dash, Disengage, Search, Study; "after you take an action / Bonus Action / Reaction");
   - attacked or hit by an attack;
   - Hit Point Dice spent;
   - Initiative rolled (I assumed it's `combat.start`).
7. **"Mandatory, but the condition is unknown to the app"** (disguised, holding one-handed, target grappled, in dim light). The guide says mandatory goes in `roll.before`, but a Confirm on every roll is heavy. I used Confirm when the condition is about me and the roll type is rare (Actor, GWF, Night Spirit), and offers when it's about the target (Grappler, Mounted Combatant, Dueling). The guide should prescribe one rule.
8. **Alert fatigue.** Reminders on every damage roll of a type (Irresistible Offense, Elemental Adept). A non-modal annotation shown in the roll dialog (e.g. `text ^Note`) would fit "remind at the moment" better.

**Missing or unclear verbs**
- **Flat modifiers:** how to add a flat +N / -N to a roll (I assumed `0 0 N type ^AddDice`).
- `^ClearFlag`.
- A Hit Dice spend verb.
- A weapon-property reader.
- A per-spell casting ability.
- `^PickSpell` filter format and cancel value.
- `^Choose`'s `disabled` argument format.
- Whether `^Menu` accepts string hashes as labels (I assumed so).
- `^Restore` above max.
- What `^Resist` does with its type in `damage.before` (whether it halves `amount` before or after my delta).

**Confusing parts of the guide**
- **`#` is both the comment marker and the list-length op.** Section 3 and the Cloudkill pattern show trailing `# comments` after code, while the Lucky example uses `: #` as an op. I only used full-line comments at column 0.
- **`^RemoveSelf`** takes an argument in the Shield example but not in the verb table.
- **`^Format` / `^Alert` with several `%d`:** "consumed from the stack in order" is ambiguous (deepest first, or top first?). I assumed the first pushed fills the first `%d`.
- **Context visibility:** the table says `AttackType`, `AttackKind` and `Ability` are set by "attacks". It isn't explicit that a damage roll inside an attack sees them, though the "inner flows see outer fields" sentence suggests so. Many cards rely on it.
- **Hash comparisons:** the guide's own patterns test hash presence with `0 >` (`"Spell" ^Context 0 > &`). If hashes can be negative 32-bit values that's wrong, so I used `0 = 0 =`. Please say whether hashes are always positive.
- **Checklist rows with no slots:** when do they count as checked, and can they be re-run? Same question for re-running `setup` rows.
- **`prereq`:** does 0 block or warn? How should a prerequisite on another class's feature (Fighting Style) be written?
- **`policy`** for features (repeatable feats) is only implied by the "Use for" column.

**Suggestions**
- Add slot types `increase N {opts} cap` and `grant {opts} "pattern"`.
- Add `pool … turn`.
- Add an `ArmorType` stat.
- Add a weapon-property reader.
- Add `action.taken` and `attack.incoming` hooks.
- Add a `HitDice` context key on Hit-Dice heal rolls.
- Add card-local named quotes.
- Add a "feats" section to the patterns: ASI, fixed proficiency with revert-only-if-set, once-per-turn offer, Bonus-Action offer that runs `^PickAttack`.

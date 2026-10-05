# Batch 08 notes

48 files, 58 cards (48 from the blanks plus 8 companion effects I added: Dancing Lights,
Friends, Mage Hand, Produce Flame, Shillelagh, Thaumaturgy, Armor of Agathys, Compelled Duel;
Guidance and Resistance already had effects in their blanks).

## Per-card issues

### Guide examples that break their own stack contracts (affected every spell)
- **Fire Bolt** example in 8.3 (`"Fire Bolt" CantripBonus 10 0 "Fire" ^SpellAttack _`) leaves the
  `level` input on the stack, but `onuse` for spells is `level --`. I start every cantrip
  `onuse` with `_`. The Fireball example handles it correctly with `( … )`.
- **Shield** example in section 2: `onuse: _ "Shield" ^AddDependent` passes no variant (the verb is
  `variant name ^AddDependent`), and `turn.start: "Shield" ^RemoveSelf` leaves a stray string
  (`^RemoveSelf` takes no arguments). Either the examples are wrong or the verb signatures are.
  An author copying the examples will fail the linter or misunderstand the verbs.

### Whip
- Mastery: Slow has nowhere to go. There's no `mastery` property in the `weapon:` grammar. I
  left it as a comment-only prose rule (a Wizard has no Weapon Mastery, so it's harmless).

### Attack cantrips (Fire Bolt, Chill Touch, Poison Spray, Ray of Frost, Shocking Grasp, Starry Wisp, Thorn Whip, Eldritch Blast, Sorcerous Burst, True Strike) and Chromatic Orb
- The offer shape in `attack.list` isn't clear. Section 8.2 says the action "is … a spell record
  `{"spell" "Name"}`", so I wrote `{ { "Fire Bolt" { "spell" "Fire Bolt" } } }` (label + record
  as action). A full worked example would help.
- `attack.list, prepared:` on **cantrips**: are cantrips "prepared"? Section 5 says spells have a
  "prepared" window, but cantrips are always ready. If cantrips never count as prepared, every
  cantrip attack would vanish from the list. The guide should say.
- Should **save-based** damage spells (Acid Splash, Sacred Flame, Toll the Dead…) appear in the
  attack list too? The guide only says "attack-spell cards". I left them out (they appear in the
  action list via `time:`).
- On-hit riders on other creatures (Ray of Frost speed, Shocking Grasp no-OA, Starry Wisp,
  Thorn Whip pull, Chill Touch no-healing) are an `^Alert` gated on `verdict 0 >`. That works.
- **Chill Touch:** the guide's `heal.before` row lists "Chill Touch" as a use. That only makes
  sense for a Chill Touch *effect on you* (an enemy cast it at you). No such effect card is in
  this file, and I didn't invent one. Either remove the mention or say which card should hold it.

### Eldritch Blast
- Multiple beams = a loop over `CantripBonus` (it happens to equal the beam count). Writing the
  loop raised a question the guide doesn't answer: **does `$` inside a guard's quote restart the
  guard quote or the loop quote?** ("the enclosing quote" is ambiguous when the guard quote is
  nested). I arranged every loop so `$` sits directly in the loop quote, never inside a guard.
  The guide should say which, and give a canonical counted-loop example. The idioms table has
  max/min but no "repeat n times".

### Sorcerous Burst
- Exploding dice need to add dice inside `roll.after`. The guide covers rerolls there
  (`^Rand` + `^SetDie`) but not **adding** dice. I used `1 8 0 type ^AddDice`, then assumed the
  new die is index `^DieCount 1 -` and set its value privately. Both assumptions need to be
  confirmed: does `^AddDice` work in `roll.after`, and is the new die appended last?
- When is the first `roll.after`? The guide says "after every roll step", but it doesn't say
  whether opening a roll counts as a step with unrolled dice. I gated on `0 ^DieValue 0 =`.
- I used a mark (`"BurstExplode" ^SetApplied`) to run once per roll, and plain `state` slots
  as scratch variables (the stack-only loop gets unreadable fast). The guide says plain state
  needs `onedit`, but that doesn't fit scratch counters. It should allow scratch state, or the
  language needs locals.
- Damage type choice via `^Menu` over a literal list of hashes, then `@`. That works, but
  there's no "pick a damage type" helper, and this menu recurs (Chromatic Orb, Resistance).

### Chromatic Orb
- Leaps depend on the **damage dice** of the hit, but `^SpellAttack` rolls damage internally and
  only returns a verdict. So the detection lives in a `roll.after` hook on the spell's damage roll
  that writes a `leap` flag into state, and `onuse` reads it after `^SpellAttack` returns. That
  relies on (a) the damage roll finishing before `^SpellAttack` returns and (b) state written in a
  hook being visible to the still-running `onuse`. Neither is documented.
- Duplicate detection needs a "seen" array. I stored a fresh `{ 0 … }` list id in state. List
  lifetime and garbage collection aren't documented. Can a list id outlive the code that made it?
- "A creature can be targeted only once" stays prose in the confirm text.
- `material: 50` for the diamond (not consumed).

### True Strike / Shillelagh
- Both need "attack with a weapon but use the spellcasting ability, a different die, an optional
  damage type". The only route I found is to edit the record returned by `"weapon" ^PickAttack`
  (`{"weapon" item ability kind {num die type}}`) with `!` and call `^Attack`. Unclear whether:
  the ability field takes `"INT"` (string hash) or something else; whether that ability drives
  **both** the attack and damage modifiers; whether mutating the returned record is allowed;
  and the field indices (I assumed 0-based with the layout as printed).
- "Your spellcasting ability" is hard-coded `"INT"`. There's `SpellMod` but no stat or key that
  names the spellcasting ability. Fine for a Wizard-only app, but worth a line in the guide.
- **Shillelagh**: can't restrict `^PickAttack` to Club/Quarterstaff (no item-name reader). The
  ordinary weapon attack entry is unaffected; the effect adds a separate "Shillelagh" attack.
  "Let go of the weapon" → `equip.after` confirm on any unequip (no way to know it's *that* weapon
  without storing the item instance; storing it would need the pick at cast time).
- **True Strike** extra Radiant dice: `roll.before` on Damage gated on `"Spell" ^Context`. I used
  the default (assigned) scope, not `prepared`, so the hook still applies however the spell is
  cast (e.g. a scroll). The guide says spell hooks are "almost always prepared". Gating on the
  spell's own context is a case where `prepared` is wrong. Worth stating.

### Guidance
- **The blank's effect description contradicts the spell text.** The effect says "Add 1d4 to one
  ability check; the spell then ends" (2014 wording), but the 2024 spell text says every check with
  the chosen skill until the spell ends. I implemented the spell text and kept the description
  unchanged as instructed, with a comment.
- **Skill identifiers:** the `Skill` context key holds "skill name (`"Stealth"`)", but for
  two-word skills it's unclear whether that's `"Animal Handling"` or `"AnimalHandling"`. I used the
  stat spelling (it's what `choice … "*Prof"` patterns need), but then the `^Menu` shows
  "AnimalHandling"/"SleightOfHand" to the player. The guide should define the canonical skill
  hashes, and ideally provide a skill picker.
- Gating on the variant: `^Variant 0 >` would be wrong because string hashes are 32-bit and may
  be negative. I used `^Variant 0 = 0 =`. The guide should warn that hashes can be negative.

### Resistance
- **Name collision:** section 5 refers to a generic damage-resistance effect added with
  `"Fire" "Resistance" ^AddEffect`. This file defines `=E Resistance` (the cantrip's 1d4
  reduction). Identity is (kind, name), so these can't both exist. One must be renamed (e.g. the
  generic one "Resistant", or the companion "Resistance (spell)", but then the E-flag
  companion-by-name rule wouldn't find it). I kept the blank's header and flagged it here.
- "Once per turn" counts every creature's turn, but the app only knows your turns. A
  `turn.start` reset would be wrong during enemy turns, so I made the reduction a confirm each
  time matching damage arrives (Assist). The 1d4 is rolled visibly with `^RollPool` and clamped
  to the damage amount.

### Friends / Compelled Duel
- Both end on things *you* do (attack, deal damage, force a save, cast on another enemy, end turn
  far away). I added companion effects with `roll.before` (Attack/Damage) and `cast.after` confirms.
  `cast.after` fires for **every** spell, and the app can't tell whether a spell forces a save or
  whom it targets, so the confirm is noisy. A spell attribute for "forces a save" (or a context key
  on the cast) would let these gate properly.
- Neither save outcome is known to the app. If the target succeeds, the player has to remove
  the Concentration by hand.

### Blade Ward
- The whole effect modifies attacks **against you**, which the app never rolls. No hook exists
  for "you are attacked" (only `damage.*` after the hit). Track only (generic row via `CE`).
  An "incoming attack" flow (enter attacker's roll → `defense.before` → hit/miss) would also serve
  Shield, Blur, Mirror Image, Armor of Agathys, Dodge.

### Armor of Agathys
- Same missing "attacked by a melee attack" event. I reminded on every `damage.after` ("if a
  melee attack hit you, the attacker takes N Cold"), which also fires for falls, spells, etc.
- Temp HP granted in the effect's `onadd`, so it doesn't depend on whether the spell's `onuse` or
  the E-row is created first. The guide doesn't specify that order ("resolve (the spell's onuse,
  its effect row, Concentration)").
- Assumed the effect's `onadd` sees `CastLevel` in context (it's created during the cast's
  resolve). The guide only shows this implicitly in the Cloudkill pattern.
- Recast → `onrefresh` re-grants. Plain `lvl` state → `onedit` via `^AskNumber`.

### Thaumaturgy
- Up to three 1-minute effects: one effect card with variants, `unique` policy per variant. Only
  Booming Voice has mechanics (Advantage on Intimidation checks). The menu order puts the
  instantaneous options last so a single `> 3` guard skips their rows.

### Prestidigitation / Druidcraft / Elementalism / Mending / Message / Spare the Dying
- No code. "Every card must reach at least Track" doesn't fit instantaneous narrative spells.
  There's nothing to track. Prestidigitation's 1-hour cosmetic effects and "three at a time" cap
  could get a row, but only through a variant companion effect for no mechanical gain. The guide
  should say explicitly that instantaneous/narrative spells with no lasting consequence need no
  code (attributes only).

### Light / Minor Illusion / Mage Hand / Produce Flame ("ends if you cast it again")
- With the generic "Spell (Name)" row, the guide doesn't say what happens on a second cast (a
  second row? refresh?). With a companion effect, `unique` means a re-add does nothing, which is
  close enough. A one-liner on the generic row's policy would help.
- Minor Illusion's Study DC is only shown at cast time because a generic row can't display
  anything. A way to give a generic row a detail string (e.g. the DC) without writing a
  companion card would help many "effect on the world" spells.

### Produce Flame / Dancing Lights / Mage Hand
- Effects that give a later action (hurl flame, move lights, control hand) need a companion
  effect with `attack.list` / `bonusaction.list` / `action.list`. The generic E row can't hold
  hooks. For Produce Flame I captured the cast context so the later hurl still counts as the
  spell (Cloudkill pattern). Worked fine.

### Bless
- Bless can include you. The guide's pattern section shows `=E Bless`, but this file has no Bless
  effect, so I assumed it lives elsewhere (it's also needed when someone else blesses you) and
  just `0 "Bless" ^AddDependent`. The guide should say where shared spell effects live
  (spell file vs. Effects folder). Otherwise authors either duplicate identities or reference
  cards that don't exist.

### Animal Friendship / Charm Person / Command / Bane (effects on others)
- Guide: "Effects on other creatures: remind with the DC; no row needed unless you must track
  something." vs. section 1: "Anything lasting must leave a row." For 24-hr / 1-hr charms
  (Animal Friendship, Charm Person) I set `E` for a tracking row. For Command (instant) I didn't.
  Bane has Concentration anyway. Clarify which wins.
- Two-argument `^Alert`s (`targets DC "… %d … %d"`): "consumed from the stack in order" is
  ambiguous. Is the first `%d` the deepest arg (first pushed) or the top? I assumed first pushed =
  first placeholder.

## General

**Recurring problems**
1. **Guide examples violate contracts** (Fire Bolt leaves `level`; Shield's `^AddDependent` lacks a
   variant and `^RemoveSelf` gets a stray string). The examples are where authors copy from, so
   they should all pass the linter.
2. **No "incoming attack" flow.** Anything that reacts to being attacked (Blade Ward, Armor of
   Agathys, and outside this batch Shield, Mirror Image, Blur…) is reduced to Track or a noisy
   reminder on `damage.after`.
3. **Weapon-attack modification** (True Strike, Shillelagh) depends on editing the undocumented
   `^PickAttack` record. A documented way to make "a weapon attack with these overrides"
   (ability, die, type, extra dice) is needed.
4. **Unclear engine sequencing:** order of `onuse` vs. effect row at resolve; whether `^SpellAttack`
   finishes its damage roll (and its hooks) before returning; whether `^AddDice` works in
   `roll.after` and where the new die lands; when the first `roll.after` fires.
5. **Pickers:** skill, damage type and ability-score pickers recur. Each card reinvents
   `{ … } : ^Menu : 0 < [ _ _ ] ? @`. Built-in `^PickSkill` / `^PickDamageType` would remove
   boilerplate and settle the skill-hash spelling.
6. **Scratch variables:** non-trivial loops (exploding dice, duplicate detection) are only
   writable with plain `state` as variables, which conflicts with "plain state must stay
   correctable". Allow scratch state explicitly, or add locals.

**Missing verbs/hooks/keys**
- An incoming attack hook (`attacked.before/after`, with melee/ranged and hit info).
- `^PickSkill`, `^PickDamageType`; a canonical list of skill hashes.
- A key or attribute telling whether the current cast forces a save, and on whom (for Friends,
  Compelled Duel).
- An item-name reader or a filter for `^PickAttack` (Shillelagh: Club/Quarterstaff).
- A `mastery` weapon property (even if unused by a Wizard).
- A detail string on the generic "Spell (Name)" row.

**Confusing parts of the guide**
- `$` semantics inside nested quotes, and no counted-loop idiom.
- `%d` argument order with several arguments.
- `prepared` scope for cantrips, and when to prefer the default scope for spell hooks gated on
  `"Spell" ^Context`.
- The `attack.list` offer shape with a spell record (only described in prose).
- "Every card must reach at least Track" vs. instantaneous narrative spells, and "no row needed"
  vs. "anything lasting must leave a row" for effects on others.
- The `=E Resistance` identity clash with the generic damage-type resistance effect.
- Hash signedness (`0 >` on a hash is a trap).

**Suggestions**
- Add three full worked examples: an attack cantrip (with `attack.list` and `_` for level), a
  multi-attack loop (Eldritch Blast / Scorching Ray), and a weapon-override spell (True Strike).
- Document the resolve order and the `^SpellAttack` → damage roll → return sequence.
- State where companion effects live, and how shared effects (Bless, Bane, Resistance) are named
  so spell companions and generic effects don't collide.

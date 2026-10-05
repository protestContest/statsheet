# Batch 09 notes (level-1 spells, Create or Destroy Water … Thunderwave)

48 files, 68 cards: 52 from the blank files, plus 16 companion cards I added:
=E Detect Magic, Divine Favor, Ensnaring Strike, Expeditious Retreat, Faerie Fire,
Feather Fall, Find Familiar, Heroism, Hex, Hunter's Mark, Jump, Sanctuary, Searing
Smite, Shield of Faith, Silent Image; =I Goodberry.

## Per-card issues

**Shield (spell + effect)**: the guide's own example has bugs.
- `onuse: _ "Shield" ^AddDependent` is missing the variant (`^AddDependent` is
  `variant name`). It should be `_ 0 "Shield" ^AddDependent`.
- `=E Shield` uses `ac: 5`, which isn't in the attribute reference (section 11). I used
  `ACBonus` deltas in onadd/onremove, as section 4 says.
- `turn.start: "Shield" ^RemoveSelf` leaves a stray hash on the stack (`^RemoveSelf`
  takes no arguments), so it breaks the `--` contract.
- It also contradicts section 8.3: a self-only buff should "set E and give the companion
  effect the mechanics", but the example uses onuse/AddDependent and no E. I used E.
- Trigger: there's no "you are hit / you are targeted" event. I used
  `damage.before, prepared` (in combat only) to offer the cast. If the player says the
  attack now misses, it returns `-amount`. Open questions:
  - Is a nested `^Cast` allowed inside `damage.before`?
  - Do the new effect's hooks (its Magic Missile check in `damage.before`) run in the
    same, already-running damage flow? If they do, the player may be asked twice.
- Magic Missile immunity: incoming damage has no `Spell` key, so the effect asks on
  every Force damage. Suggestion: carry the source spell on incoming damage, or add a
  "Source spell" field to the damage entry.

**Feather Fall**: falling damage can't be told apart from other Bludgeoning damage, so
the effect asks on Bludgeoning. I call `^RemoveSelf` inside `damage.before` and then
leave the delta. The guide doesn't say whether a hook's outputs still count after
`^RemoveSelf` (onremove is "the last word"). Suggestion: a damage flag or kind for
falling.

**Ensnaring Strike, Searing Smite**: recurring damage happens "at the start of the
TARGET's turn". There's no hook for other creatures' turns, so I use `turn.end`
(yours) as a proxy, with a Confirm to roll inside the captured context (Cloudkill
pattern).
- Ensnaring Strike ends when the target saves. No verb ends the spell or Concentration
  from the spell's onuse (is it `"Concentration" ^RemoveEffect`?), so the alert tells
  the player to remove the Concentration row.
- Searing Smite isn't concentration in 2024, so its own effect `^RemoveSelf`s.
- Suggestion: a verb such as `^EndSpell` (ends this cast's Concentration or effect
  rows), and maybe a `round.end` hook ("after everyone else has acted").

**Smites (Divine, Searing, Thunderous), Ensnaring Strike, Hail of Thorns**: I followed
the smite pattern.
- Unclear: after `^AddDice` on a damage roll that's already rolled, are the new dice
  rolled automatically? The smite pattern doesn't call `^RollDice`; the Lucky pattern
  does.
- I added a once-per-roll `^Applied` mark, set only if `^Cast` didn't return -1.
- Divine and Thunderous Smite need "melee weapon OR Unarmed Strike", so I gate on
  `AttackType` weapon|unarmed too. The guide's smite example gates only on
  `AttackKind melee`, which would also allow melee spell attacks.
- The smite pattern assumes the cast's context nests inside the roll's context, so that
  `"Kind" ^Context` is "Damage" inside onuse. Worth stating explicitly.
- Divine Smite's +1d8 vs Fiend/Undead: the app doesn't know the target, so it asks with
  a Confirm.

**Hex, Hunter's Mark, Faerie Fire**: "extra damage / Advantage against THE TARGET". The
app has no notion of the current target, so I made these offers (mandatory rules
downgraded to optional buttons).
- Suggestion: a shared question such as `"AgainstMarked" ^Ask` ("Is the target your
  Hex / Hunter's Mark / outlined target?"), asked once per attack and answered for all
  cards. That would let these be `roll.before` automation.
- Hex: I stored the chosen ability as the effect's variant ("Hex (WIS)"). That means no
  E flag: onuse picks with `^Menu` and adds the effect itself. Is `^Menu` in a spell's
  onuse OK? The "no choices in onadd" rule suggests yes.
- The upcast Concentration duration (Hex, Hunter's Mark) can't be expressed; comment
  only.

**Heroism, Jump, Longstrider, Mage Armor, Protection from Evil and Good, Sanctuary,
Shield of Faith, Feather Fall**: "creature you touch" buffs.
- Several had no companion `=E` in the blank file (Heroism, Jump, Sanctuary, Shield of
  Faith, Feather Fall). The You/Other pattern needs one, so I wrote them.
- The guide doesn't say whether authors may add cards that aren't in the source file
  (or name them). I assumed yes, using the spell's name.

**Protection from Evil and Good**: two problems.
- The source creature's type is unknown, so `effect.before` confirms before Charmed or
  Frightened lands. That means one extra question every time either condition is added
  while the effect is up.
- For Advantage on saves I used the shared `SaveCondition` question plus a Confirm for
  the creature type.
- "Possessed" isn't a modeled state.
- Suggestion: a shared `"SaveSourceType"` question (creature type of the source).

**Heroism**: being immune to Frightened is a confirm in `effect.before`. If you're
already Frightened when it's cast, should the effect end that condition? I left it
alone. 2014 had "lose the temporary HP when the spell ends"; the 2024 text doesn't, so
I don't remove them.

**Mage Armor**: the guide's pattern is truncated (`…`). I added an `applied` state flag
so onremove only reverses a +3 that onadd actually applied, and an onuse refusal when
you're already wearing armor. Unclear: when armor is donned, does the `armor:`
attribute replace the ArmorBase formula while our +3 adjustment stays? If so, the
equip.after removal subtracts correctly. If armor sets an absolute value, the delta
breaks.

**Goodberry**: the berries should be inventory items, so I wrote `=I Goodberry`
(stackable; Use heals 1 on You) and `onuse: "Goodberry" 10 ^AddItem`.
- There's no `^RemoveItem` (or negative `^AddItem`), so the berries can't be removed
  when the spell ends.
- An item from a spell is a new idea the guide doesn't cover (identity (I, Goodberry)
  vs (S, Goodberry): allowed?).

**False Life**: `^RollPool`'s return value when dismissed isn't documented. I assumed
negative, like `^DamageRoll`'s -1.

**Magic Missile**: rolled as one `(n)d4 + n` total. Splitting darts across targets, and
the 2024 one-roll-for-all-darts question, are left to the alert. A "per-target split"
helper doesn't exist; fine as Assist.

**Create or Destroy Water, Hideous Laughter**: these alerts take two `%d` arguments. The
guide says args are "consumed from the stack in order" but not which end comes first. I
assumed the first-pushed argument fills the first `%d`. Entangle and Sleep push the same
DC twice, so order doesn't matter there.

**Find Familiar**: the familiar is lasting, but the spell is Instantaneous. I used E
with a companion effect; `unique` gives "one familiar only".
- The form (a list, plus "any CR 0 Beast") and the creature type are choices with
  nowhere natural to go. A `variants` list doesn't allow "other".
- Touch-spell delivery via the familiar would need a `cast.before` reminder on every
  Touch spell; skipped.

**Illusory Script** (10 days), Floating Disk, Speak with Animals, Disguise Self, Grease:
these use the generic E row. The generic row's policy can't be set (several Illusory
Scripts would need `many`) without writing a companion. Suggestion: allow `policy:` on
the spell to apply to its generic row.

**Detect Magic / Silent Image**: I added companion effects whose `action.list` offers
only show an alert ("Magic action: see auras" / "move image"). Low value; I'm unsure
whether the guide wants pure-reminder offers or not.

**Hellish Rebuke, Shield**: there's no Reaction-availability tracking, so the prompt
fires on every damage taken. I gated Shield on `Combat` to reduce noise. Hellish Rebuke
is ungated, following the guide's pattern.

**Divine Favor, Searing Smite, Sanctuary, Jump**: these are 1-minute, non-concentration
effects. Durations aren't modeled, so I added a `combat.end` Confirm to end them.
Suggestion: the engine could do this from `duration:` (anything ≤ 1 min, or "until the
start of your next turn", offered for removal at combat end or turn start).

**Sanctuary**: it ends when you "deal damage". I used any `Damage`-kind roll as the
proxy (in `roll.before`), and `cast.after` for "casts a spell". Assumes the Sanctuary
effect doesn't yet exist during its own cast's `cast.after` (announce is before
resolve), which the guide's ordering implies.

**Attack spells (Guiding Bolt, Ice Knife, Ray of Sickness)**: the guide says to answer
`attack.list` "with `{"spell" "Name"}`", but the contract is `-- offers`. I wrapped it:
`{ { "Name" {"spell" "Name"} 0 1 } }`. An explicit example would help.

## General

1. **Comments vs the `#` op.** `#` is both "list length" and the comment marker, and the
   Lucky example has both on one line. I put comments only on their own lines (column 0,
   between attributes) and never used the `#` op. Does a column-0 `#` line inside a
   multi-line attribute end the continuation? The guide should define the comment rule
   precisely (e.g. `#` followed by a space, or only at line start).
2. **No target model.** It was the most common problem: Hex, Hunter's Mark, Faerie Fire,
   Divine Smite's creature type, Protection from Evil and Good. Mandatory riders become
   optional offers. A shared per-attack question ("target is your marked/outlined
   creature?") would raise several cards to Automate.
3. **Other creatures' turns** (start/end of the target's turn) have no hook. `turn.end`
   is a workable proxy; the guide should endorse one convention.
4. **Ending a spell from code.** There's no `^EndConcentration` / `^EndSpell`; spells whose
   rules say "the spell ends" (save succeeds, condition met) can only tell the player.
5. **Short durations.** The 1-minute and 1-round effects need a convention; I improvised
   with `combat.end`.
6. **Missing verbs:** `^RemoveItem`; a way to read a pool or roll result when dismissed
   (`^RollPool` -1?); falling damage; incoming-damage source spell.
7. **Unclear guide points:**
   - `^Format` argument order with multiple args.
   - Whether `^AddDice` dice get rolled.
   - Whether `^RemoveSelf` mid-hook keeps the hook's outputs.
   - Whether hooks of an effect added mid-flow run in that flow.
   - May authors add companion cards (=E/=I) that aren't in the source file?
8. **Guide examples with errors:** the Shield example (above); the Mage Armor pattern
   is elided with `…` exactly where the tricky part is. Pattern examples should be
   complete and lint-clean.
9. **Self-only buffs vs touch buffs** is clear, but the guide could say outright: "if a
   touch/ally buff has no companion effect, create one named after the spell".

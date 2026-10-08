# Principles audit

Every flow in the model and the app, checked against `model.md` Purpose: the app keeps
the player from forgetting anything that applies, and the player judges (pass/fail is
asked; everything else can be corrected), weighed against the presses each costs: a
prompt must usually matter when it appears. Each item is the scene at the table, what
goes wrong, and the proposed fix. Rules marked *look up* get their 2024 text fetched
before anything is written.

## A. Model changes (need approval)

**A1. Every check and save ends with Pass or Fail (agreed).** Start → Saving Throw, Check,
Search/Study/Influence pass DC 0 and end with OK (`action_menu.c:55-56`,
`combat_menu.c:180-182`). "17." "That passes." There's no Pass to press, so no card
can act on it. Fix: checks and saves always show [Fail][Pass]; a known DC pre-selects
one; initiative keeps OK. `^SaveRoll`/`^CheckRoll` always return a verdict. Show the DC
in the dialog when it's known (Concentration, tools, scrolls).

**A2. A hook when the player picks the verdict (agreed).** Rules that apply on a pass or a fail
(Circle of Power's no damage, weapon masteries like Graze and Sap) have nowhere to
remind. Fix: fire a hook with the verdict when it's picked.

**A3. Being attacked: Defend (approved).** "Does a 14 hit you?" AC already includes
its buffs and React lists the reactions, but what changes the attacker's roll is only
in descriptions: Blur, Dodging, Invisible, Foresight, Holy Aura, Blade Ward, Dispel
Evil and Good, Bestow Curse, and Lucky's Luck Point (not a reaction). Blur has no code
at all. Fix: Combat → Defend, titled with your AC, built from one new list hook: always-on
effects as unpickable rows ("Blur: attackers have Disadvantage"), non-reaction choices
as entries (Lucky), and defensive reactions (Shield, Parry, Illusory Self), which mark
the reaction themselves. No Hit/Miss and no damage: a hit is Take Damage as now. It's
optional: React and the Effects page still work.

**A4. Turns in combat mode (agreed).** Take Turn starts a turn and resets the Action,
Bonus Action, reaction, once-per-turn uses and the slot rule (`turn.start`); End Turn
ends it (`turn.end`). Spending one that's already spent only warns and goes ahead (the
DM may grant another); it never starts a turn, since the app can't tell when your turn
begins. Fix: Begin Combat clears the three marks (End Combat leaves the reaction and
Bonus Action marked into the next fight today).

**A5. Triggers on other creatures' turns.** *Dropped: the Effects page is where the player's active spells live; the Trigger is on their row.* Spirit Guardians, Cloudkill, Moonbeam:
their Trigger is only on the Effects page. Fix: the Combat menu lists active Triggers.

**A6. Off-hand attacks (agreed).** The Light property: after the Attack action
attacks with a Light weapon, one extra attack as a Bonus Action with a different Light
weapon, no ability modifier to its damage unless negative ([D&D Beyond free rules,
Equipment](https://www.dndbeyond.com/sources/dnd/free-rules/equipment#Light)). Today
the player must attack again from Combat → Attack (spending the Action) and remove the
modifier by hand. Fix: a card granted by `Character` records the Light weapon on its
attack (A2's verdict hook, so a dismissed attack doesn't count), clears it at
`turn.start` and `combat.end`, and while it's set offers "Off-hand attack" (detail "a
Light weapon") in the Bonus Action list: the other Light weapons carried, the modifier
removed. Engine: a context field saying an attack came from the Attack action. Dual
Wielder keeps its own entry (detail "any one-handed melee weapon") but tracks its Light
attack the same way, so it shows only when it applies and leaves out the weapon used.

**A7. Weapon mastery and extra attacks (agreed).** Weapon descriptions say "Mastery:
Sap" and Weapon Master picks kinds, but attacks ignore it. Fix: weapon data carries the
mastery property (`"mastery" ^ItemInfo`); one stat per weapon kind (`DaggerMastery`…),
set by what unlocks it (Weapon Master, the Barbarian's Weapon Mastery), like the tool
proficiency stats. Masteries apply or show inside the attack and damage dialogs (A2's
verdict hook): Graze's damage on a miss, Cleave's extra attack, Topple's DC, Push, Sap
and Slow as reminders, Vex as an offer on your next attacks while pending ("Vex:
Advantage", a benefit the table judges). Nick moves A6's off-hand attack into the attack list,
as part of the Attack action (*open:* which weapon must have Nick).
Extra attacks: a stat `Attacks` (default 1; sources keep the larger, like the speeds:
Fighter 2/3/4, Barbarian, Monk, Paladin, Ranger 2). The engine counts attacks in the
Attack action: the first spends the Action, the rest don't warn until the count is
used; Take Turn resets it; the Action row shows "Attack 1/2". Grapple and Shove use one
(the Unarmed Strike options). Thirsting Blade (pact weapon only) is a card offering its
attack, like the Light card. *Look up:* whether Extra Attack from two classes stacks.

**A8. Ammunition.** *Dropped: out of scope; `model.md:1008` moves ammunition to what the app doesn't model.* Attacks never spend it, so the count goes stale. Fix: an
Ammunition attack spends one; End Combat offers recovery (*look up*).

**A9. Counterspelled.** *Dropped: the player announces a cast before casting it in the app, so a countered spell never reaches it; `model.md:850` says so, and the wasted action is ticked on the turn's row by hand.* The slot refund is a stat edit the player must know to make.
Fix: "Undo last cast" refunds the slot and removes what the cast added.

**A10. Temp HP (agreed: no code change).** The rule: they don't add; the player
chooses whether to keep the current amount or take the new one ([D&D Beyond free rules,
Playing the Game](https://www.dndbeyond.com/sources/dnd/free-rules/playing-the-game#TemporaryHitPoints)).
The larger is the usual choice, and a prompt would come often (Heroism every turn).
Fix: `model.md:688` says the app takes the usual choice and the Temp HP cell is how the
player chooses otherwise (an effect tied to its own temp HP, like Armor of Agathys).

**A11. Who set a flag (agreed).** The dialog shows dice sources but not who set
Advantage, Disadvantage or Crit. Fix: `^SetFlag` records Self as a source of the flag
(engine flags record their item: Stealth armor, a Heavy weapon); [Select] on the
checkbox shows "Set by: X" for each, as information only. No indicator on the box, and
ticking or unticking by hand doesn't change the list.

**A12. Unfinished checklists close silently.** *Dropped: the player comes back to the checklist (a level's header on the Features page).* Done is never gated: a level-up, rest
or creation pick left blank is forgotten. Fix: Done with unchecked rows confirms
("2 rows unfinished: finish later?").

**A13. What a rest does (agreed).** Rests end things silently (Concentration, timed
spells, item effects). Fix: no alert; a "Passive effects" info node at the top of the
rest checklist, like level-up's Stats node, read if wanted. The engine lists its own:
HP and Hit Dice (long), slots restored, temp HP lost, the cards whose uses come back.
Cards whose rest hook ends or changes something add an info row through their rest
rows ("Concentration (Bless) ends", "Exhaustion 2 → 1"), since the engine can't predict
what their code does.

## A′. Second pass: by mindset

**Instructed** (the DM says do X): the flow the player opens must surface everything
that applies. **Opportunity** ("does a 14 hit?", "your turn"): one optional place
gathers the options.

**A14. A save to end a condition.** *Dropped: removing it after a pass is the obvious next step; a question on every save costs more.* "Make your WIS save against Hold Person." The
player opens Saving Throw → WIS, passes, and must remember to remove Paralyzed (no card
on you tracks the repeat save; Hold Person's card is the caster's). Fix, with A2: a
condition you have answers the verdict hook: on a passed save whose `SaveCondition`
answer is that condition, "Remove Paralyzed?". The question is asked only while you
have a condition.

**A15. Damage the cards changed (agreed).** "Take 14 fire." Resistance halves it
silently; the player can't say why or overrule ("this one is special"). Fix: when cards
changed the amount, a confirm lists each change from the card that made it
("Resistance (Fire): damage halved", "Heavy Armor Master: −3"), [Take 14][Take 7], the
changed amount pre-selected; Take 14 overrules them all. The engine records which card
set each mark or delta (as A11's flags). Absorbing (temp HP, Arcane Ward) isn't a
change. A change the player already confirmed isn't asked again: the engine notes when
a card's damage hook showed a prompt (Stone's Endurance, Globe of Invulnerability, Shield against Force), and that card's
changes count as confirmed.

**A16. Reactions around damage (agreed).** A rule for card authoring.md, by when the
reaction happens: one that **changes the damage** (Stone's Endurance) asks inside Take
Damage; one to **being hit** (Shield, Parry, Illusory Self, Mirror Image) answers
Defend; one **after damage** (Hellish Rebuke, Fount of Moonlight, Energy Redirection,
Storm's Thunder) keeps its `damage.after` prompt as the reminder. Each asks only when it
could be used: in combat, the reaction unused, a use or slot left (Stone's Endurance,
Energy Redirection and Storm's Thunder don't check the reaction today).

**A17. Dying turns (agreed).** The death-save screen covers everything while you're
dying, so Take Turn can't be reached and `turn.start` never runs: Aura of Life's and
Regenerate's 1 HP, Burning's 1d4, Shield's and 1-round spells' expiry. Fix: in combat,
Roll on the screen is your turn: it ends the open turn (`turn.end`), starts a new one
(`turn.start`), then rolls the save if you're still dying (Aura of Life's 1 HP closes
the screen with no roll). One save is one turn, so each Roll is a new turn.

**A18. Your Speed on the turn (agreed).** "How far can you move?" The Movement row
only toggles. Fix: its detail column shows the current Speed ("30 ft"; "0 ft" when Can't
Move; the armor penalty and Haste already in it), plus any Fly, Climb or Swim speed
("30 ft, Fly 60"). Display only.

**A19. Past a prerequisite, by hand (agreed).** The DM allows a feat whose `prereq`
fails (or the card's check is wrong), and nothing lets the player take it. Fix: only in
Add Feature, the "add anything" menu like Add Effect, Add Item and Learn Spell: a failed
prerequisite stays dimmed but can be picked after "Prerequisite not met. Take anyway?".
The level-up Feat row stays strict; a feat added by hand isn't that row's pick (its own
setup rows open, B5), with all the same benefits; the Feat row stays open.

**A20. Every stat on the Stats page (agreed).** "Do you speak Elvish?" "Can you fly?"
Languages, tools, training and the other speeds show nowhere (`model.md` Purpose 1).
Fix: every stat in `res/Stats.txt`, editable, in sections: Character (Level, Class,
Subclass, Species, Background, PB, Heroic Inspiration, Gold); Health (HP, Max HP, Temp
HP, Hit Dice, the Max HP bonuses, death-save tallies, Dying); Defense (AC and its parts);
Movement (Speed and its bonus, Fly, Climb, Swim, CantWalk); Abilities (score, modifier,
save and tier, base, floor); Skills (with tiers, Passive Perception, Initiative); Combat
(attack modifiers, Grapple and Shove DCs, Attacks, reaction and Bonus Action used, save
bonus); Spellcasting (ability, attack, DC, modifier, slots, highest level, cantrips
known, prepared, cantrip dice); Proficiencies (weapons, armor training, masteries, the
tools, languages, max attuned). On/off stats show as checkboxes.

**A21. Tool checks the entries don't list.** *Dropped: with A1 every entry of a tool rolls the same dice (only the title and pre-selection differ), and a Check entry would add a press to one-entry tools.* A tool's Use offers only its `tool:`
entries; "make a thieves' tools check to disarm it" may not be one. Fix: a plain
"Check" entry (no DC) after the listed ones.

**A22. Escaping a grapple (agreed; card).** The rule: an action, a STR (Athletics) or
DEX (Acrobatics) check against the grapple's escape DC; on a success the condition ends
([D&D Beyond free rules, Grappled](https://www.dndbeyond.com/sources/dnd/free-rules/rules-glossary#GrappledCondition)).
"Can I get free?": the Action list has no escape. Fix: Grappled answers `action.list`
with "Escape the grapple": a menu of Athletics and Acrobatics with their modifiers, the
check (DC unknown, so no pre-selection), and on Pass it removes itself (Can't Move with
it). Like the Net's "Escape the Net". Its description gains the escape text.

**A23. Spending a reaction from a card (agreed).** Defend's reaction entries aren't
greyed out (no title text either). The engine's spending step already warns "You've
already used your reaction this round" and goes ahead (React, `combat.c:101-103`), but
cards that spend a reaction set the stat (`1 "ReactionUsed" ^SetStat`: Shield Master,
Goliath, Boon of Energy Resistance, Slow, Fount of Moonlight, Power Word Heal) and
never warn. Fix: a verb exposing that step, `"Reaction" ^SpendTime` (name open), which
warns if used, marks, and goes ahead; card reactions use it (Defend's entries, the
`damage.after` reactions, Stone's Endurance).

## B. Engine fixes within the current model

1. *Dropped: the table may disregard a roll, so [B] dismisses; an accidental [B] is corrected by hand.* **[B] after rolling loses the verdict.** On a judged roll, [B] once the dice are
   rolled dismisses it (`roll_dialog.c:1035`): a dismissed Concentration save keeps
   Concentration. Fix: after rolling, [B] does nothing; the player picks a verdict.
2. **Death saves ignore the verdict on a 1 or 20 (agreed).** Riders apply in the roll
   dialog first (Portent, Bless, Lucky), but the screen then counts a natural 1 as two
   failures and heals on a natural 20 whatever was pressed (`damage.c:154-159`). Fix:
   the rule pre-selects (natural 20: Pass, natural 1: Fail) and the pressed verdict
   decides: Pass on a 20 regains 1 HP, Fail on a 1 counts two failures, the other
   button counts one success or one failure.
3. **Concentration outlives its spell; durations (agreed).** Bless (1 minute, its own
   effect card, no generic row) gets nothing at End Combat, so Concentration (Bless) and
   its d4 last until a long rest; a concentration spell's generic row expiring doesn't
   end its Concentration. Fix: a concentration spell's duration ends its Concentration
   (which takes everything the spell added), by the generic row's rules except 1
   minute: in combat, a 1-minute duration counts 10 of your turns (`turn.start`, the row
   showing "8 turns"); out of combat it lasts until removed or the next rest; End Combat
   no longer asks. The same for the generic row of a non-concentration spell. Card
   effects with their own 1-minute expiry (Shillelagh, Divine Favor, the smites, Blink…)
   count turns the same way; combat-only states (Hidden, Cover, Dodging) keep End
   Combat.
4. **Untrained armor and STR requirement are silent (agreed)** (`gear.c:169-173`). The
   model says equip confirms. Fix: one confirm, only when something applies, listing
   it all: "Plate: not trained (Disadvantage on STR and DEX tests; casting warns). Needs
   STR 15 (−10 Speed). Equip anyway?" [Equip][Cancel].
5. **Add Feature and Scan Card skip setup rows (agreed)** (`feature.c:235-245`,
   `scan_dialog.c:91-101`; `model.md:956` says they open). Fix: a feature added by hand
   or scanned opens the current level's checklist on its first row ([B] leaves it for
   the level header); a scanned item or effect opens its setup rows as Add Item and Add
   Effect do; nothing opens for a card without setup rows.
6. **Rows marked before they complete (agreed).** The general checklist rule
   (`offers.c`): a row is checked when its action completes; cancelling leaves it
   unchecked. Two rows break it: the turn's Action and Bonus Action are marked when an
   entry is picked, before it runs (Magic backed out of, a cancelled cast, Utilize with
   nothing to use), and the short rest's Spend Hit Dice is checked when the roll was
   dismissed. Fix: mark only when the entry goes ahead (the cast is paid, the attack
   rolls, the item is used, the Hit Die is spent).
7. **A cast inside an item's Use spends twice (agreed).** A Spell Scroll in combat:
   Use spends the Action, then the cast spends it again ("already used"), from reading
   `item.c:621`, `combat.c:96`. Fix: a cast inside something that already paid its time
   (an item's Use, as a list entry already does) doesn't spend again.
8. **`^EndRoll` inside `roll.after` is ignored (agreed)** (`roll_dialog.c:950`; no card does it
   yet). Fix: after the dice roll, the dialog closes if the roll was ended.
9. **Rituals in combat (agreed).** A ritual takes 10 minutes longer, too long for a fight.
   Fix: in combat, the built-in Ritual row isn't offered, and card ritual offers (Ritual
   Adept) gate on `"Combat" ^Context` the same way. No detail column (the player knows a
   ritual's cost).
10. **Search, Study, Influence roll the wrong check (agreed).** They roll a plain WIS, INT
    or CHA check, so a skill's proficiency is missed. The rule ([D&D Beyond free rules,
    Actions](https://www.dndbeyond.com/sources/dnd/free-rules/playing-the-game#Actions)):
    Search is WIS (Insight, Medicine, Perception, Survival); Study is INT (Arcana,
    History, Investigation, Nature, Religion); Influence is CHA (Deception, Intimidation,
    Performance, Persuasion) or WIS (Animal Handling). Fix: each marks the Action and
    opens its skills with their modifiers ("Perception +5"), then rolls that check.
11. **Two damage questions share a title (agreed).** `DamageSource` and `DamageAttack` are
    both "The damage is from..." (`context.c:156-158`). Fix: the attack question is titled
    "Was it an attack?" (Melee, Ranged, No).
12. *Merged into 6.* **The Spend Hit Dice row is checked when the roll was dismissed.**
13. *Dropped: the bar is a quick reference for total HP; the Stats page shows temp HP.* **The status bar folds temp HP into HP.**

## C. Doc fixes (done)

The docs now describe all of A and B as agreed, plus: `model.md:249` (no Cancel in
place of Fail), the gate order the code runs, the removed `Level` card, attuning
anytime, Pin on [A], pools storing uses spent, ammunition out of scope, Counterspelled,
temporary HP, and Mirror Image as Defend's (`model.md`, `card authoring.md`,
`design.md`, `plan.md` Stage 15).

## D. Card fixes (Statpack)

- Circle of Power: Advantage, plus a reminder on Pass (A2); drop the pending state.
- Blur, Dodging and the "attacks against you" conditions: Defend entries (A3).
- Concentration: duration expiry, 1 minute as 10 turns (B3); the generic Spell row and
  the cards with their own 1-minute `combat.end` prompt count turns the same way.
- Slow, Blindness/Deafness, Synaptic Static: with A1, drop the "Caster's DC" row and
  prompt; their repeat save is Pass/Fail like any other.
- Hold Person (and other "repeats the save at the end of each turn" spells cast on
  you): an effect for the held creature, Paralyzed as a dependent, its `turn.end` save
  removing itself on a pass.
- Stone's Endurance, Storm's Thunder, Energy Redirection: ask only while the reaction is
  unused (A16).
- Every card that sets `ReactionUsed` itself: spend it with the new verb instead (A23).
- Mirror Image: back to `model.md:459`: its effect's Use (the row's Trigger) rolls the
  duplicates' d6s in a visible roll dialog, and it answers Defend the same way
  ("Mirror Image (3 left)"); drop its `damage.before`.
- Feather Fall: drop its `damage.before` (the player who cast it never enters falling
  damage). Rule for card authoring.md: don't remind inside a flow the card's own effect
  keeps the player from starting (Circle of Power's damage question, Feather Fall's).
- Ritual Adept (and any card ritual offer): not offered in combat (B9).
- Grappled: "Escape the grapple" (A22), and the escape text in its description.
- Astral Projection: its alert names a "set your HP" Health entry that doesn't exist.

# Card tests: spells (4 of 4)

Scorching Ray to Zone of Truth. Fixtures and paths are those of `../Testing.md`.
"DC" is your spell save DC and "mod" your INT modifier, as the Stats page shows them
(DC 13, mod +3 for the Fresh Wizard). A spell of level N needs a Level 2N−1 Wizard;
long rest between casts when the slots run out.
"Glyph storing X" means: learn and prepare Glyph of Warding, cast it as a Spell Glyph
storing X, then Trigger the glyph's row (the stored cast resolves with `Stored` set).

Each *Expected* states what the spell's rules text requires, as the app should show
it. Where the code does otherwise, the last section says so.

## S

### Scorching Ray
*Prereq:* Level 5 Wizard; Scorching Ray learned and prepared.
1. Combat → Attack → Scorching Ray; cast at 2nd. Mark the first attack Hit, the second Miss, the third Hit.
2. Cast again at 3rd; dismiss the second attack roll.

*Expected:* three rays at 2nd: alert "3 rays: an attack roll for each", then three
"Scorching Ray" ranged spell attacks, each Hit opening a 2d6 Fire roll, a Miss none. At
3rd, one more ray: "4 rays". Dismissing an attack ends the volley (no further attacks).
*Covers:* `attack.list`, `onuse` (ray count, loop, dismiss exit).

### Scrying
*Prereq:* Level 9 Wizard; Scrying learned and prepared.
1. Cast; accept "Requires a focus worth 1,000+ GP…"; answer Location.
2. Cast again (confirm the break): Creature → Secondhand → Possession; answer Saved.
3. Cast: Creature → Extensive → Body part; answer Failed.
4. Cast: Creature; dismiss the second menu.

*Expected:* 1: a location needs no save: alert "The sensor appears at the location and
doesn't move"; Concentration (Scrying) stays. 2: the target's WIS save carries the
tables' sum, Secondhand +5 and Possession −4: "Target: WIS save DC n, +1 to its save; …";
a success means the target isn't affected, so Saved ends the Concentration right after
the cast. 3: Extensive −5 and Body part −10: "…, -15 to its save…"; Failed keeps it
(the sensor is up). 4: nothing more asked; Concentration stays.
*Covers:* `onuse` (both targets, modifier tables, both answers, dismissals, `^EndSpell` in a cast).

### Searing Smite
*Prereq:* Level 3 Wizard; Searing Smite learned and prepared; in combat.
1. Attack → Fire Bolt, Hit: look at the damage roll's actions.
2. Attack → Quarterstaff, Hit; on the damage roll pick Searing Smite; cast at 2nd.
3. Effects: Trigger the Searing Smite row; answer No. Trigger again; answer "Yes, end it".
4. Cast Searing Smite from the Spells page at 1st; End Combat.

*Expected:* the smite follows a melee weapon (or Unarmed) hit, so Fire Bolt's damage
offers nothing. On the Quarterstaff's, the cast adds 2d6 Fire (1d6 + 1d6 for the
2nd-level slot) to the open roll, the offer disappears, and a Searing Smite row appears
(no Concentration). Trigger (the start of the target's turn) rolls 2d6 Fire, since all
the damage grows with the slot, then asks "Searing Smite: the target makes a CON save
(DC n). Did it succeed?"; No keeps the row, Yes removes it. From the Spells page at 1st:
its own "Searing Smite" 1d6 Fire roll and a row; the 1-minute duration makes End Combat
ask "Remove Searing Smite?".
*Covers:* `roll.actions` (gates, mark), `onuse` (inside a damage roll, standalone); =E `onadd`, `onuse` (both answers), `combat.end`.

### Secret Chest
*Prereq:* Level 7 Wizard; Secret Chest learned and prepared.
1. Cast; accept "Requires a chest worth 5,000+ GP…".
2. Begin Combat; Take Turn → Action → Recall chest. Take Turn → Action again.
3. End Combat; Trigger the row. Cast Secret Chest again.

*Expected:* the chest goes to the Ethereal Plane: a Secret Chest row reading "On the
Ethereal Plane". Recalling and sending it back are Magic actions: the Action list offers
"Recall chest", after which the row reads "With you" and the entry "Send chest away";
Trigger toggles the same way out of combat. Casting again ends the old spell: one row,
back to "On the Ethereal Plane".
*Covers:* `onuse`; =E `viewdef`, `action.list` (both labels), `onuse`.

### Seeming
*Prereq:* Level 9 Wizard; Seeming learned and prepared.
1. Cast. Short rest; long rest.

*Expected:* alert "Unwilling targets: CHA save DC n. Study: INT (Investigation) against
DC n sees the disguise"; the 8-hour duration leaves a "Spell (Seeming)" row that
survives the short rest and goes at the long rest.
*Covers:* `onuse`.

### Sending
*Prereq:* Level 5 Wizard; Sending learned and prepared.
1. Cast; answer No to "Is the target on another plane?".
2. Cast; Yes; type 3 into the d100. Cast; Yes; type 50. Cast; Yes; dismiss the roll.

*Expected:* same plane: the message arrives, nothing more. Another plane has a 5 percent
failure chance: "Sending: fails on 1 to 5" (1d100); 3 alerts "The message doesn't
arrive, and you know it", 50 alerts "The message arrives", dismissing shows nothing. No
row in any case.
*Covers:* `onuse` (all branches).

### Sequester
*Prereq:* Level 15 Wizard; Sequester learned and prepared.
1. Cast (accept "Requires gem dust…"); answer Other. Remove the Spell row.
2. Cast; answer You.
3. Health → Take Damage 1.
4. Glyph (at 8th) storing Sequester.

*Expected:* Other: a "Spell (Sequester)" row only, kept until removed. You: Invisible
and Unconscious for the duration: Sequester, Invisible and Unconscious rows
(Unconscious brings Incapacitated, Can't Move and Prone, and alerts "you drop whatever
you're holding"). Any damage ends the spell: Sequester, Invisible, Unconscious,
Incapacitated and Can't Move go; Prone stays (Unconscious leaves you Prone). The glyph
targets you, asks nothing and adds Sequester.
*Covers:* `onuse` (Stored, You, Other); =E `onadd`, `damage.after`.

### Shapechange
*Prereq:* Level 17 Wizard; Shapechange learned and prepared; no temp HP.
1. Cast (accept the jade circlet); "Hit Points of your first form (CR 17 or lower)": 60.
2. Begin Combat; Take Turn → Action → Shapechange: new form.
3. Take Damage 10; then remove the Shapechange row.
4. Cast again; dismiss the number prompt.

*Expected:* temp HP 60 (the first form's HP; the CR limit is your level);
Concentration (Shapechange) and Shapechange rows. Shifting is a Magic action: the entry
alerts "Pick a form of CR 17 or lower that you've seen, not a Construct or Undead" and
gives no new temp HP. The damage leaves 50 temp HP; ending the spell (removing the row,
which ends the Concentration) makes the remaining temp HP vanish: 0. Dismissed prompt:
no temp HP, but the row is added.
*Covers:* `onuse` (answer, dismissal); =E `action.list`, `onremove`.

### Shatter
*Prereq:* Level 5 Wizard; Shatter learned and prepared.
1. Cast at 2nd; then at 3rd.

*Expected:* alert "CON save DC n; half damage on a success. Constructs have
Disadvantage"; a "Shatter" 3d8 Thunder roll, 4d8 at 3rd (+1d8 per slot level above 2).
*Covers:* `onuse` (upcast).

### Shield of Faith
*Prereq:* Level 5 Wizard; Shield of Faith learned and prepared.
1. Cast; answer You. Note AC.
2. Cast again (confirm the break); answer Other.
3. Remove the Concentration. Glyph (at 3rd) storing Shield of Faith.

*Expected:* You: AC +2, Concentration (Shield of Faith) and Shield of Faith rows. Other:
the old spell ends (AC back down) and "Spell (Shield of Faith)" sits under the new
Concentration. The glyph asks nothing: Shield of Faith row, AC +2; removing it takes
the 2 off.
*Covers:* `onuse` (Stored, You, Other); =E `onadd`, `onremove`.

### Shield
*Prereq:* Fresh Wizard; in combat.
1. React → Shield.
2. Health → Take Damage 7; answer Force; "Shield: is this Magic Missile?" Yes.
3. Take Damage 7; answer Force; No. Take Damage 7; answer Fire.
4. Take Turn. Cast Shield from the Spells page; End Combat.

*Expected:* AC +5 and alert "Shield: your AC is n until the start of your next turn"
(the raised AC, for the triggering attack). Magic Missile deals no damage: Yes takes 0;
No and Fire take 7 each, the Fire hit without the Magic Missile question. The start of
your next turn ends it (Take Turn removes the row, AC back); End Combat removes the
second.
*Covers:* `onuse`; =E `onadd`, `onremove`, `turn.start`, `combat.end`, `damage.before` (all paths).

### Shillelagh
*Prereq:* Fresh Wizard (Quarterstaff, Daggers); Shillelagh learned.
1. Cast Shillelagh.
2. Combat → Attack → Shillelagh; dismiss the weapon picker. Again; pick a Dagger.
3. Shillelagh; Quarterstaff; answer Force; Hit; roll damage. Again; answer Normal.
4. Begin Combat; End Combat; Remove.

*Expected:* a Shillelagh row and a "Shillelagh" attack entry. Dismissing does nothing;
only a Club or Quarterstaff qualifies: the Dagger alerts "Only a Club or Quarterstaff".
With the staff, INT replaces STR for attack and damage: to-hit mod + PB, a melee
attack, damage 1d8 + mod Force (Bludgeoning when Normal); a Level 5 Wizard rolls 1d10
(d12 at 11, 2d6 at 17). The 1-minute duration: End Combat asks "Remove Shillelagh?".
*Covers:* `onuse`; =E `onadd`, `attack.list` (dismiss, wrong weapon, both types, die scaling), `combat.end`.

### Shining Smite
*Prereq:* Level 5 Wizard; Shining Smite learned and prepared; in combat.
1. Attack → Fire Bolt, Hit: check the damage roll. Attack → Quarterstaff, Hit; pick Shining Smite at 3rd.
2. Attack → Quarterstaff: before rolling, check the actions; Roll; pick Shining Smite ("lit target").
3. Remove the Concentration; cast Shining Smite from the Spells page.

*Expected:* the smite follows a melee hit, so a spell attack's damage offers nothing.
The cast adds 3d6 Radiant (2d6 + 1d6 for the 3rd-level slot) to the Quarterstaff's roll;
Concentration (Shining Smite) and a Shining Smite row. Attack rolls against the target
have Advantage: later attack rolls offer it, once the d20 has rolled and only without
Advantage already; picking it ticks Advantage and rolls the second d20. Removing the
Concentration takes the row. From the Spells page: its own 2d6 Radiant roll.
*Covers:* `roll.actions`, `onuse` (both); =E `roll.actions` (gates).

### Shocking Grasp
*Prereq:* Fresh Wizard; Shocking Grasp learned.
1. Attack → Shocking Grasp; Hit; roll. Again; Miss.

*Expected:* a melee spell attack; Hit rolls 1d8 Lightning, then alerts "The target can't
make Opportunity Attacks until the start of its next turn"; Miss alerts nothing.
*Covers:* `attack.list`, `onuse`.

### Silence
*Prereq:* Level 3 Wizard; Silence learned and prepared.
1. Cast; answer Inside. Cast Magic Missile (decline).
2. Take Damage 8, Thunder; Take Damage 8, Fire.
3. Trigger the Silence row; Take Damage 8, Thunder. Trigger again.
4. Cast Silence as a ritual (accept the confirms); answer Outside.

*Expected:* inside the Sphere you're Deafened, have Immunity to Thunder and can't cast
Verbal spells: Silence, Deafened and Can't Speak rows; Magic Missile confirms "Can't
speak: this spell has a Verbal component". Thunder takes 0, Fire 8. The first Trigger
(leaving) removes Deafened and Can't Speak and Thunder lands in full; the second
(entering) brings them back. Outside: just Concentration (Silence) and Silence.
*Covers:* `onuse`; =E `onadd` (both), `onuse` (leave, enter), `damage.before` (both).

### Silent Image
*Prereq:* Fresh Wizard; Silent Image learned and prepared.
1. Cast.

*Expected:* alert "Silent Image: a Study and an INT (Investigation) check against DC 13
sees through it"; only Concentration (Silent Image).
*Covers:* `onuse`.

### Simulacrum
*Prereq:* Level 13 Wizard; Simulacrum learned and prepared; Gold 500 (Edit).
1. Cast (12 hr; accept the ruby).
2. Long Rest: Repair simulacrum → 3; accept the payment; Done.
3. Long Rest: Repair → dismiss; then Repair → 10.
4. Cast Simulacrum again.

*Expected:* a Simulacrum row; repairs happen during a long rest at 100 GP per HP: the
long rest lists "Repair simulacrum" ("100 GP per HP"). 3 asks to pay 300, Gold 200, row
checked. Dismissed: unchecked, no Gold spent; 10 (1,000 GP) alerts that you're short
and stays unchecked. Casting again destroys the old simulacrum: one row.
*Covers:* `onuse`; =E `longrest.rows` (paid, dismissed, short).

### Sleep
*Prereq:* Fresh Wizard.
1. Spells → Sleep → Cast from a 1st-level slot.

*Expected:* alert "Sleep: WIS save DC 13 or Incapacitated until the end of its next turn,
then a second WIS save (DC 13) or Unconscious"; Concentration (Sleep).
*Covers:* `onuse`.

### Sleet Storm
*Prereq:* Level 5 Wizard; Sleet Storm learned and prepared.
1. Cast.

*Expected:* alert "Sleet Storm: DEX save DC n on entering or starting a turn there; on a
failure, Prone and loses Concentration"; Concentration (Sleet Storm).
*Covers:* `onuse`.

### Slow
*Prereq:* Level 5 Wizard; Slow learned and prepared.
1. Cast Slow. Remove the Concentration.
2. Add Effect → Slow; "Slow: the caster's spell save DC": 15. Check Speed and AC; roll a DEX save.
3. Begin Combat; Take Turn; React. Cast Magic Missile several times.
4. End Turn; on later turns repeat until the save passes. Add Slow again, dismissing the DC prompt; Take Turn; End Turn. End Combat.

*Expected:* the cast alerts "Slow: up to six creatures, WIS save DC n; …" and adds only
Concentration. Slowed: the "Caster's DC" row shows "DC 15"; Speed halved (15), AC −2, no
reactions (the reaction already used), DEX saves carry a −2 group. Take Turn alerts
"Slowed: an action or a Bonus Action, not both; one attack; no reactions" and the
reaction stays used. A Somatic spell fails one time in four: about one cast in four asks
"Slowed: the 1-in-4 roll says this spell fails" (Fail: the spell doesn't take effect).
The WIS save repeats at the end of each of your turns: End Turn rolls "Slow: repeat the
save" (DC 15); a pass removes Slow and restores Speed and AC. With no DC entered, the
save can't be judged: End Turn should leave the verdict to you (or ask the DC), never
end Slow on its own. End Combat asks "Remove Slow?".
*Covers:* `onuse`; =E `setup`, `onadd`, `onremove`, `turn.start`, `turn.end`, `combat.end`, `roll.before`, `cast.before`.

### Sorcerous Burst
*Prereq:* Fresh Wizard; Sorcerous Burst learned.
1. Attack → Sorcerous Burst; dismiss the type menu.
2. Again; Fire; Hit; on the damage roll type 8 into the d8. Repeat until an added group shows 8.
3. Cast again; Hit; type 8.

*Expected:* dismissing does nothing. A ranged spell attack, 1d8 Fire. Each 8 on a d8 of
the spell adds another d8 (shown as a flat Fire group, 1–8), including an 8 on an added
die, up to 3 (your INT modifier) added dice per cast. The next cast starts the count
again.
*Covers:* `attack.list`, `onuse`, `roll.after` (chain, cap).

### Speak with Dead
*Prereq:* Level 5 Wizard; Speak with Dead learned and prepared.
1. Cast. Trigger the row six times. Short rest.
2. Cast; long rest.

*Expected:* up to five questions: a row with 5 pips; each Trigger spends one; the sixth
is refused with an alert. The 10-minute duration: each rest removes the row.
*Covers:* `onuse`; =E `onuse`, `shortrest.end`, `longrest.end`.

### Spider Climb
*Prereq:* Level 5 Wizard; Spider Climb learned and prepared.
1. Cast at 2nd; answer Yes. Remove the Concentration.
2. Cast at 3rd; answer No. Remove the Concentration.
3. Glyph (at 3rd) storing Spider Climb.

*Expected:* one target, +1 per slot level above 2: "Spider Climb on 1 creature(s). Are
you one of them?"; Yes: Spider Climb row, Climb Speed equal to your Speed (30), back to
0 when removed. At 3rd: "on 2 creature(s)"; No: "Spell (Spider Climb)", Climb Speed 0.
The glyph asks nothing: row and Climb Speed 30.
*Covers:* `onuse` (Stored, Yes, No); =E `onadd`, `onremove`.

### Spike Growth
*Prereq:* Level 3 Wizard; Spike Growth learned and prepared.
1. Cast. Trigger the row: 15. Trigger: dismiss.

*Expected:* alert "Spotting the spikes unseen: Search action, WIS (Perception or Survival)
DC n"; a Spike Growth row under Concentration. 2d4 Piercing per 5 feet travelled:
"Feet moved in the spikes" 15 rolls 6d4 Piercing; dismissing rolls nothing.
*Covers:* `onuse`; =E `onadd`, `onuse`.

### Spirit Guardians
*Prereq:* Level 7 Wizard; Spirit Guardians learned and prepared.
1. Cast at 3rd; pick Necrotic. Trigger.
2. Cast at 4th (confirm the break); dismiss the menu. Trigger.
3. Remove the Concentration; Add Effect → Spirit Guardians → Radiant; Trigger.

*Expected:* the cast itself deals no damage: a "Spirit Guardians (Necrotic)" row. Trigger
alerts "WIS save DC n; half damage on a success" and rolls 3d8 Necrotic. Dismissed:
"(Radiant)", and +1d8 for the 4th-level slot: 4d8 Radiant. Hand-added: 3d8 Radiant.
*Covers:* `onuse` (pick, dismissal); =E `onadd`, `onuse` (level kept, fallback).

### Spiritual Weapon
*Prereq:* Level 5 Wizard; Spiritual Weapon learned and prepared; in combat.
1. Take Turn → Bonus Action → Spiritual Weapon at 2nd; Hit.
2. Next turn: Bonus Action → "Spiritual Weapon: attack" ("move 20 ft"); Hit.
3. Remove the Concentration; cast at 3rd; Hit. Trigger the row; Hit.

*Expected:* the cast makes one melee spell attack at once: 1d8 + mod Force;
Concentration and a Spiritual Weapon row. On later turns the Bonus Action entry repeats
it. At 3rd both roll 2d8 + mod (+1d8 per slot level above 2).
*Covers:* `onuse` (upcast); =E `onadd`, `onuse`, `bonusaction.list`.

### Staggering Smite
*Prereq:* Level 9 Wizard; Staggering Smite learned and prepared; in combat.
1. Attack → Quarterstaff, Hit; pick Staggering Smite at 4th.
2. Cast it from the Spells page at 5th.

*Expected:* alert "WIS save DC n or Stunned until the end of your next turn"; 4d6
Psychic joins the Quarterstaff's roll and the offer goes. From the page at 5th: its own
5d6 Psychic roll (+1d6 per slot level above 4). Instantaneous: no row either way.
*Covers:* `roll.actions`, `onuse` (both).

### Starry Wisp
*Prereq:* Fresh Wizard; Starry Wisp learned.
1. Attack → Starry Wisp; Hit; roll. Again; Miss.

*Expected:* a ranged spell attack; Hit rolls 1d8 Radiant, then alerts "Until the end of
your next turn, the target sheds Dim Light in 10 ft and can't benefit from Invisible";
Miss alerts nothing.
*Covers:* `attack.list`, `onuse`.

### Steel Wind Strike
*Prereq:* Level 9 Wizard; Steel Wind Strike learned and prepared.
1. Attack → Steel Wind Strike; "Targets (up to five)": 3; Hit, Miss, Hit.
2. Cast again; dismiss the prompt.

*Expected:* no material confirm (its weapon is priced in SP). One melee spell attack per
target: three, each Hit rolling 6d10 Force; then alert "Teleport to a space within 5 ft
of one of the targets". Dismissed: no attacks, no alert.
*Covers:* `attack.list`, `onuse`.

### Stinking Cloud
*Prereq:* Level 5 Wizard; Stinking Cloud learned and prepared.
1. Cast.

*Expected:* alert "Stinking Cloud: a creature starting its turn in it makes a CON save DC
n or is Poisoned that turn, with no action or Bonus Action"; Concentration (Stinking Cloud).
*Covers:* `onuse`.

### Stoneskin
*Prereq:* Level 7 Wizard; Stoneskin learned and prepared.
1. Cast (accept the diamond dust); answer You.
2. Take Damage 10, Slashing; Take Damage 10, Fire.
3. Remove the Concentration; cast; answer Other. Remove the Concentration.
4. Glyph (at 4th) storing Stoneskin.

*Expected:* You: Resistance to Bludgeoning, Piercing and Slashing: a Stoneskin row;
Slashing takes 5, Fire 10. Other: "Spell (Stoneskin)". The glyph asks nothing and adds
Stoneskin.
*Covers:* `onuse` (Stored, You, Other); =E `damage.before`.

### Storm of Radiance
*Prereq:* Level 11 Wizard; Storm of Radiance learned and prepared.
1. Cast at 5th; Trigger.
2. Cast at 6th (confirm the break); Trigger.
3. Remove the Concentration; Add Effect → Storm of Radiance; Trigger.

*Expected:* each alerts "CON save DC n; half damage on a success" and opens one roll with
a Radiant and a Thunder group: 2d10 + 2d10 at 5th (cast and Trigger), 3d10 + 3d10 at 6th
(+1d10 each per slot level above 5), 2d10 + 2d10 hand-added.
*Covers:* `onuse` (upcast); =E `onadd`, `onuse` (level kept, fallback).

### Storm of Vengeance
*Prereq:* Level 17 Wizard; Storm of Vengeance learned and prepared; in combat.
1. Take Turn; cast. End Turn.
2. Take Turn; Trigger; End Turn. Repeat through turn 5.
3. Edit: 1; Trigger. Edit: dismiss. Edit: 10; End Turn; Take Turn; Trigger.

*Expected:* cast: alert "CON save DC n. Failure: 2d6 Thunder and Deafened for the
duration", 2d6 Thunder, a row "Turn 1". Each later turn's start raises Turn and alerts
that turn's effect: turn 2 acid rain (Trigger 4d6 Acid, no save), 3 six lightning bolts
(Trigger alerts "DEX save DC n; half damage on a success", 10d6 Lightning), 4 hail (2d6
Bludgeoning), 5 to 10 gusts and freezing rain (1d6 Cold). Turn 1 again: CON DC and 2d6
Thunder. Dismissed Edit changes nothing. Turn 11: the 1-minute duration (10 rounds) is
over: no alert, and the storm should end rather than roll more Cold.
*Covers:* `onuse`; =E `onadd`, `turn.start` (each message, past 10), `onuse` (each turn), `onedit`, `viewdef`.

### Suggestion
*Prereq:* Level 3 Wizard; Suggestion learned and prepared.
1. Cast.

*Expected:* alert "WIS save DC n or Charmed; ends early if you or your allies damage it";
Concentration (Suggestion).
*Covers:* `onuse`.

### Summon Aberration
*Prereq:* Level 9 Wizard; Summon Aberration learned and prepared.
1. Cast at 4th (accept the vial); Mind Flayer. Trigger.
2. Edit: Spell level 6; Trigger. Edit: dismiss.
3. Remove the Concentration; cast at 5th; Slaad; Trigger. Again at 4th; Beholderkin; Trigger. Again; dismiss the menu; Trigger.

*Expected:* the Aberrant Spirit stat block at the slot's level. "Summon Aberration (Mind
Flayer)" with AC 15 (11 + level), HP 40 (+10 per level above 4). Trigger: Whispering
Aura (start of its turn; each creature other than you within 5 ft), alert "Whispering
Aura: WIS save DC n", 2d6 Psychic on a failure; then Multiattack, half the level (round
down) in attacks with your spell attack modifier: two melee "Psychic Slam" attacks of
1d8 + 7 Psychic (3 + level). At 6: AC 17, HP 60, three attacks of 1d8 + 9. Slaad at 5th:
AC 16, HP 50, no aura, two melee Claws of 1d10 + 8 Slashing; the Trigger should remind
its Regeneration (5 HP at the start of its turn if it has at least 1 HP) and that a Claw
hit stops the target regaining HP until the start of the spirit's next turn. Beholderkin
at 4th: AC 15, HP 40, two ranged Eye Rays (150 ft), 1d8 + 7 Psychic.
Dismissed: a row with no kind, Psychic Slams.
*Covers:* `onuse` (pick, dismissal); =E `onadd`, `onedit`, `viewdef`, `onuse` (each kind).

### Summon Beast
*Prereq:* Level 5 Wizard; Summon Beast learned and prepared.
1. Cast at 2nd (accept the acorn); Air; Trigger.
2. Remove the Concentration; cast at 3rd; Land; Trigger. Edit: 4; Trigger.
3. Cast; dismiss the menu.

*Expected:* the Bestial Spirit at the slot's level; its Multiattack is Rends equal to half
the level (round down), melee, with your spell attack modifier, 1d8 + 4 + level Piercing.
Air at 2nd: AC 13, HP 20; Trigger: one Rend, 1d8 + 6 Piercing. Land at 3rd: AC 14, HP 35;
one Rend, 1d8 + 7; a Land or Water spirit's Pack Tactics (Advantage on an attack roll
against a creature within 5 ft of one of the spirit's allies that isn't Incapacitated)
should be reminded. At 4: AC 15, HP 40, two Rends of 1d8 + 8. Dismissed: the spell is
still cast (slot spent, Concentration up), so a Summon Beast row with no environment
should track the spirit, as the other Summon spells do.
*Covers:* `onuse` (pick, dismissal); =E `onadd`, `onedit`, `viewdef` (Air and not), `onuse`.

### Summon Celestial
*Prereq:* Level 13 Wizard; Summon Celestial learned and prepared.
1. Cast at 5th (accept the reliquary); Defender; Trigger. Edit: 7; Trigger.
2. Remove the Concentration; cast at 5th; Avenger; Trigger.

*Expected:* the Celestial Spirit: Defender AC 18 (11 + level + 2), HP 40; two melee Radiant
Mace attacks, 1d10 + 8 Radiant, each hit letting the spirit give 1d10 temp HP to itself
or another creature it can see within 10 ft of the target (a reminder). At 7: AC 20,
HP 60, three of 1d10 + 10. Avenger: AC 16, HP 40; two ranged Radiant Bows (600 ft),
2d6 + 7 Radiant. Either form's Healing Touch (an action, 1/day: another creature it
touches regains 2d8 + level HP) should be reminded too.
*Covers:* `onuse`; =E `onadd`, `onedit`, `viewdef`, `onuse` (both kinds).

### Summon Construct
*Prereq:* Level 9 Wizard; Summon Construct learned and prepared.
1. Cast at 4th (accept the lockbox); Metal; Trigger. Edit: 5; Trigger.
2. Remove the Concentration; cast; dismiss the menu.

*Expected:* the Construct Spirit: "(Metal)" AC 17 (13 + level), HP 40; two melee Slams,
1d8 + 8 Bludgeoning; a Metal spirit's Heated Body (1d10 Fire to a creature that hits it
with a melee attack or starts its turn in a grapple with it) should be reminded. At 5:
AC 18, HP 55, two of 1d8 + 9. Dismissed: a row with no material.
*Covers:* `onuse` (pick, dismissal); =E `onadd`, `onedit`, `viewdef`, `onuse`.

### Summon Dragon
*Prereq:* Level 11 Wizard; Summon Dragon learned and prepared.
1. Cast (accept the object); Breath Weapon: Cold; Shared Resistance: Fire.
2. Take Damage 10, Fire. Trigger.
3. Remove the Concentration. Cast; cancel both pickers.

*Expected:* the Draconic Spirit: "Summon Dragon (Cold)" (AC 19, HP 50), and you have
Resistance to the chosen type until the spell ends: "Resistance (Fire)"; Fire damage
takes 5. Trigger: Multiattack, two Rends (half the level, round down; reach 10 ft) of
1d6 + 9 Piercing, then the Breath Weapon (30-ft Cone): "Breath Weapon: DEX save DC n;
half damage on a success" and 2d6 Cold. Removing the Concentration takes both rows.
Cancelled: the stat block has you choose one of its Resistances and the breath's type,
so neither is left unset: the Trigger asks the breath's type rather than rolling an
untyped 2d6, and the Shared Resistance is asked again rather than skipped.
*Covers:* `onuse` (both pickers, cancel); =E `onadd`, `viewdef`, `onuse`.

### Summon Elemental
*Prereq:* Level 11 Wizard; Summon Elemental learned and prepared.
1. Cast at 4th (accept the vial); Fire; Trigger. Edit: 6; Trigger.
2. Remove the Concentration; cast; Earth; Trigger. Again: Air; Trigger. Again: Water; Trigger.
   Cast; dismiss the menu.

*Expected:* the Elemental Spirit: "(Fire)" AC 15, HP 50; two melee Slams of 1d10 + 8
Fire. At 6: AC 17, HP 70, three of 1d10 + 10. The Slam's type follows the element:
Earth Bludgeoning, Air Lightning, Water Cold. Dismissed: a row with no element.
*Covers:* `onuse`; =E `onadd`, `onedit`, `viewdef`, `onuse` (Fire and not).

### Summon Fey
*Prereq:* Level 7 Wizard; Summon Fey learned and prepared.
1. Cast at 3rd (accept the flower); Mirthful; Trigger. Edit: 4; Trigger.
2. Remove the Concentration; cast; dismiss the menu.

*Expected:* the Fey Spirit: AC 15, HP 30; one melee Fey Blade, 2d6 + 6 Force. At 4: AC 16,
HP 40, two of 2d6 + 7. Its Fey Step (Bonus Action: teleport up to 30 ft to an unoccupied
space it can see) carries the mood's rider, which should be reminded: Mirthful, one
creature it can see within 10 ft makes a WIS save against your DC (shown) or is Charmed
by you and the spirit for 1 minute or until it takes any damage; Fuming, Advantage on
the spirit's next attack roll this turn; Tricksy, magical Darkness in a 10-ft Cube within
5 ft of it until the end of its next turn. Dismissed: a row with no mood.
*Covers:* `onuse`; =E `onadd`, `onedit`, `viewdef`, `onuse`.

### Summon Fiend
*Prereq:* Level 13 Wizard; Summon Fiend learned and prepared.
1. Cast at 6th (accept the vial); Demon; Trigger. Remove the Concentration.
2. Add Effect → Summon Fiend → Devil; Trigger. Add Effect → Summon Fiend → Yugoloth; Trigger; Edit: 7.

*Expected:* the Fiendish Spirit: Demon AC 18, HP 50, three melee Bites of 1d12 + 9
Necrotic. When it drops to 0 HP or the spell ends, a Demon's Death Throes explode
(10-ft Emanation, DEX save against your DC, 2d10 + 6 Fire, half on a success): removing
the Concentration should remind it. Devil: AC 18, HP 40, three Fiery Strikes (melee
5 ft or ranged 150 ft) of 2d6 + 9 Fire. Yugoloth replaces it (one Summon Fiend at a
time): AC 18, HP 60, three melee Claws of 1d8 + 9 Slashing, each followed, hit or miss,
by an optional teleport of up to 30 ft (a reminder); at 7: AC 19, HP 75. (Hand-added
rows start at level 6.)
*Covers:* `onuse`; =E `onadd` (cast, fallback), `onedit`, `viewdef` (each HP), `onuse` (each kind).

### Summon Undead
*Prereq:* Level 7 Wizard; Summon Undead learned and prepared.
1. Cast at 3rd (accept the skull); Skeletal; Trigger.
2. Remove the Concentration; cast; Putrid; Trigger. Again: Ghostly; Trigger; Edit: 4.

*Expected:* the Undead Spirit: Skeletal AC 14, HP 20, one ranged Grave Bolt (150 ft) of
2d4 + 6 Necrotic. Putrid: AC 14, HP 30, one melee Rotting Claw of 1d6 + 6 Slashing; its
Festering Aura (a creature other than you that starts its turn within 5 ft: CON save
against your DC or Poisoned until the start of its next turn) and the Claw's rider (a
Poisoned target is Paralyzed until the end of its next turn) should be reminded.
Ghostly: AC 14, HP 30, one melee Deathly Touch of 1d8 + 6 Necrotic, the target
Frightened until the end of its next turn (a reminder); at 4: AC 15, HP 40, two attacks.
*Covers:* `onuse`; =E `onadd`, `onedit`, `viewdef`, `onuse` (each form).

### Sunbeam
*Prereq:* Level 11 Wizard; Sunbeam learned and prepared.
1. Cast. Begin Combat; Take Turn → Action → "Sunbeam: new Line". End Combat; Trigger.

*Expected:* each Line alerts "CON save DC n; half damage on a success. Fail: Blinded until
the start of your next turn" and rolls 6d8 Radiant; the cast adds a Sunbeam row under
Concentration, and a new Line is a Magic action: the entry shows "Magic action".
*Covers:* `onuse`; =E `onadd`, `onuse`, `action.list`.

### Sunburst
*Prereq:* Level 15 Wizard; Sunburst learned and prepared.
1. Cast.

*Expected:* alert "CON save DC n. Fail: Blinded for 1 minute (…). Success: half damage
only"; 12d6 Radiant. Instantaneous: no row.
*Covers:* `onuse`.

### Swift Quiver
*Prereq:* Level 9 Wizard; Swift Quiver learned and prepared; a Light Crossbow (Add Item); in combat.
1. Take Turn → Bonus Action → Swift Quiver (accept "Requires a Quiver worth 1+ GP"); pick the crossbow; roll both attacks.
2. Next turn: Bonus Action → "Swift Quiver: two attacks"; crossbow. Trigger the row; dismiss the picker. Trigger; pick the Quarterstaff.
3. Remove the Concentration; cast; dismiss the picker.

*Expected:* the cast adds a Swift Quiver row and makes two Light Crossbow attacks (DEX
plus PB if proficient); the Bonus Action entry and Trigger do the same; a dismissed
picker attacks nothing. Only a weapon that fires Arrows or Bolts qualifies: the
Quarterstaff should be refused with an alert. A dismissed picker at the cast still
leaves the row (the spell is up).
*Covers:* `onuse` (pick, dismissal); =E `onuse`, `bonusaction.list`.

### Symbol
*Prereq:* Level 13 Wizard; Symbol learned and prepared.
1. Cast (accept the powders); Death; Trigger.
2. Add Effect → Symbol → each of Pain, Discord, Fear, Sleep, Stunning; Trigger each.
3. Long rest; cast; dismiss the menu.

*Expected:* alert "Symbol: noticing the glyph takes a WIS (Perception) check DC n";
"Symbol (Death)", kept until removed; Trigger: "CON save DC n; half damage on a success"
and 10d10 Necrotic. Each other row stays separate and alerts its own effect (Pain "CON
save … or Incapacitated for 1 minute", Discord "WIS save … argues…", Fear "… Frightened
… 30 ft", Sleep "… Unconscious for 10 minutes…", Stunning "… Stunned for 1 minute").
Dismissed: Symbol (Death).
*Covers:* `onuse`; =E `onadd`, `onuse` (all six).

### Synaptic Static
*Prereq:* Level 9 Wizard; Synaptic Static learned and prepared.
1. Cast.
2. Add Effect → Muddled Thoughts; "Caster's spell save DC": 14.
3. Check → Investigation; Attack → Fire Bolt; a CON save (Yes), a CON save (No), a WIS save.
4. Begin Combat; Take Turn; End Turn (repeat until it passes). Add it again, dismissing the DC prompt; Take Turn; End Turn. End Combat.

*Expected:* alert "INT save DC n; half damage on a success. On a failure, muddled…";
8d6 Psychic. The setup row shows "DC 14". Ability checks and attack rolls carry a −1d6
group; each CON save asks "Muddled: is this save to keep Concentration?" (Yes: −1d6,
No: none); the WIS save is untouched. End Turn rolls "Muddled Thoughts" (INT, DC 14); a
pass removes it. With no DC entered, the save can't be judged: End Turn should leave the
verdict to you (or ask the DC), never end the effect on its own. The 1-minute duration:
End Combat asks "Remove Muddled Thoughts?".
*Covers:* `onuse`; Muddled Thoughts `setup`, `roll.before` (each branch), `turn.end`, `combat.end`.

## T

### Telekinesis
*Prereq:* Level 9 Wizard; Telekinesis learned and prepared.
1. Cast. Begin Combat; Take Turn → Action → "Telekinesis: move". Trigger the row.

*Expected:* on the cast and each later Magic action: alert "Creature: STR save DC n or
you move it 30 ft; Restrained until the end of your next turn. Held object: …"; a
Telekinesis row under Concentration.
*Covers:* `onuse`; =E `onadd`, `onuse`, `action.list`.

### Teleport
*Prereq:* Level 13 Wizard; Teleport learned and prepared.
1. Cast: Mishap; roll; Take it. On the reopened menu: Mishap; No. Then Off Target.
2. Long rest; cast: On Target. Long rest; cast; dismiss the menu.

*Expected:* the DM's outcome is picked from the menu. Mishap: 3d10 Force to each
traveler ("Mishap: Force damage to each traveler (3d10)"), asks "Take n Force damage
yourself?" (Take it: HP drop by n through the damage pipeline), alerts "Mishap: the DM
rolls again on the table" and reopens the menu (mishaps can repeat). Off Target: 2d12
("…miles from the destination") then 1d8 ("Direction: 1 E, …") and ends. On Target and
dismissal end with nothing.
*Covers:* `onuse` (every outcome, the mishap loop).

### Thaumaturgy
*Prereq:* Fresh Wizard; Thaumaturgy learned.
1. Cast: Booming Voice. Check → Intimidation; Check → Persuasion.
2. Cast: Invisible Hand; Phantom Sound. Cast: Altered Eyes; Fire Play; then Tremors.
3. Begin Combat; End Combat.

*Expected:* "Thaumaturgy (Booming Voice)"; Intimidation gets Advantage, Persuasion
doesn't. Invisible Hand and Phantom Sound are instantaneous: no row. At most three
1-minute effects: with three rows up, Tremors alerts "Up to three 1-minute effects: end
one" and still adds its row. End Combat asks "Remove Thaumaturgy (…)?" once per row.
*Covers:* `onuse` (dismiss, instant, count); =E `roll.before`, `combat.end`.

### Thorn Whip
*Prereq:* Fresh Wizard; Thorn Whip learned.
1. Attack → Thorn Whip; Hit; roll. Again; Miss.

*Expected:* a melee spell attack; Hit rolls 1d6 Piercing then alerts "If the target is
Large or smaller, you can pull it up to 10 ft closer"; Miss alerts nothing.
*Covers:* `attack.list`, `onuse`.

### Thunderclap
*Prereq:* Level 5 Wizard; Thunderclap learned.
1. Cast.

*Expected:* alert "CON save DC n; no damage on a success"; 2d6 Thunder (1d6 below level 5).
*Covers:* `onuse`.

### Thunderous Smite
*Prereq:* Level 3 Wizard; Thunderous Smite learned and prepared; in combat.
1. Attack → Quarterstaff, Hit; pick Thunderous Smite at 1st.
2. Cast it from the Spells page at 2nd.

*Expected:* alert "Thunderous Smite: STR save DC n or pushed 10 ft away and Prone"; 2d6
Thunder joins the roll and the offer goes. From the page at 2nd: its own 3d6 Thunder roll
(+1d6 per slot level above 1). No row.
*Covers:* `roll.actions`, `onuse` (both).

### Thunderwave
*Prereq:* Level 3 Wizard; Thunderwave learned and prepared.
1. Cast at 1st; then at 2nd.

*Expected:* alert "CON save DC n; on a failure, full damage and pushed 10 ft away; …";
2d8 Thunder, 3d8 at 2nd.
*Covers:* `onuse` (upcast).

### Time Stop
*Prereq:* Level 17 Wizard; Time Stop learned and prepared; in combat.
1. Take Turn; cast; type 2 into the d4 of "Time Stop: turns in a row" (1d4 + 1 = 3). End Turn.
2. Take Turn three times, ending each turn.
3. Long rest; Begin Combat; cast; dismiss the roll. Edit: 0; End Turn.
4. Cast again (long rest); End Combat.

*Expected:* 1d4 + 1 turns in a row: a Time Stop row "Turns left 3"; the casting turn's
End Turn keeps it. Each Take Turn lowers it; at 0 alert "Time Stop: this is your last
turn before time resumes", and that turn's End Turn removes the row. A dismissed roll
still gives 2–5 turns. Edit 0 makes the next End Turn remove it; End Combat removes it.
*Covers:* `onuse` (roll, dismissal); =E `onadd`, `turn.start`, `turn.end`, `combat.end`, `onedit`, `viewdef`.

### Tiny Hut
*Prereq:* Level 5 Wizard; Tiny Hut learned and prepared.
1. Cast as a ritual. Short rest; long rest.

*Expected:* the 8-hour dome: a Tiny Hut row that survives the short rest and goes at the
long rest.
*Covers:* `onuse`; =E `longrest.end`.

### Toll the Dead
*Prereq:* Level 5 Wizard; Toll the Dead learned.
1. Cast; answer "Yes (d12)". Cast; answer "No (d8)".

*Expected:* the question reads "WIS save DC n; no damage on a success. Is the target
missing any Hit Points?"; Yes rolls 2d12 Necrotic, No 2d8 (two dice at level 5).
*Covers:* `onuse`.

### Tree Stride
*Prereq:* Level 9 Wizard; Tree Stride learned and prepared; in combat.
1. Take Turn; cast; End Turn.
2. Take Turn; Trigger the row twice; End Turn.
3. Take Turn; End Turn.

*Expected:* once on each of your turns: a row with one pip, no alert at the first End
Turn. The first Trigger spends the pip, the second is refused; End Turn alerts "Tree
Stride: end your turn outside a tree". The next turn refills it; ending without using
it alerts nothing.
*Covers:* `onuse`; =E `onuse`, `turn.end` (both).

### True Polymorph
*Prereq:* Level 17 Wizard; True Polymorph learned and prepared; no temp HP.
1. Cast; answer Other. Long rest.
2. Cast; answer You; "Hit Points of your new form": 80. Cast Magic Missile (decline).
3. Trigger the row; Cancel. Trigger; "Keep the form". Take Damage 5.
4. Check the Effects page; remove the True Polymorph row.

*Expected:* Other: alert "An unwilling creature makes a WIS save DC n" and "Spell (True
Polymorph)" under Concentration. You: temp HP 80 (the new form's HP); you can't speak or
cast: True Polymorph, Can't Speak and Can't Cast rows; Magic Missile confirms "Can't cast
spells". Cancel changes nothing. Held for the full hour, the spell lasts until dispelled
and needs no Concentration: Keep replaces the row with one not tied to the Concentration
(Can't Speak and Can't Cast still there, temp HP kept), and Concentration (True
Polymorph) ends. The damage leaves 75 temp HP. Removing the row (the spell ending) sets
temp HP to 0. (The Stored branch needs a second 9th-level slot to store it: not testable
on a Wizard.)
*Covers:* `onuse` (You, Other); =E `onadd`, `onuse` (both), `onremove` (kept and not).

### True Seeing
*Prereq:* Level 13 Wizard; True Seeing learned and prepared.
1. Cast (accept the mushroom powder); answer You. Short rest.
2. Cast; answer Other. Short rest.
3. Glyph (at 7th) storing True Seeing.

*Expected:* You: "Spell (True Seeing)" and "Truesight (120 ft)"; the 1-hour duration
ends at the short rest: both go. Other: only the Spell row. The glyph asks nothing and
adds both rows.
*Covers:* `onuse` (Stored, You, Other).

### True Strike
*Prereq:* Fresh Wizard; True Strike learned (Learn Spell).
1. Cast; dismiss the weapon picker.
2. Cast; Quarterstaff; "Deal Radiant damage instead of Bludgeoning?" Radiant; Hit.
3. Cast; Dagger; answer Weapon; Hit. At Level 5, repeat step 2.

*Expected:* dismissing does nothing. One attack with the chosen weapon, using INT
instead of STR or DEX: to-hit mod + PB; damage 1d6 + mod Radiant with the staff, 1d4 +
mod Piercing with the Dagger; at Level 5 an extra 1d6 Radiant group whichever type you
chose (2d6 at 11, 3d6 at 17).
*Covers:* `onuse` (dismissal, both types, cantrip dice).

### Tsunami
*Prereq:* Level 15 Wizard; Tsunami learned and prepared; in combat.
1. Take Turn; cast. End Turn.
2. Take Turn; Trigger; End Turn. Repeat until the row goes; on one turn Edit the dice to 2 (and once dismiss the Edit).

*Expected:* cast: alert "STR save DC n; half damage on a success", 6d10 Bludgeoning,
a row "5 d10"; the casting turn's End Turn changes nothing. At the start of each later
turn the wall moves: alert "Tsunami moves 50 ft away from you. … STR save DC n or Kd10
Bludgeoning…" with K = the row's dice (5 the first time); Trigger shows the STR DC and
rolls Kd10 (no roll at 0); each such turn's end lowers K by 1 (the wall loses 50 ft). The
End Turn after the 0d10 turn (the wall at 0 ft) ends the spell: Concentration and row go.
*Covers:* `onuse`; =E `onadd`, `turn.start`, `turn.end` (unmoved, lower, end), `onuse` (dice, none), `onedit`, `viewdef`.

## U–Z

### Unseen Servant
*Prereq:* Fresh Wizard; Unseen Servant learned.
1. Cast as a ritual. Begin Combat; Take Turn → Bonus Action → "Unseen Servant: command".
2. Short rest. Cast again; long rest.

*Expected:* an Unseen Servant row; commanding it is a Bonus Action: the entry only marks
the Bonus Action used. The 1-hour duration: each rest removes the row.
*Covers:* `onuse`; =E `bonusaction.list`, `shortrest.end`, `longrest.end`.

### Vampiric Touch
*Prereq:* Level 7 Wizard; Vampiric Touch learned and prepared; HP at least 15 below max; in combat.
1. Attack → Vampiric Touch at 3rd; Hit; before rolling damage check the actions; Roll; pick "Vampiric Touch: heal".
2. Next turn: Action → "Vampiric Touch: attack"; Hit; close without healing. Attack → Fire Bolt, Hit.
3. Remove the Concentration; cast at 4th; Hit. Trigger the row; Hit.

*Expected:* a melee spell attack and a Vampiric Touch row under Concentration; 3d6
Necrotic. You regain half the damage dealt: the heal offer shows only once the dice
have a total, heals half of it (rounded down) and then disappears. Each later turn's
Magic action repeats the 3d6 attack; Fire Bolt's damage never offers the heal. At 4th
(+1d6), cast and Trigger roll 4d6.
*Covers:* `attack.list`, `onuse`; =E `onadd`, `onuse`, `action.list`, `roll.actions`.

### Vicious Mockery
*Prereq:* Fresh Wizard; Vicious Mockery learned.
1. Cast.

*Expected:* alert "WIS save DC 13. On a failure: the damage, and Disadvantage on its next
attack roll…"; 1d6 Psychic.
*Covers:* `onuse`.

### Vitriolic Sphere
*Prereq:* Level 9 Wizard; Vitriolic Sphere learned and prepared.
1. Cast at 4th; answer No to "Did any creature fail the save?".
2. Cast at 5th; Yes. Trigger the row.

*Expected:* alert "DEX save DC n; on a success, half damage and nothing later"; 10d4
Acid (12d4 at 5th: +2d4 per slot level above 4). No adds nothing; Yes adds a Vitriolic
Sphere row; Trigger (the end of their next turn) rolls 5d4 Acid, not upcast, and the row
goes.
*Covers:* `onuse` (upcast, both answers); =E `onadd`, `onuse`.

### Wall of Fire
*Prereq:* Level 9 Wizard; Wall of Fire learned and prepared.
1. Cast at 4th; Trigger.
2. Cast at 5th (confirm the break); Trigger.
3. Remove the Concentration; Add Effect → Wall of Fire; Trigger.

*Expected:* alert "DEX save DC n; half damage on a success"; 5d8 Fire, a Wall of Fire
row; the wall's later damage has no save: Trigger rolls 5d8 Fire with no alert. At 5th:
6d8 both. Hand-added: 5d8.
*Covers:* `onuse` (upcast); =E `onadd`, `onuse` (level kept, fallback).

### Wall of Ice
*Prereq:* Level 13 Wizard; Wall of Ice learned and prepared.
1. Cast at 6th; Trigger. Cast at 7th (confirm the break); Trigger.

*Expected:* alert "DEX save DC n; half damage on a success. You pick the side…"; 10d6
Cold, a Wall of Ice row; Trigger (the frigid air) alerts "Frigid air: CON save DC n; …"
and rolls 5d6 Cold. At 7th: 12d6 (+2d6), Trigger 6d6 (+1d6).
*Covers:* `onuse` (upcast); =E `onadd`, `onuse`.

### Wall of Stone
*Prereq:* Level 9 Wizard; Wall of Stone learned and prepared.
1. Cast.

*Expected:* alert "An enclosed creature: DEX save DC n to move out with its Reaction.
Panels: AC 15, 30 HP per inch"; Concentration (Wall of Stone).
*Covers:* `onuse`.

### Wall of Thorns
*Prereq:* Level 13 Wizard; Wall of Thorns learned and prepared.
1. Cast at 6th; Trigger. Cast at 7th (confirm the break); Trigger.

*Expected:* alert "DEX save DC n; half damage on a success"; 7d8 Piercing, a Wall of
Thorns row; Trigger alerts the same and rolls 7d8 Slashing. At 7th: 8d8 both.
*Covers:* `onuse` (upcast); =E `onadd`, `onuse`.

### Warding Bond
*Prereq:* Level 3 Wizard; Warding Bond learned and prepared.
1. Cast (accept "Requires a pair of platinum rings…").
2. Trigger: "Damage the bonded creature took" 5. Trigger; dismiss.
3. Take Damage equal to your HP. Exit the death screen; heal.
4. Cast; short rest. Cast; long rest.

*Expected:* a Warding Bond row; each time the target takes damage you take the same:
5 takes 5 HP (untyped); dismissing does nothing. The spell ends if you drop to 0 HP:
the row goes. The 1-hour duration: each rest removes it.
*Covers:* `onuse`; =E `onuse` (amount, dismissal), `damage.after` (above and at 0 HP), `shortrest.end`, `longrest.end`.

### Web
*Prereq:* Level 3 Wizard; Web learned and prepared.
1. Cast.

*Expected:* alert "DEX save DC n or Restrained; to break free, an action and STR
(Athletics) DC n"; Concentration (Web).
*Covers:* `onuse`.

### Weird
*Prereq:* Level 17 Wizard; Weird learned and prepared.
1. Cast; Trigger.

*Expected:* alert "WIS save DC n. Failure: Frightened for the duration. Success: half
damage"; 10d10 Psychic and a Weird row; Trigger (a Frightened target's end-of-turn save)
alerts "WIS save DC n; on a success the spell ends on it" and rolls 5d10 Psychic.
*Covers:* `onuse`; =E `onadd`, `onuse`.

### Wind Walk
*Prereq:* Level 11 Wizard; Wind Walk learned and prepared.
1. Cast. Take Damage 10, Piercing. Add Effect → Prone: answer Immune; again: Add.
2. Begin Combat; Take Turn; Action → "Wind Walk: change form" → Cancel; again → Revert.
3. Look at the Action list. Trigger the row. Take Damage 10, Piercing. Take Turn.
4. Trigger → Cancel; Trigger → Transform. Remove the row by hand.
5. Cast again; long rest.

*Expected:* cloud form: a row "Cloud", Fly Speed 300; Resistance to B/P/S: Piercing
takes 5; Immunity to Prone: "Immune to Prone in cloud form. Add anyway?" (Immune:
nothing; Add: Prone). Take Turn alerts "Wind Walk: your only actions are Dash…". Cancel
changes nothing; Revert (1 minute, Stunned): row "Reverting", Stunned, Fly Speed 0, the
Action entry dimmed. Trigger: "the minute is up; you're in normal form", Stunned goes,
row "Normal"; Piercing then takes 10 and Take Turn alerts nothing. Transform: "Cloud",
Fly 300. Ending in cloud form (by hand): Fly 0 and alert "Wind Walk ends: if you're
flying, you descend…"; the long rest (8 hours) removes it without the alert.
*Covers:* `onuse`; =E `onadd`, `onremove` (cloud, rest), `longrest.end`, `turn.start`, `damage.before` (both), `effect.before`, `onuse` (finish, revert, return, cancels), `action.list`, `viewdef`.

### Wind Wall
*Prereq:* Level 5 Wizard; Wind Wall learned and prepared.
1. Cast.

*Expected:* alert "STR save DC n; half damage on a success"; 4d8 Bludgeoning;
Concentration (Wind Wall).
*Covers:* `onuse`.

### Wish
*Prereq:* Level 17 Wizard; Wish learned and prepared; Charmed and one Exhaustion added; HP below max.
1. Cast Wish → Duplicate a spell → Fireball. Long rest. Cast Wish → Duplicate a spell → Stoneskin; answer You. Long rest.
2. Cast Wish → Instant Health. Stress rolls: type 2 and 2 into the 2d4; type 50 into the d100.
3. Cast Magic Missile at 2nd; cast Fire Bolt.
4. Long rest: Rested. Cast Magic Missile. Long rest: No. Long rest: No.
5. Cast Wish → Resistance → Yes → Fire; 2d4 any; type 20 into the d100. Long rest.
6. Cast Wish: Cancel. Edit Wish: "Yes"; cast Wish → Another effect; dismiss both stress rolls; then Edit the Stress row's days to 1; long rest.

*Expected:* 1: a duplicated spell simply takes effect with no requirement: Fireball
resolves at 3rd with no slot (its alert and 8d6 Fire); Stoneskin asks no "Requires
diamond dust…" and adds its row. No stress either time. 2: HP full, every Greater
Restoration effect ends (Charmed gone, one Exhaustion level gone, alert "Also end a
curse…"); stress: a Wish Stress row "Days left 4" and STR 3. 3: each leveled spell until a
long rest deals 1d10 Necrotic per level to you, unreduced: a "Wish Stress: Necrotic
damage to you" 2d10 roll taken in full (temp HP and resistances ignored); Fire Bolt (a
cantrip), no damage. 4: "did you spend the day resting?" Rested counts 2 days → 2;
after a long rest casting no longer hurts; No → 1, then 0: alert "Wish Stress is over:
your Strength returns", row gone, STR back. 5: "Are you one of the ten creatures?" → a
permanent Resistance (Fire) row that outlasts everything; a d100 of 33 or lower loses
Wish: 20 alerts "You can never cast Wish again". 6: "Wish Stress: you can't cast Wish
ever again. Cast anyway?"; Cancel cancels with nothing spent. Dismissed rolls fall back
to 5 days and keep Wish; at 1 day left the next long rest ends the stress either way.
*Covers:* `cast.before`, `onedit`, `onuse` (every option, dismissals); Wish Stress `onadd`, `onremove`, `cast.after` (leveled, cantrip, rested), `longrest.end` (both answers, end), `onedit`, `viewdef`.

### Witch Bolt
*Prereq:* Level 3 Wizard; Witch Bolt learned and prepared; in combat.
1. Take Turn → Action → Witch Bolt at 1st; Miss. Look at the Bonus Action list.
2. End Turn; Take Turn → Bonus Action → "Witch Bolt: arc".
3. Remove the Concentration; cast at 2nd; Hit.

*Expected:* a ranged spell attack (2d12 Lightning on a hit); the arc holds even on a
miss: the row appears. The arc is for later turns: on the casting turn its entry ("1d12
Lightning") is dimmed, on later turns it rolls 1d12 Lightning. At 2nd a Hit rolls 3d12
(the arc stays 1d12).
*Covers:* `attack.list`, `onuse`; =E `onadd`, `turn.start`, `bonusaction.list`.

### Word of Radiance
*Prereq:* Fresh Wizard; Word of Radiance learned.
1. Cast.

*Expected:* alert "CON save DC 13; no damage on a success"; 1d6 Radiant.
*Covers:* `onuse`.

### Word of Recall
*Prereq:* Level 11 Wizard; Word of Recall learned and prepared.
1. Cast. Long rest; cast: Teleport. Long rest; cast: Designate.

*Expected:* casting with no sanctuary only designates one: a Word of Recall row and
alert "No sanctuary yet: this place is now your sanctuary", no question. Then "Teleport
to your sanctuary, or make this place your new one?": Teleport alerts "You and up to
five willing creatures within 5 ft teleport to your sanctuary"; Designate alerts "This
place is now your sanctuary". Still one row.
*Covers:* `onuse` (all branches); =E (no code).

### Wrathful Smite
*Prereq:* Level 3 Wizard; Wrathful Smite learned and prepared; in combat.
1. Attack → Quarterstaff, Hit; pick Wrathful Smite at 1st; answer Saved.
2. Attack again, Hit; Wrathful Smite at 2nd; Failed.
3. Trigger: No. Trigger: "Yes, end it".
4. Cast it from the Spells page; Failed; End Combat → Remove.

*Expected:* "Wrathful Smite: WIS save DC n or Frightened. Did the target fail?"; 1d6
Necrotic joins the roll (2d6 at 2nd); Saved adds no row, Failed a Wrathful Smite row
(Frightened until the spell ends, no Concentration). Trigger (the end of its turn) asks
"Wrathful Smite: the target repeats its WIS save (DC n). Did it succeed?"; No keeps the
row, Yes removes it. From the page: its own 1d6 Necrotic roll. The 1-minute duration:
End Combat asks "Remove Wrathful Smite?".
*Covers:* `roll.actions`, `onuse` (both answers, both contexts); =E `onadd`, `onuse`, `combat.end`.

### Zone of Truth
*Prereq:* Level 3 Wizard; Zone of Truth learned and prepared.
1. Cast. Short rest.

*Expected:* alert "CHA save DC n (entering or starting a turn there); on a failure it
can't lie deliberately"; the 10-minute duration leaves a "Spell (Zone of Truth)" row
that the short rest removes.
*Covers:* `onuse`.

## Data-only cards

These spells have no code: casting pays and leaves what their keys give. Each check is
one cast.

| Card | Check |
|---|---|
| See Invisibility | 1 hour on you: "Spell (See Invisibility)" until the next rest. |
| Spare the Dying | Instantaneous, on another creature: no row. |
| Speak with Animals | Ritual, 10 minutes: "Spell (Speak with Animals)" until the next rest. |
| Speak with Plants | 10 minutes: "Spell (Speak with Plants)" until the next rest. |
| Stone Shape | Instantaneous: no row. |
| Telepathic Bond | Ritual, 1 hour: "Spell (Telepathic Bond)" until the next rest. |
| Telepathy | 24 hours: "Spell (Telepathy)" until the next long rest. |
| Teleportation Circle | Confirms "Requires rare inks worth 50+ GP…"; the portal lasts until the end of your next turn: no row. |
| Tongues | 1 hour on whoever you touch: "Spell (Tongues)" until the next rest. |
| Transport via Plants | 1 round: no row. |
| True Resurrection | Confirms "Requires a diamond worth 25,000+ GP…"; instantaneous: no row. |
| Wall of Force | Concentration, 10 minutes: Concentration (Wall of Force) only. |
| Water Breathing | Ritual, 24 hours: "Spell (Water Breathing)" until the next long rest. |
| Water Walk | Ritual, 1 hour: "Spell (Water Walk)" until the next rest. |
| Word of Recall (effect) | The sanctuary row, checked in Word of Recall's scenario. |

## Where the code differs from the description

- **Wish**, `onuse` Duplicate branch (`0 @ : "level" ^SpellInfo ^CastAt _`): the description says a duplicated spell needs no requirements, "including costly components", but the cast doesn't set the `NoMaterial` mark, so duplicating Stoneskin, Identify, Simulacrum, Sequester… still confirms "Requires …" (src/cast.c:193). Set `"NoMaterial" ^SetApplied` before `^CastAt` (the scroll pattern, guide §F.3).
- **True Polymorph**, =E `onuse` ("Keep the form"): the description makes the spell last until dispelled once Concentration is held for the full hour, so Concentration no longer matters. The code replaces the row with an unsourced one but leaves Concentration (True Polymorph) up with nothing under it, so damage still prompts Concentration saves and the next Concentration spell asks to break it. End the Concentration as part of keeping the form.
- **Slow** (=E `turn.end`) and **Muddled Thoughts** (`turn.end`): the repeated save is against the caster's DC, but if the setup row is dismissed, dc stays 0 and `^SaveRoll` isn't judged (src/roll.c:435): it returns the total, so `1 =` removes the effect only on a total of exactly 1, and otherwise keeps it whatever the roll. Skip the save, or ask for the DC, when dc is 0.
- **Storm of Vengeance**, =E `onuse` and `turn.start`: the spell lasts 1 minute (turns 1–10). Past turn 10 `turn.start` goes silent (`10 > [ _ ] ?`) but the row and Concentration stay, and Trigger still rolls 1d6 Cold. End the spell (`^EndSpell`) when the turn passes 10.
- **Summon spells** (all nine), =E `viewdef` and `onuse`: the row shows the spirit's AC and HP and the Trigger rolls its Multiattack with your spell attack modifier; the rest of each stat block (Speed, ability scores and saves, Resistances, Immunities, senses, an attack's reach or range) is not shown. Against the stat blocks (Sources, below), the code also gets these wrong or neither rolls nor reminds them:
  - **Summon Aberration**: AC, HP and the three attacks match, and the Mind Flayer's Whispering Aura alerts your DC and rolls 2d6 Psychic. Not reminded: the Slaad's Regeneration (5 HP at the start of its turn if it has at least 1 HP) and its Claw's rider (the target can't regain HP until the start of the spirit's next turn).
  - **Summon Beast**: AC, HP and Rend match. Not reminded: Pack Tactics (Land and Water: Advantage on an attack roll against a creature within 5 ft of one of the spirit's allies that isn't Incapacitated), which changes the Rends the Trigger rolls. Flyby (Air) and Water Breathing (Water) are movement only.
  - **Summon Celestial**: AC, HP and both attacks match. Not rolled or reminded: the Radiant Mace's rider (on a hit, 1d10 temp HP to the spirit or another creature it can see within 10 ft of the target) and Healing Touch (1/day action, either form: another creature it touches regains 2d8 + the spell's level HP).
  - **Summon Construct**: AC, HP and Slam match. Not reminded: Heated Body (Metal: 1d10 Fire to a creature that hits it with a melee attack or starts its turn in a grapple with it); Stony Lethargy (Stone: a creature it can see that starts its turn within 10 ft makes a WIS save against your DC or, until the start of its next turn, can't make Opportunity Attacks and has its Speed halved), which the row's text mentions but nothing shows with the DC; Berserk Lashing (Clay: a Reaction Slam against a creature that damages it, or a move of half its Speed toward it), which the Trigger can't make as one Slam.
  - **Summon Dragon**: AC, HP, Rend and the Breath Weapon (DEX save against your DC, 2d6 of the type chosen at casting, half on a success) match, and the chosen Shared Resistance is added. Wrong: cancelling the Shared Resistance picker gives you no Resistance, though the stat block has you choose one of the spirit's.
  - **Summon Elemental**: AC, HP and the Slam's dice match. Wrong: the Slam is Bludgeoning for every element but Fire; the stat block makes it Bludgeoning for Earth only, Lightning for Air and Cold for Water.
  - **Summon Fey**: AC, HP and Fey Blade match. Not reminded: Fey Step (Bonus Action, teleport up to 30 ft) and its mood's rider: Fuming, Advantage on the spirit's next attack roll this turn (a Fey Blade the Trigger rolls); Mirthful, one creature it can see within 10 ft makes a WIS save against your DC or is Charmed by you and the spirit for 1 minute or until it takes damage; Tricksy, magical Darkness in a 10-ft Cube within 5 ft until the end of its next turn.
  - **Summon Fiend**: AC, HP, Bite and Claws match. Wrong: the Devil's Fiery Strike is rolled as a ranged attack only; the stat block makes it a melee (5 ft) or ranged (150 ft) attack. Not reminded: Death Throes (Demon: when it drops to 0 HP or the spell ends, each creature in a 10-ft Emanation makes a DEX save against your DC, 2d10 + the spell's level Fire, half on a success), which ending the Concentration doesn't mention; the Yugoloth's optional 30-ft teleport after each Claws attack, hit or miss; Magic Resistance (all three: Advantage on saves against spells and other magical effects).
  - **Summon Undead**: AC, HP and the three attacks match. Not reminded: Festering Aura (Putrid: a creature other than you that starts its turn within 5 ft makes a CON save against your DC or is Poisoned until the start of its next turn); the Rotting Claw's rider (a Poisoned target is Paralyzed until the end of its next turn); Deathly Touch's (Ghostly: the target is Frightened until the end of its next turn).
- **Swift Quiver**, `onuse` and =E `onuse` (`"weapon" ^PickAttack … ^Attack _ ^Attack _`): the description limits the attacks to a weapon that fires Arrows or Bolts, but any weapon is accepted (two Quarterstaff attacks), with no alert. Check the weapon's `ammunition` property with `^ItemInfo` and alert otherwise, as Shillelagh checks its weapon.

## Sources (summon stat blocks)

AideDD's Player's Handbook 2024 pages, fetched 2026-10-07. Spells:
https://www.aidedd.org/spell/summon-aberration,
https://www.aidedd.org/spell/summon-beast,
https://www.aidedd.org/spell/summon-celestial,
https://www.aidedd.org/spell/summon-construct,
https://www.aidedd.org/spell/summon-dragon,
https://www.aidedd.org/spell/summon-elemental,
https://www.aidedd.org/spell/summon-fey,
https://www.aidedd.org/spell/summon-fiend,
https://www.aidedd.org/spell/summon-undead.
Stat blocks:
https://www.aidedd.org/monster/aberrant-spirit,
https://www.aidedd.org/monster/bestial-spirit,
https://www.aidedd.org/monster/celestial-spirit,
https://www.aidedd.org/monster/construct-spirit,
https://www.aidedd.org/monster/draconic-spirit,
https://www.aidedd.org/monster/elemental-spirit,
https://www.aidedd.org/monster/fey-spirit,
https://www.aidedd.org/monster/fiendish-spirit,
https://www.aidedd.org/monster/undead-spirit.

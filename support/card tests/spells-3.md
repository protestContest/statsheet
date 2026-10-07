# Card tests: spells (3 of 4)

Heroism to Sanctuary. Fixtures are those of `../Testing.md`: "Level N Wizard" has
slots up to level (N+1)/2, so a spell of level L needs a Level 2L−1 Wizard. Every
spell a scenario casts is learned and prepared first (Start → Learn Spell). Where a
scenario casts a high-level spell more than once, upcast it or long rest between
casts unless the scenario says the level matters. "DC N" is your spell save DC
(`SpellSaveDC` on the stat page); "mod" is your spellcasting modifier. "Stored" branches
(a spell cast from Contingency, which skips the "Cast on yourself?" question) are
checked once, in Mage Armor.

Each *Expected* states what the card's rules text requires, as the app should show it.
Where the code doesn't do that, the last section says how it differs.

## H–L

### Heroism
*Prereq:* Fresh Wizard; Frightened added.
1. Cast Heroism; answer Yes to "Heroism on up to 1 creature(s). Are you one of them?".
2. Combat → Begin Combat; Take Turn.
3. Add Frightened: answer Immune; add it again: answer Add.
4. Remove the Concentration row. Cast Heroism again; answer No.
5. Remove the Concentration row. Add Effect → Heroism; enter 2 as the caster's modifier; Take Turn.

*Expected:* the target question counts one creature per slot level (1 at 1st). Step 1: Concentration (Heroism) and a Heroism row; you're immune to Frightened, so the Frightened you had goes. Step 2: at the start of your turn you gain Temp HP equal to your spellcasting modifier (INT mod). Step 3: adding Frightened asks "Heroism: immune to Frightened. Add anyway?": Immune adds nothing, Add adds it. Step 4: an ally is the target: a "Spell (Heroism)" row under the Concentration, and no Temp HP for you at turn start. Step 5: cast by someone else, the row asks the caster's modifier (value 2 shown); each turn start gives 2 Temp HP (a larger amount you already have is kept, since Temp HP don't stack).
*Covers:* `onuse` (both answers, level as the count), E `onadd` (cast and hand-added), `setup`, `turn.start`, `effect.before`.

### Hex
*Prereq:* Fresh Wizard; in combat.
1. Cast Hex; pick WIS from the ability menu.
2. Combat → Attack → Fire Bolt; Roll; Hit. On the damage roll pick "Hex".
3. Cast Magic Missile.
4. Take Turn → Bonus Action → "Hex: new target".
5. Cast Hex again; dismiss the ability menu ([B]).

*Expected:* "Hex (WIS)" under Concentration (Hex): the row names the ability the target has Disadvantage on checks with. An attack roll that hits the target deals an extra 1d6 Necrotic: the damage roll offers "Hex" (detail "cursed target"), which adds a 1d6 Necrotic group once and then goes. Magic Missile makes no attack roll, so its damage roll has no offer. Moving the curse after the target drops to 0 HP is a Bonus Action: the entry ("old one at 0 HP") only spends it. Step 5 replaces the row with a plain "Hex".
*Covers:* `onuse` (pick and dismiss), E `roll.actions` (attack gate, once per roll), `bonusaction.list`.

### Hideous Laughter
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.

*Expected:* an alert gives the WIS save DC N: on a failure the target is Prone and Incapacitated, repeating the save at the end of each of its turns and, with Advantage, when it takes damage; a success ends it. One creature at 1st, two at 2nd ("Up to 1 creature(s)…", "Up to 2…"). Each cast leaves only Concentration (Hideous Laughter).
*Covers:* `onuse`.

### Hold Monster
*Prereq:* Level 11 Wizard.
1. Cast at 5th; then at 6th.

*Expected:* an alert: up to 1 creature (2 at 6th) makes a WIS save DC N or is Paralyzed, repeating the save at the end of each of its turns; a Concentration row.
*Covers:* `onuse`.

### Hold Person
*Prereq:* Level 5 Wizard.
1. Cast at 2nd; then at 3rd.

*Expected:* an alert: up to 1 Humanoid (2 at 3rd) makes a WIS save DC N or is Paralyzed, repeating the save at the end of each of its turns; a Concentration row.
*Covers:* `onuse`.

### Holy Aura
*Prereq:* Level 15 Wizard.
1. Cast Holy Aura; accept "Requires a reliquary worth 1,000+ GP".
2. Dice Check → Save → DEX.
3. Health → Take Damage 5; answer that it was a Melee attack. Pass the Concentration save.
4. Take Damage 5; answer Ranged.

*Expected:* Concentration (Holy Aura) and a Holy Aura row. You have Advantage on all saves: the save opens with Advantage (two d20s). Step 3: a melee hit alerts "Holy Aura: if a Fiend or Undead hit you, it makes a CON save DC N or is Blinded until the end of its next turn" (N captured at the cast). Step 4: a ranged hit alerts nothing.
*Covers:* `onuse`, E `onadd`, `roll.before`, `damage.after` (melee and not).

### Hunger of Hadar
*Prereq:* Level 9 Wizard.
1. Cast at 3rd. Trigger its row → "Starts its turn in it: Cold"; Trigger → "Ends its turn in it: Acid".
2. Cast at 4th; the menu offers "Upcast: more Cold" / "Upcast: more Acid": pick Acid. Trigger Cold, then Acid.
3. Cast at 5th; dismiss the upcast menu. Trigger Acid.

*Expected:* no damage at the cast. Step 1: a plain "Hunger of Hadar" row; Cold (no save) rolls 2d6 Cold; Acid alerts "DEX save DC N or take the Acid damage" (no damage on a success), then rolls 2d6 Acid. Step 2: an upcast adds 1d6 per level above 3 to the type you choose: "Hunger of Hadar (Acid)"; Cold 2d6, Acid 3d6. Step 3: a plain row; Acid rolls 2d6. No upcast menu at 3rd.
*Covers:* `onuse` (base, upcast pick, dismiss), E `onadd`, `onuse` (both entries, the variant's extra dice).

### Hunter's Mark
*Prereq:* Fresh Wizard; Add Item a Light Crossbow; in combat.
1. Cast Hunter's Mark.
2. Attack with the Light Crossbow; Hit; on the damage roll pick "Hunter's Mark".
3. Dice Check → Check → Perception: pick "Hunter's Mark" before rolling.
4. Check → Survival: Roll first, then pick it.
5. Check → Stealth; then Perception with Advantage ticked by hand.
6. Take Turn → Bonus Action → "Hunter's Mark: move".

*Expected:* an attack that hits the marked target deals an extra 1d6 Force: the damage offer (detail "marked target") adds 1d6 Force once, then goes. WIS (Perception or Survival) checks to find it have Advantage: the offer ("finding quarry") ticks Advantage and goes; picked after rolling, it adds a d20 that rolls at once. Stealth gets no offer, and neither does a check that already has Advantage. Moving the mark is a Bonus Action: the entry only spends it.
*Covers:* E `roll.actions` (damage branch, Applied gate, check branch, Advantage gate, rolled die), `bonusaction.list`.

### Hypnotic Pattern
*Prereq:* Level 5 Wizard.
1. Cast it.

*Expected:* an alert: each creature in the Cube that sees the pattern makes a WIS save DC N or is Charmed (Incapacitated, Speed 0) for the duration; a Concentration row.
*Covers:* `onuse`.

### Ice Knife
*Prereq:* Level 3 Wizard.
1. Combat → Attack → Ice Knife; Roll; Hit.
2. Cast it again at 2nd from the spellbook; Miss.

*Expected:* the attack list shows "Ice Knife"; it spends a slot. A ranged spell attack: on a hit, 1d10 Piercing. Hit or miss, the shard explodes: an alert gives the DEX save DC N for the target and each creature within 5 ft (no damage on a success), then a 2d6 Cold roll (3d6 at 2nd).
*Covers:* `attack.list`, `onuse`.

### Ice Storm
*Prereq:* Level 9 Wizard.
1. Cast at 4th; then at 5th.

*Expected:* "DEX save DC N; half damage on a success", then one damage roll with two groups: 2d10 Bludgeoning and 4d6 Cold (3d10 Bludgeoning at 5th; Cold stays 4d6).
*Covers:* `onuse`.

### Imprisonment
*Prereq:* Level 17 Wizard.
1. Cast; accept "Requires a statuette…"; after the DC alert answer Saved.
2. Cast again; answer Failed; pick Chaining.
3. Cast again; Failed; dismiss the menu.

*Expected:* "WIS save DC N; on a success it's unaffected and immune for 24 hours". Saved leaves no row. Failed lets you pick one of the five restraints: "Imprisonment (Chaining)". The dismissed menu adds a plain "Imprisonment" row. The spell lasts until its trigger or a 9th-level Dispel Magic: the rows survive rests.
*Covers:* `onuse` (both answers, pick, dismiss), E `variants`/`policy`.

### Incendiary Cloud
*Prereq:* Level 15 Wizard; in combat.
1. Cast it.
2. Take Turn.
3. Trigger its row.

*Expected:* "DEX save DC N; half damage on a success", 10d8 Fire, then a Concentration row and an Incendiary Cloud row. At the start of your turn: "Incendiary Cloud moves 10 ft away from you, in a direction you choose". The Trigger (a creature entering it or ending its turn there) repeats the DEX alert (same DC) and 10d8 Fire.
*Covers:* `onuse`, E `onadd`, `turn.start`, `onuse`.

### Inflict Wounds
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.

*Expected:* "CON save DC N; half damage on a success", then 2d10 Necrotic (3d10 at 2nd).
*Covers:* `onuse`.

### Insect Plague
*Prereq:* Level 11 Wizard.
1. Cast at 5th; Trigger the row.
2. Cast at 6th; Trigger.
3. Remove the Concentration; Add Effect → Insect Plague; Trigger.

*Expected:* a CON save alert (half on a success) and 4d10 Piercing at the cast and on each Trigger; at 6th, 5d10 both times (the cast's level is kept). The hand-added row rolls the base 4d10.
*Covers:* `onuse`, E `onadd`, `onuse` (captured level and the fallback).

### Instant Summons
*Prereq:* Level 11 Wizard; in combat for step 3.
1. Cast it as a ritual; accept "Requires a sapphire…". Cast it again.
2. Trigger one row.
3. Take Turn → Action → "Crush the sapphire".

*Expected:* a ritual spends no slot: "Instant Summons ×2" (one per marked object and sapphire). Crushing a sapphire is a Magic action: each use alerts "The object appears in your hand, or you learn who holds it and where" and that spell ends (×1, then gone). The spell stays known.
*Covers:* `onuse`, E `onuse` (`^EndSpell` without Concentration), `action.list`.

### Invisibility
*Prereq:* Level 5 Wizard.
1. Cast at 2nd; answer Yes to "Invisibility: 1 creature(s). Are you one of them?".
2. Combat → Attack → Fire Bolt; Roll.
3. Remove the Concentration. Cast at 3rd (the prompt says 2 creatures); Yes. Cast Light.
4. Cast at 2nd; answer No.

*Expected:* step 1: Concentration (Invisibility), an Invisibility row and Invisible. Step 2: the spell ends right after the target makes an attack roll: Invisibility and Invisible go, and with you its only target the Concentration (Invisibility) goes too. Step 3: casting Light removes your Invisibility and Invisible the same way; with a second target the Concentration stays. Step 4: "Spell (Invisibility)" under the Concentration, no Invisible.
*Covers:* `onuse` (count, both answers), E `onadd`, `roll.after`, `cast.after`.

### Irresistible Dance
*Prereq:* Level 11 Wizard.
1. Cast it.
2. Attack → Fire Bolt: pick "Irresistible Dance" before rolling; Roll.
3. Attack again: Roll first; then attack once with Advantage ticked by hand; then roll a plain check.

*Expected:* Concentration and an Irresistible Dance row, then "WIS save DC N. Fail: Charmed and dancing…". Only a target that failed is Charmed, and attack rolls against it have Advantage: the offer ("Charmed dancer") ticks Advantage; on a success the target only dances until the end of its next turn and gives no Advantage. No offer after the d20 rolls, with Advantage set, or on a check.
*Covers:* `onuse`, E `roll.actions` (every gate).

### Jump
*Prereq:* Fresh Wizard.
1. Cast; Yes to "Jump on up to 1 creature(s)…".
2. Begin Combat; End Combat: Keep. Begin and End Combat again: Remove.
3. Cast; answer No.

*Expected:* a Jump row (1 minute, no Concentration). End Combat asks "Jump lasts 1 minute. Remove it?": Keep keeps it, Remove removes it. No adds "Spell (Jump)".
*Covers:* `onuse` (both answers), E `combat.end`.

### Knock
*Prereq:* Level 3 Wizard.
1. Cast it.

*Expected:* "Knock: a loud knock, audible up to 300 ft, emanates from the target"; no row (instantaneous).
*Covers:* `onuse`.

### Lesser Restoration
*Prereq:* Level 5 Wizard; Blinded added, Poisoned added twice.
1. Cast; answer Other.
2. Cast; You; pick Poisoned.
3. Cast; You; dismiss the menu.
4. Remove Blinded; cast; You.

*Expected:* it ends one condition: Blinded, Deafened, Paralyzed or Poisoned. Other changes nothing on you. The menu lists only the ones you have (Blinded, Poisoned); Poisoned ends the condition (both instances go). Dismissing removes nothing. With none of the four: "You have none of these conditions".
*Covers:* `onuse` (every branch).

### Levitate
*Prereq:* Level 3 Wizard.
1. Cast it.

*Expected:* "An unwilling creature makes a CON save DC N; on a success it's unaffected"; a Concentration row.
*Covers:* `onuse`.

### Light
*Prereq:* Fresh Wizard.
1. Cast Light; cast it again.
2. Short Rest. Cast; Long Rest.

*Expected:* one Light row after both casts (the spell ends if you cast it again). It lasts 1 hour: each rest removes it.
*Covers:* `onuse`, E `shortrest.end`, `longrest.end`.

### Lightning Arrow
*Prereq:* Level 7 Wizard; Add Item a Light Crossbow.
1. Attack with the Light Crossbow: no offer before rolling. Roll; pick "Lightning Arrow"; answer Hit.
2. Attack again; Roll; Lightning Arrow; answer Miss.
3. Attack with the Quarterstaff; Roll.
4. Cast Lightning Arrow at 4th from the spellbook; Hit.

*Expected:* the spell is cast as a ranged weapon attack hits or misses. Step 1 spends a 3rd-level slot: the target takes 4d8 Lightning instead of the attack's damage; then "Within 10 ft of the target: DEX save DC N, half damage on a success" and 2d8 Lightning; the attack then closes with no crossbow damage. Step 2: a miss alerts "A miss: the target takes half of this damage" before the 4d8. The melee attack has no offer. Step 4: 5d8 and 3d8, nothing closed.
*Covers:* `roll.actions` (ranged weapon gate, rolled gate), `onuse` (hit, miss, upcast, the attack's `^EndRoll`).

### Lightning Bolt
*Prereq:* Level 7 Wizard.
1. Cast at 3rd; then at 4th.

*Expected:* "DEX save DC N; half damage on a success"; 8d6 Lightning (9d6 at 4th).
*Covers:* `onuse`.

### Longstrider
*Prereq:* Fresh Wizard.
1. Cast; Yes to "Longstrider: 1 target(s)…". Short Rest.
2. Cast; No. Short Rest.

*Expected:* your Speed is 10 ft higher (a Longstrider row) for 1 hour: the rest removes it and Speed returns. No adds "Spell (Longstrider)", which the short rest removes.
*Covers:* `onuse`, E `onadd`, `onremove`, `shortrest.end` (`longrest.end` is the same code).

## M–O

### Mage Armor
*Prereq:* Fresh Wizard; Add Item Leather Armor.
1. Cast; You. Equip the Leather Armor.
2. With the armor on, cast; You.
3. Still armored, Add Effect → Mage Armor; remove it.
4. Unequip; cast; Other. Cast; You. Long Rest.
5. Optional (Level 14 Evoker of Testing 6.4): Contingency storing Mage Armor; Trigger it.

*Expected:* your base AC becomes 13 + DEX with a Mage Armor row; donning armor ends the spell: the row goes (AC 11 + DEX in the leather). Step 2: the target must not wear armor: "You're wearing armor, so Mage Armor has no effect on you", no row. Step 3: AC doesn't change when it's added or removed. Step 4: "Spell (Mage Armor)" and Mage Armor; 8 hours, so the long rest removes both. Step 5: no "Cast on yourself?" question; the effect is added.
*Covers:* `onuse` (Stored, You, Other, armored), E `onadd` (both branches), `onremove` (guarded), `equip.after`, `longrest.end`.

### Mage Hand
*Prereq:* Fresh Wizard.
1. Cast Mage Hand twice. Begin Combat; Take Turn → Action → "Control Mage Hand".
2. End Combat: Keep. Long Rest.

*Expected:* one Mage Hand row (casting again replaces the hand). Controlling it again is a Magic action: the entry alerts "Manipulate an object… move the hand up to 30 ft". It lasts 1 minute: End Combat asks "Remove Mage Hand?"; the long rest removes it.
*Covers:* `onuse`, E `action.list`, `combat.end`, `longrest.end`.

### Magic Circle
*Prereq:* Level 9 Wizard.
1. Cast at 3rd; accept "Requires salt and powdered silver…". Cast at 5th.
2. Short Rest. Long Rest.

*Expected:* "Magic Circle lasts 1 hr. Chosen creature types: CHA save DC N…", then "lasts 3 hr" (+1 hour per level above 3); two "Spell (Magic Circle)" rows. The 1-hour row goes at the short rest; the 3-hour one outlasts it and goes at the long rest.
*Covers:* `onuse`.

### Magic Jar
*Prereq:* Level 11 Wizard.
1. Cast; accept the gem's confirm.
2. Trigger → "Possess a Humanoid": answer Resisted. Again: Possessed.
3. Trigger → "Back to the container".
4. Trigger → "The host body died": roll the CHA save. When it succeeds: Can't Move again. When it fails: "Magic Jar: you die": Cancel.
5. Trigger → "Return to your body".

*Expected:* a Magic Jar row; in the container you can't move: Can't Move (Speed 0). Possess asks "It makes a CHA save DC N. Did it fail?": Resisted changes nothing, Possessed removes Can't Move (you control the host). Back to the container restores exactly one Can't Move. The host's death calls for a CHA save against your own DC, titled "Magic Jar: your host body died": a success returns you to the container; dismissing it changes nothing. Returning to your body ends the spell: "Magic Jar ends: your soul returns…" and both rows go. (Die on the failure opens the death screen, dead.)
*Covers:* `onuse`, E `onadd`, `onremove`, `onuse` (every menu entry and save outcome).

### Magic Missile
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.

*Expected:* three darts of 1d4 + 1 Force, one more per level above 1: "3 darts, 1d4 + 1 Force each…", then a 3d4+3 Force roll; at 2nd, 4 darts and 4d4+4.
*Covers:* `onuse`.

### Magic Weapon
*Prereq:* Level 5 Wizard (its Quarterstaff and Daggers); Add Item Quarterstaff (+1).
1. Cast at 2nd; Yes; pick the plain Quarterstaff.
2. Attack with it; then with a Dagger.
3. Cast at 3rd; Yes; pick the Quarterstaff (+1).
4. Edit the row; pick the Quarterstaff (+1); attack with it. Edit; pick the plain Quarterstaff; attack with it.
5. Cast at 2nd; No. Short Rest.

*Expected:* "Magic Weapon (+1)"; the plain Quarterstaff's attack and damage rolls each get a +1 group, the Dagger's none. Step 3: only a nonmagical weapon can be the target: "That weapon is already magic: no bonus", and casting again ends the old spell: "Magic Weapon (+2)" (+2 for a 3rd–5th slot) replaces the old row with no weapon set (no bonus anywhere). Step 4: the Quarterstaff (+1) still gets no spell bonus; the plain Quarterstaff gets +2. Step 5: a (+1) row with no weapon; 1 hour, so the short rest removes it. A dismissed weapon picker also leaves no weapon. (At 6th, Level 11: +3.)
*Covers:* `onuse` (bonus by level, yes/no, already magic, dismissed), E `onadd`, `onedit`, `roll.before`, `shortrest.end`, `longrest.end`.

### Major Image
*Prereq:* Level 7 Wizard.
1. Cast at 3rd.
2. Cast at 4th.
3. Cast Magic Missile at 3rd.

*Expected:* step 1: Concentration (Major Image) and "Major Image: a Study action and an INT (Investigation) check DC N sees through it". Step 2: at 4th+ the spell lasts until dispelled without Concentration: no "Breaks concentration" confirm, and a Major Image row with no new Concentration (the first stays). Step 3 casts normally.
*Covers:* `cast.before` (other spell, level 3, level 4+), `onuse` (both branches).

### Mass Cure Wounds
*Prereq:* Level 11 Wizard, below max HP.
1. Cast at 5th; answer You. Cast at 6th.

*Expected:* the heal roll asks the target; 5d8 + mod heals you (6d8 + mod at 6th).
*Covers:* `onuse`.

### Mass Heal
*Prereq:* Level 17 Wizard below max HP; Blinded, Deafened, Poisoned and Prone added.
1. Cast; enter 10.
2. Long Rest; re-add Blinded; cast; enter 0.

*Expected:* you divide 700 HP: "690 Hit Points left to divide among the others"; you heal 10 (never past max); a creature it heals loses Blinded, Deafened and Poisoned, so those go and Prone stays. With 0 you aren't healed: "700 Hit Points left…", Blinded stays.
*Covers:* `onuse` (both branches).

### Mass Healing Word
*Prereq:* Level 7 Wizard, below max HP.
1. Cast at 3rd; You. Cast at 4th.

*Expected:* 2d4 + mod (3d4 + mod at 4th), asking the target.
*Covers:* `onuse`.

### Mass Suggestion
*Prereq:* Level 13 Wizard.
1. Cast at 6th; then at 7th. Long Rest.

*Expected:* "Up to 12 creatures: WIS save DC N or Charmed for 24 hours…", then "for 10 days"; each leaves a "Spell (Mass Suggestion)" row. The long rest removes the 24-hour row; the 10-day one stays (removed by hand).
*Covers:* `onuse`.

### Meld into Stone
*Prereq:* Level 5 Wizard.
1. Cast it as a ritual.
2. Check → Perception: answer Hearing; again: Sight. Check → Stealth.
3. Trigger → "Leave the stone". Cast; Trigger; dismiss.
4. Trigger → "Expelled: stone damaged".
5. Cast; Trigger → "Expelled: stone destroyed".
6. Cast; Long Rest.

*Expected:* a row and Can't Move (you can't move except to leave). Perception checks to hear outside have Disadvantage: Perception asks "Does the check rely on…": Hearing gives Disadvantage, Sight doesn't; Stealth asks nothing. Leaving ends the spell: the row and Can't Move go with no damage; dismiss does nothing. Partial destruction expels you with 6d6 Force: "Meld into Stone: 6d6 Force" is rolled and you take the total as Force; complete destruction deals 50 Force (a Level 5 Wizard drops to 0: Exit the death screen and heal). Expelled, you're Prone and the rows end. 8 hours: the long rest removes the row.
*Covers:* `onuse`, E `onadd`, `roll.before`, `onuse` (every entry), `longrest.end`.

### Meteor Swarm
*Prereq:* Level 17 Wizard.
1. Cast it.

*Expected:* "DEX save DC N; half damage on a success. A creature in several Spheres is affected once", then one roll with 20d6 Fire and 20d6 Bludgeoning groups.
*Covers:* `onuse`.

### Mind Blank
*Prereq:* Level 15 Wizard; Charmed added.
1. Cast; You.
2. Add Charmed: Immune. Take Damage 10; answer Psychic.
3. Long Rest. Cast; Other. Long Rest.

*Expected:* immunity to Charmed and Psychic damage: Charmed goes; a Mind Blank row and Immunity (Psychic). "Mind Blank: immune to Charmed. Add anyway?": Immune adds nothing. Psychic damage is 0. 24 hours: the long rest removes both rows. Other adds "Spell (Mind Blank)", which the long rest removes.
*Covers:* `onuse`, E `onadd`, `effect.before`, `longrest.end`.

### Mind Sliver
*Prereq:* Fresh Wizard; later Level 5.
1. Cast it.

*Expected:* "INT save DC N; on a failure it also subtracts 1d4…", then 1d6 Psychic (taken only on a failure; 2d6 at Level 5); no row.
*Covers:* `onuse`.

### Mind Spike
*Prereq:* Level 5 Wizard.
1. Cast at 2nd; then at 3rd.

*Expected:* "WIS save DC N; half damage on a success. On a failure you know where it is…"; 3d8 Psychic (4d8 at 3rd); a Concentration row.
*Covers:* `onuse`.

### Minor Illusion
*Prereq:* Fresh Wizard.
1. Cast it twice.
2. Begin Combat; End Combat: Remove.

*Expected:* "A creature that Studies it discerns the illusion with INT (Investigation) DC N"; one Minor Illusion row (casting again ends the first). It lasts 1 minute: End Combat asks "Remove Minor Illusion?" and Remove takes it.
*Covers:* `onuse`, E `combat.end`.

### Mirror Image
*Prereq:* Level 3 Wizard.
1. Cast it.
2. Take Damage 5; answer that it wasn't an attack.
3. Take Damage 5; answer Melee. Repeat until all three duplicates are used, answering Duplicate once and Me once along the way.
4. Cast again; Edit the row to 1. Begin and End Combat: Remove.

*Expected:* a row with 3 pips. Duplicates ignore damage that isn't from an attack hit: it's taken in full. On an attack hit, a d6 per remaining duplicate is rolled: none at 3+ alerts "No duplicate rolled 3+", full damage. Otherwise "A duplicate is hit instead…": Duplicate takes 0 damage and destroys one (a pip), Me (the attacker is Blinded or has Blindsight or Truesight) takes full damage and keeps it. The spell ends when the last duplicate goes. Edit sets 1 pip; 1 minute: End Combat asks "Remove Mirror Image?".
*Covers:* `onuse`, E `viewdef`, `damage.before` (every branch), `onedit`, `combat.end`.

### Mislead
*Prereq:* Level 9 Wizard; in combat.
1. Cast it. Take Turn → Action → "Mislead: move your double".
2. Attack → Fire Bolt; Roll.
3. Remove the Concentration; cast again; cast Light.

*Expected:* Concentration (Mislead), a Mislead row and Invisible. Moving the double is a Magic action: "Your double moves up to 60 ft…" (twice your Speed). The invisibility (not the double) ends after an attack roll or a cast: Fire Bolt removes Invisible only, and so does casting Light; the Mislead row and Concentration stay.
*Covers:* `onuse`, E `onadd`, `action.list`, `roll.after`, `cast.after`.

### Modify Memory
*Prereq:* Level 11 Wizard.
1. Cast at 5th; then at 6th.

*Expected:* "WIS save DC N (Advantage if you're fighting it), or Charmed and Incapacitated. Alter an event of up to 10 minutes from 24 hours ago", then "7 days ago"; a Concentration row.
*Covers:* `onuse`.

### Moonbeam
*Prereq:* Level 5 Wizard; in combat.
1. Cast at 2nd; Trigger the row.
2. Take Turn → Action → Move Moonbeam: No; again: Yes.
3. Cast at 3rd; Trigger. Remove Concentration; Add Effect → Moonbeam; Trigger.

*Expected:* a CON save alert (half on a success) and 2d10 Radiant at the cast and on each Trigger. Moving the Cylinder is a Magic action: "Moved up to 60 ft. Did it move into a creature's space?": No does nothing, Yes makes that creature save, as the Trigger. At 3rd, 3d10 both times; hand-added, 2d10.
*Covers:* `onuse`, E `onadd`, `onuse`, `action.list`.

### Pass without Trace
*Prereq:* Level 3 Wizard.
1. Cast. Check → Stealth; Check → Perception.

*Expected:* a row under Concentration; DEX (Stealth) checks get a +10 group, Perception none.
*Covers:* `onuse`, E `roll.before`.

### Phantasmal Force
*Prereq:* Level 3 Wizard; in combat.
1. Cast; answer Saved.
2. Cast; answer Failed.
3. Take Turn: No. End Turn; Take Turn: Roll 2d8.
4. Trigger the row.

*Expected:* "INT save DC N. Did the target succeed (the spell fails)?": Saved ends the spell (no Concentration); Failed leaves Concentration and a row. On each of your turns the phantasm can deal 2d8 Psychic: the turn start asks "Phantasmal Force (Study DC N): does the phantasm harm the target this turn?"; Roll 2d8 and the Trigger roll 2d8 Psychic.
*Covers:* `onuse` (both answers), E `onadd`, `onuse`, `turn.start` (both answers).

### Phantasmal Killer
*Prereq:* Level 9 Wizard.
1. Cast at 4th; answer Saved.
2. Cast at 4th; Failed. Trigger: Failed; Trigger: Saved.
3. Cast at 5th; Failed; Trigger: Failed.

*Expected:* "WIS save DC N; half damage on a success" and 4d10 Psychic, then "Did it succeed (the spell ends)?"; Saved ends it (no row). The Trigger is the save at the end of each of its turns: "End of its turn: WIS save DC N. Did it succeed?": Failed rolls the damage again, 4d10 (5d10 for the 5th-level cast); Saved ends the Concentration and the row.
*Covers:* `onuse` (both answers), E `onadd`, `onuse` (both answers).

## P–S

### Planar Ally
*Prereq:* Level 17 Wizard with 50 Gold.
1. Cast; enter 0. Cast; enter 10; Pay. Cast; enter 100000.

*Expected:* the payment you agree on is spent: 0 spends nothing; 10 confirms and spends 10 Gold; 100000 alerts you're short and spends nothing. No row (instantaneous).
*Covers:* `onuse`.

### Planar Binding
*Prereq:* Level 11 Wizard.
1. Cast at 5th; accept the jewel's confirm. Cast at 6th. Long Rest.

*Expected:* "CHA save DC N, or the creature is bound to serve you for 24 hours", then "10 days"; two "Spell (Planar Binding)" rows. The long rest removes the 24-hour row; the 10-day one stays (removed by hand).
*Covers:* `onuse`.

### Poison Spray
*Prereq:* Fresh Wizard; later Level 5.
1. Combat → Attack → Poison Spray; Hit.

*Expected:* a ranged spell attack; on a hit 1d12 Poison (2d12 at Level 5).
*Covers:* `attack.list`, `onuse`.

### Polymorph
*Prereq:* Level 9 Wizard.
1. Cast; Other.
2. Cast (Cast through "Breaks concentration"); You; enter 11.
3. Cast Fire Bolt; Cancel.
4. Take Damage 5; pass the Concentration save. Take Damage 8.
5. Cast; You; 20. Remove the Concentration row.

*Expected:* Other: "WIS save DC N" and "Spell (Polymorph)". You: Temp HP equal to the Beast form's HP (11), a Polymorph row, and you can't speak or cast spells (Can't Speak, Can't Cast); Fire Bolt confirms "Can't cast spells". 5 damage leaves 6 Temp HP; the 8 takes the rest plus 2 HP, and with no Temp HP left the spell ends: "Polymorph ends: your form's Temporary HP are gone" and every row goes. Step 5: any Temp HP left vanish when the spell ends: 0 after the Concentration goes.
*Covers:* `onuse` (both answers), E `onadd`, `damage.after`, `onremove`.

### Power Word Fortify
*Prereq:* Level 13 Wizard.
1. Cast; enter 30. Long Rest; cast; enter 0.

*Expected:* "Divide 120 Temporary HP among up to six creatures…"; Temp HP 30; 0 changes nothing.
*Covers:* `onuse`.

### Power Word Heal
*Prereq:* Level 17 Wizard below max HP; Charmed, Frightened, Paralyzed, Poisoned, Stunned and Prone added; in combat.
1. Cast; You; Stand up.
2. Long Rest; add Prone; Begin Combat; React → Shield; cast; You.
3. Later casts: Other; You with Prone and the reaction free: Stay Prone.

*Expected:* step 1: HP to max; Charmed, Frightened, Paralyzed, Poisoned and Stunned end (and their Incapacitated); a Prone target can use its Reaction to stand up: "Use your Reaction to stand up?": Stand up removes Prone and marks the reaction used. Step 2: no question (reaction used), Prone stays. Other changes nothing on you; Stay Prone keeps Prone.
*Covers:* `onuse` (every branch).

### Power Word Kill
*Prereq:* Level 17 Wizard.
1. Cast; "100 or fewer". Long Rest; cast; More.

*Expected:* "Does the target have more than 100 Hit Points? (100 or fewer: it dies)": 100 or fewer rolls nothing; More rolls 12d12 Psychic.
*Covers:* `onuse`.

### Power Word Stun
*Prereq:* Level 15 Wizard.
1. Cast it.

*Expected:* "150 HP or fewer: Stunned (a CON save DC N at the end of each of its turns ends it). Otherwise its Speed is 0 until the start of your next turn"; no row.
*Covers:* `onuse`.

### Prayer of Healing
*Prereq:* Level 5 Wizard below max HP.
1. Cast at 2nd; Yes.
2. Cast at 3rd; Yes.
3. Cast at 2nd; No. Long Rest.

*Expected:* "Up to 5 creatures. Are you one of them?". Step 1: you gain a Short Rest's benefits ("…take a Short Rest to spend Hit Dice"), a Prayer of Healing row, and a 2d8 heal roll (no modifier) with target Both that heals you. Step 2: a creature can't be affected again until it finishes a Long Rest: "You can't be affected again until you finish a Long Rest", then a 3d8 roll with target Other (your HP unchanged). Step 3: 2d8 Other. The long rest removes the row.
*Covers:* `onuse` (yes, already affected, no; upcast), E `longrest.end`.

### Prestidigitation
*Prereq:* Fresh Wizard.
1. Cast: Instantaneous. Cast: dismiss.
2. Cast Minor Sensation; cast Magic Mark twice.
3. Begin Combat; Take Turn; cast Minor Creation (fourth). End Turn; Take Turn; End Turn.
4. Cast Minor Creation; End Combat.
5. Short Rest.

*Expected:* step 1 adds nothing (instantaneous effects leave no row). Step 2: "Prestidigitation (Minor Sensation)" and "(Magic Mark) ×2". Step 3: only three lasting effects at a time: "Up to three lasting effects at a time: end one", and Minor Creation is still added; it lasts until the end of your next turn: it survives the turn it was cast in and goes at the end of the next one. Step 4: End Combat removes it. Sensations and marks last 1 hour: the short rest removes every Prestidigitation row.
*Covers:* `onuse` (every menu path, the cap alert), E `turn.start`, `turn.end`, `combat.end`, `shortrest.end` (`longrest.end` is the same code).

### Prismatic Spray
*Prereq:* Level 13 Wizard.
1. Cast. On each "Prismatic Spray: ray (1d8)" roll, type the die: 1, then 5, 6, 7, 8, answering Roll between them; then Done.
2. Long Rest; cast; dismiss the ray roll.

*Expected:* "DEX save DC N. Roll a ray for each target", which should also say that rays 1–5 deal half damage on a success. 1 (Red) rolls 12d6 Fire, 5 (Blue) 12d6 Cold; 6 alerts Indigo (Restrained, CON saves: three successes end it, three failures Petrify), 7 Violet (Blinded, a WIS save at the start of your next turn), 8 "Special: two rays strike this target…". "Roll another ray?" loops on Roll and stops on Done; a dismissed ray ends the spell.
*Covers:* `onuse` (every ray, loop, dismiss).

### Prismatic Wall
*Prereq:* Level 17 Wizard.
1. Cast. Trigger: Red; Trigger: Blue; Trigger: Indigo; Trigger: Violet; Trigger: Glare; Trigger: dismiss.
2. Short Rest.

*Expected:* a row (10 minutes, no Concentration). Red: "DEX save DC N; half damage on a success", 12d6 Fire; Blue: 12d6 Cold; Indigo: DEX save or Restrained, with the three-of-a-kind CON saves; Violet: DEX save or Blinded, then a WIS save at the start of your next turn; Glare: "CON save DC N or Blinded for 1 minute"; dismissing does nothing. The rest removes the row.
*Covers:* `onuse`, E `onadd`, `onuse` (every branch), `shortrest.end`, `longrest.end`.

### Private Sanctum
*Prereq:* Level 9 Wizard.
1. Cast at 4th; then at 5th. Long Rest.

*Expected:* "Private Sanctum: a Cube 5 to 100 feet on a side", then "200 feet" (+100 ft per level above 4); "Spell (Private Sanctum)" rows; 24 hours: the long rest removes them.
*Covers:* `onuse`.

### Produce Flame
*Prereq:* Fresh Wizard; in combat.
1. Cast it twice.
2. Take Turn → Action → "Produce Flame: hurl". Trigger the row.
3. Short Rest.

*Expected:* one Produce Flame row (casting again ends the first). Hurling is a Magic action: each hurl is a "Produce Flame" ranged spell attack for 1d8 Fire (2d8 at Level 5) that spends no slot and leaves the flame. 10 minutes: the rest removes the row.
*Covers:* `onuse`, E `onadd`, `onuse`, `action.list`, `shortrest.end`, `longrest.end`.

### Programmed Illusion
*Prereq:* Level 11 Wizard.
1. Cast; accept "Requires jade dust…". Long Rest; cast again. Trigger one. Long Rest.

*Expected:* "Programmed Illusion ×2"; the Trigger alerts "…INT (Investigation) check against DC N"; until dispelled: the rows survive the rests.
*Covers:* `onuse`, E `onadd`, `onuse`.

### Project Image
*Prereq:* Level 13 Wizard; in combat.
1. Cast; accept the statuette's confirm. Take Turn → Action → "Project Image: act".

*Expected:* Concentration, a Project Image row, then "Project Image: a Study action and an INT (Investigation) check DC N sees through it". Moving the copy is a Magic action: the entry ("move 60 ft, speak") only spends the Action.
*Covers:* `onuse`, E `action.list`.

### Protection from Energy
*Prereq:* Level 7 Wizard.
1. Cast; You; Fire. Take Damage 10; Fire.
2. Cast; You; dismiss. Cast; Other.

*Expected:* the menu lists Acid, Cold, Fire, Lightning, Thunder; Resistance (Fire) under Concentration halves the damage to 5. Dismissing leaves only the Concentration. Other adds "Spell (Protection from Energy)".
*Covers:* `onuse` (every branch).

### Protection from Evil and Good
*Prereq:* Fresh Wizard.
1. Cast; accept "Requires a flask of Holy Water…"; You.
2. Add Charmed: answer Yes to "Aberration, Celestial, … source?". Add Charmed again: No.
3. Dice Check → Save → WIS: answer Charmed as the condition, then Yes.
4. Save → WIS: answer no condition. Remove Charmed; Save → WIS.
5. Cast; Other.

*Expected:* you can't be Charmed or Frightened by those creature types: step 2: Yes prevents Charmed, No adds it. Already Charmed by one, you have Advantage on a new save against it: step 3: Advantage. Step 4: no source question and no Advantage; without Charmed or Frightened no condition question either. Step 5: "Spell (Protection from Evil and Good)".
*Covers:* `onuse`, E `effect.before`, `roll.before` (every gate).

### Protection from Poison
*Prereq:* Level 3 Wizard; Poisoned added.
1. Cast; You.
2. Save → CON: answer Poisoned. Save → CON: answer no condition.
3. Take Damage 10; Poison. Short Rest.
4. Add Poisoned; cast; Other.

*Expected:* the spell ends Poisoned: it goes; a row and Resistance (Poison). Saves to avoid or end Poisoned have Advantage, others don't. Poison damage is halved to 5. 1 hour: the rest removes both rows. Other adds "Spell (Protection from Poison)" and your Poisoned stays.
*Covers:* `onuse` (both answers), E `onadd`, `roll.before`, `shortrest.end`, `longrest.end`.

### Raise Dead
*Prereq:* Level 9 Wizard.
1. Cast; accept "Requires a diamond…".
2. Add Effect → Raise Dead. Roll a check, a save and a Fire Bolt attack and its damage.
3. Long Rest. Edit: 1. Long Rest.
4. Add Effect → Raise Dead; Edit: 0.

*Expected:* the cast spends a slot and adds nothing (the raised creature isn't you). The row shows "Penalty 4": D20 Tests take a −4 penalty, so the check, save and attack each get a −4 group, the damage roll none. Each Long Rest reduces it by 1: the rest makes it 3; Edit sets 1; the next rest removes the row. Step 4: a penalty of 0 is no penalty: the row goes (or Edit doesn't offer 0).
*Covers:* E `viewdef`, `roll.before`, `longrest.end`, `onedit`.

### Ray of Enfeeblement
*Prereq:* Level 3 Wizard.
1. Cast; Saved. Cast; Failed.

*Expected:* "CON save DC N. Success: Disadvantage on its next attack roll before your next turn. Failure: … Did it save?": Saved leaves no Concentration (nothing lasts past that attack); Failed keeps it (it repeats the save at the end of each of its turns).
*Covers:* `onuse`.

### Ray of Frost
*Prereq:* Fresh Wizard.
1. Attack → Ray of Frost: once a hit, once a miss.

*Expected:* hit: 1d8 Cold, then "Ray of Frost: the target's Speed is 10 ft lower until the start of your next turn"; miss: no damage, no alert.
*Covers:* `attack.list`, `onuse`.

### Ray of Sickness
*Prereq:* Level 3 Wizard.
1. Attack → Ray of Sickness; Hit. Attack again; Miss.
2. Cast it at 2nd from the spellbook; Hit.

*Expected:* hit: 2d8 Poison, then "…has the Poisoned condition until the end of your next turn"; a miss rolls nothing and shows no alert. At 2nd: 3d8.
*Covers:* `attack.list`, `onuse`.

### Regal Presence
*Prereq:* Level 9 Wizard.
1. Cast; Trigger the row.

*Expected:* Concentration and a Regal Presence row (the tiara isn't priced: no material confirm); the Trigger alerts "WIS save DC N: 4d6 Psychic, Prone and a 10-ft push on a failure; half damage only on a success" and rolls 4d6 Psychic.
*Covers:* `onuse`, E `onadd`, `onuse`.

### Regenerate
*Prereq:* Level 15 Wizard below max HP.
1. Cast; Other. Cast; You.
2. Begin Combat; Take Turn.
3. Trigger: 5. Trigger: dismiss. Short Rest.

*Expected:* the target regains 4d8 + 15: Other: a 4d8+15 roll that heals no one, and "Spell (Regenerate)". You: 4d8+15 heals you; a Regenerate row. Then 1 HP at the start of each of your turns: +1 HP; "Rounds passed outside combat (1 HP each)" 5 gives +5, dismissing nothing. 1 hour: the rest removes the rows.
*Covers:* `onuse` (both answers), E `turn.start`, `onuse`, `shortrest.end`, `longrest.end`.

### Reincarnate
*Prereq:* Level 9 Wizard.
1. Cast; Cancel at "Dead no longer than 10 days?".
2. Cast; Cast; accept the oils; on "Reincarnate: species" type 6.
3. Cast Magic Missile.

*Expected:* Cancel stops the cast before the material confirm, spending nothing. A 1d10 picks the species from the table: 6 gives "The new body is Goliath (or the DM picks…)" (a dismissed roll alerts nothing). Magic Missile isn't asked.
*Covers:* `cast.before` (own and other spell), `onuse`.

### Resilient Sphere
*Prereq:* Level 9 Wizard.
1. Cast; Other.
2. Cast; You. Take Damage 10: Yes. Take Damage 10: No.
3. Attack → Fire Bolt; Hit.

*Expected:* Other: "DEX save DC N if unwilling" and "Spell (Resilient Sphere)". You: a row; nothing from outside can damage you: "Is this damage from outside the sphere?": Yes takes 0, No takes 10. You can't damage anything outside: the damage roll alerts "In the sphere: nothing outside it takes this damage".
*Covers:* `onuse` (both answers), E `damage.before`, `roll.before`.

### Resistance
*Prereq:* Fresh Wizard; in combat.
1. Cast; Other. Cast; You; Fire.
2. Take Damage 6; Fire. Take Damage 6; Fire.
3. Take Turn. Take Damage 6; Cold. Take Damage 6; Fire; dismiss the 1d4. Take Damage 6; Fire.
4. Cast; You; dismiss.

*Expected:* Other: "Spell (Resistance)". You: "Resistance (Cantrip) (Fire)" under Concentration. Damage of the chosen type is reduced by 1d4, once per turn: the first Fire hit rolls "Resistance: less damage" 1d4 and takes 6 minus it; the second in the same turn rolls nothing. After the new turn: Cold rolls nothing; a dismissed 1d4 takes the full 6 and spends no use; the next Fire hit rolls. Step 4: only the Concentration.
*Covers:* `onuse` (every branch), E `damage.before` (type, pool, dismiss), the `turn` pool.

### Resurrection
*Prereq:* Level 15 Wizard.
1. Cast; accept the diamond; answer No.
2. Cast; Yes. Roll a check; cast Light (Cancel). Long Rest.
3. Add Effect → Resurrected. Roll a save. Long Rest. Edit: 1; dismiss an Edit. Long Rest.

*Expected:* No (dead under 365 days) adds nothing. Yes taxes you until a Long Rest: Resurrection Toll and Can't Cast; D20 Tests have Disadvantage (the check does); Light confirms "Can't cast spells". The rest removes the Toll. Resurrected (you were raised): "Penalty 4": the save gets −4; each Long Rest lowers it: 3; Edit sets 1 (a dismissed Edit keeps it); the next rest removes it.
*Covers:* `onuse`; Resurrection Toll `onadd`, `roll.before`, `longrest.end`; Resurrected `viewdef`, `roll.before`, `longrest.end`, `onedit`.

### Reverse Gravity
*Prereq:* Level 13 Wizard.
1. Cast it.

*Expected:* "Reverse Gravity: a creature in the area can make a DEX save DC N to grab a fixed object instead of falling upward"; a Concentration row.
*Covers:* `onuse`.

### Sacred Flame
*Prereq:* Fresh Wizard; later Level 5.
1. Cast it.

*Expected:* "DEX save DC N, ignoring Half and Three-Quarters Cover; no damage on a success"; 1d8 Radiant (2d8 at Level 5).
*Covers:* `onuse`.

### Sanctuary
*Prereq:* Level 3 Wizard; in combat.
1. Cast; You. Attack with a Dagger.
2. Cast; You. Cast Light.
3. Cast; You. End Combat: Remove.
4. Begin Combat; cast; Other.

*Expected:* each cast first alerts "Sanctuary: WIS save DC N to target the warded creature". The spell ends if you make an attack roll, cast a spell or deal damage: the Dagger attack alerts "Sanctuary ends: you attacked or dealt damage" and the row goes; Light alerts "Sanctuary ends: you cast a spell" and the row goes. 1 minute: End Combat asks "Remove Sanctuary?". Other adds "Spell (Sanctuary)".
*Covers:* `onuse` (both answers), E `roll.before`, `cast.after`, `combat.end`.

## Data-only cards

| Card | Check |
|---|---|
| Imprisonment (effect) | Add Effect asks Burial, Chaining, Hedged Prison, Minimus Containment or Slumber (the five restraints of the description); several imprisoned creatures each get a row; none ends at a rest (the spell lasts until its trigger). Also reached from the spell above. |
| Major Image (effect) | The row a 4th+ level cast adds; no code, no rest removal (until dispelled). Checked in Major Image above. |
| Spells without code that leave the generic row (E): Illusory Script, Magic Aura, Magic Mouth, Magnificent Mansion, Mirage Arcane, Nondetection, Passwall, Phantom Steed, Rope Trick | Each cast adds "Spell (Name)", ending as its duration says: 1 hour (Passwall, Phantom Steed, Rope Trick) at the next rest; 8 or 24 hours (Nondetection, Magic Aura, Magnificent Mansion) at the next long rest; 10 days or until dispelled (Illusory Script, Mirage Arcane, Magic Mouth) by hand. |
| Concentration spells without code: Locate Creature, Locate Object, Maze, Move Earth | Each cast leaves only its Concentration row. |
| Instantaneous spells without code: Identify, Legend Lore, Locate Animals or Plants, Mending, Message, Misty Step, Plane Shift, Plant Growth, Purify Food and Drink, Remove Curse, Revivify | Each cast spends its slot (none for cantrips and rituals) and leaves no row. The priced components confirm "Requires …" first: Identify, Legend Lore, Plane Shift, Revivify (and Illusory Script, Magic Mouth, Magnificent Mansion, Nondetection above). |

## Where the code differs from the description

- **Heroism** (`onuse`, line 1): asks "Are you one of them?" even when the cast is Stored. A Heroism stored in Contingency takes effect on you, so guide §K.1 says to skip the question, as Invisibility, Jump and Longstrider do (`"Stored" ^Context [ _ 1 ] ?`); answering No leaves only a "Spell (Heroism)" row and no immunity or Temp HP.
- **Invisibility** (=E Invisibility, `roll.after` and `cast.after`): the description says the spell ends after the target attacks, deals damage or casts. The code removes only your Invisibility row and Invisible (`^RemoveSelf`), so a 2nd-level cast on you alone leaves Concentration (Invisibility) behind, and the next Concentration spell still asks "Breaks concentration on Invisibility". (With other targets, keeping the Concentration is right.)
- **Irresistible Dance** (`onuse`): the description gives Advantage on attacks only against a target that failed its save; on a success it just dances until the end of its next turn. The effect is added before the save is known and nothing asks for the result, so the "Charmed dancer" Advantage offer stays for the whole Concentration after a success. Phantasmal Force and Killer ask "Did it succeed?" here.
- **Magic Circle, Mass Suggestion, Planar Binding** (flag `E`): an upcast spell lasts longer (Magic Circle +1 hour per level, so 3+ hours from 5th; the others 10 to 366 days), but the generic Spell row expires by the card's base `duration` (res/Effects/spell.txt: 1 hr at the next rest, 24 hr at the next long rest). A 5th-level Magic Circle goes at a short rest, and a 10-day Mass Suggestion or Planar Binding at the next long rest. The alert states the right duration, but the row disagrees with it.
- **Magic Weapon** (=E Magic Weapon, `onedit`): the description allows only a nonmagical weapon, and the cast refuses a `+N` weapon ("already magic: no bonus"), but Edit stores whatever weapon you pick, so picking the Quarterstaff (+1) adds the spell's bonus on top of its own.
- **Polymorph** (`onuse`, line 3): dismissing "Hit Points of your Beast form" gives `0 ^Max` = 0 Temp HP and still adds the Polymorph effect, so the next damage ends the spell at once. Also `^GainTempHP` keeps the larger amount, so the form's Temp HP don't replace higher ones you already had (the spell then lasts until those run out), and `onremove` zeroes Temp HP that came from another source.
- **Prismatic Spray** (`onuse`, line 1): rays 1–5 deal half damage on a successful DEX save, but the only alert is "DEX save DC N. Roll a ray for each target", and each ray's 12d6 roll opens with no alert, so nothing tells the player about the half damage (Prismatic Wall's layers say "half damage on a success").
- **Raise Dead** (=E Raise Dead, `onedit`): the description says the penalty ends at 0, but Edit allows 0, which leaves a row adding a 0 group to every D20 Test until the next long rest. =E Resurrected's identical card allows only 1–4. The two effects duplicate each other's code; one shared "raised from the dead" effect would do for both spells.

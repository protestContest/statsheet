# Card tests: spells (2 of 4)

Darkvision to Heroes' Feast. Fixtures are those of `../Testing.md`: "Level N Wizard" has
slots up to level (N+1)/2, so a spell of level L needs a Level 2L−1 Wizard (one Level 17
Wizard save serves every high-level scenario; reload it between them). Every spell a
scenario casts is learned and prepared first (Start → Learn Spell). "DC N" is your spell
save DC (`SpellSaveDC` on the stat page); "mod" is your spellcasting modifier. "Stored"
branches (a spell cast from Contingency, which skips the "Cast on yourself?" question)
are checked once, in Mage Armor (spells-3). The Fresh Wizard has about 8 HP: keep damage
small there.

## D

### Darkvision
*Prereq:* Level 3 Wizard.
1. Cast Darkvision; answer You.
2. Cast it again; answer Other.
3. Short rest; then long rest.

*Expected:* step 1: a "Spell (Darkvision)" row and a "Darkvision (150 ft)" row, no Concentration. Step 2: only another Spell (Darkvision) row (the group shows ×2). The short rest keeps them; the long rest removes both Spell rows and the Darkvision row with them.
*Covers:* `onuse` (You, Other).

### Death Ward
*Prereq:* Level 7 Wizard.
1. Cast Death Ward; answer You.
2. Health → Take Damage current HP + 5.
3. Cast again; answer You; on the Effects page, Trigger the Death Ward row.
4. Cast again; answer Other. Cast once more; answer You. Long rest.

*Expected:* step 2: "Death Ward: you drop to 1 Hit Point instead, and the ward ends"; HP 1, no death-save screen, the row is gone. Step 3: "Death Ward negates the instant-death effect, and the ward ends"; the row goes. Step 4: Other gives "Spell (Death Ward)" and no Death Ward row; the long rest removes both rows.
*Covers:* `onuse` (You, Other), E `damage.zero`, `onuse`, `longrest.end`.

### Delayed Blast Fireball
*Prereq:* Level 15 Wizard; in combat.
1. Cast at 7th.
2. Take Turn; End Turn; Take Turn; End Turn.
3. Edit the row; enter 20. Trigger it; answer Roll.
4. Cast at 8th. Remove its Concentration row by hand; answer Skip.
5. Add Effect → Delayed Blast Fireball.

*Expected:* step 1: "A creature that touches the bead makes a DEX save DC N. Trigger the row to detonate it"; Concentration (Delayed Blast Fireball) and a row whose widget reads "12 d6". Step 2: 14. Step 3: the widget shows 20; Trigger removes both rows, then "The bead explodes: roll 20d6 Fire?"; Roll shows "DEX save DC N; half damage on a success" and opens 20d6 Fire. Step 4: the widget starts at 13; removing Concentration asks the same question; Skip rolls nothing. Step 5: starts at 12.
*Covers:* `onuse`, E `onadd` (cast level, hand-added fallback), `turn.end`, `onuse`, `onremove` (Roll, Skip), `onedit`, `viewdef`.

### Destructive Wave
*Prereq:* Level 9 Wizard.
1. Cast; pick Necrotic.
2. Cast again; dismiss the menu ([B]).

*Expected:* "CON save DC N; half damage on a success, Prone on a failure", then one damage roll with two groups: 5d6 Thunder and 5d6 Necrotic. Step 2 uses Radiant.
*Covers:* `onuse` (pick, dismiss).

### Detect Magic
*Prereq:* Fresh Wizard.
1. Cast Detect Magic.
2. Combat → Begin Combat; Take Turn → Action → "See magic auras".
3. Remove the Concentration row.

*Expected:* Concentration (Detect Magic) and a Detect Magic row. The action alerts "You see an aura on each visible creature or object within 30 ft that bears magic, and learn the school of any spell effect" and checks Action. Step 3 removes the Detect Magic row too.
*Covers:* `onuse`, E `action.list`.

### Detect Thoughts
*Prereq:* Level 3 Wizard; in combat.
1. Cast Detect Thoughts.
2. Take Turn → Action → "Detect Thoughts: probe"; answer No.
3. Trigger the row; answer "Yes, ends".

*Expected:* no material confirm (1 Copper Piece isn't priced in GP). Concentration and a Detect Thoughts row. The probe asks "Probe: WIS save DC N (…). It can then try INT (Arcana) vs DC N to end the spell. Did the save succeed?" with your DC in both places; No keeps the rows; "Yes, ends" removes both.
*Covers:* `onuse`, E `onadd`, `onuse` (both answers), `action.list`.

### Disguise Self
*Prereq:* Fresh Wizard.
1. Cast Disguise Self; Trigger its row.
2. Short rest. Cast again; long rest.

*Expected:* a Disguise Self row, no Concentration. Trigger: "Seeing through it: Study, INT (Investigation) vs DC N". Each rest removes the row.
*Covers:* `onuse`, E `onuse`, `shortrest.end`, `longrest.end`.

### Disintegrate
*Prereq:* Level 13 Wizard.
1. Cast at 6th; then at 7th.

*Expected:* "DEX save DC N; no damage on a success. At 0 HP the target is dust", then 10d6+40 Force; at 7th, 13d6+40.
*Covers:* `onuse` (upcast).

### Dispel Evil and Good
*Prereq:* Level 9 Wizard; in combat.
1. Cast Dispel Evil and Good.
2. Take Turn → Action → "Break Enchantment/Dismissal" (detail "ends the spell") → Dismissal.
3. Cast again; Trigger the row → Break Enchantment.
4. Cast again; Trigger; dismiss the menu.

*Expected:* step 2: "CHA save DC N or it's sent home", then Concentration and the row go. Step 3: no alert; both rows go. Step 4: nothing changes.
*Covers:* `onuse`, E `onadd`, `action.list`, `onuse` (both options, dismiss).

### Dispel Magic
*Prereq:* Level 7 Wizard.
1. Cast at 3rd. At "Dispel Magic: level of a spell on the target", enter 2.
2. Enter 5; Roll.
3. Cancel the prompt ([B]).
4. Cast at 4th; enter 4; then cancel.

*Expected:* 2 alerts "The level 2 spell ends" and asks again. 5 opens an INT check, DC 15, info "Dispel a level 5 spell"; after it closes the prompt returns (see issues: this step is expected to fail for a Wizard). Cancel ends the cast. At 4th, 4 ends without a check.
*Covers:* `onuse` (at or below the cast level, above it, cancel).

### Dissonant Whispers
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.

*Expected:* "WIS save DC N. Fail: it uses its Reaction to move away from you. Success: half damage", then 3d6 Psychic; at 2nd, 4d6.
*Covers:* `onuse` (upcast).

### Divination
*Prereq:* Level 7 Wizard.
1. Cast Divination; accept "Requires incense and a sacrificial offering… 25+ GP…".
2. Cast it again (Ritual is fine); Roll.
3. Edit the spell; enter 4; cast again.
4. Unprepare Divination; long rest; prepare it; cast twice.

*Expected:* step 1: nothing beyond the cast (no roll). Step 2: a d100 pool titled "Divination: no answer on 25 or lower"; over 25 alerts "Divination: you get an answer", else "Divination: no answer this time". Dismissing the roll alerts nothing. Step 3: "no answer on 100 or lower": always no answer. Step 4: the count reset though unprepared; the first cast rolls nothing, the second "25 or lower" again.
*Covers:* `onuse` (first cast, answer, no answer, dismiss), `longrest.end` (assigned), `onedit`.

### Divine Favor
*Prereq:* Fresh Wizard; in combat.
1. Cast Divine Favor (Bonus Action).
2. Combat → Attack → Quarterstaff; Hit. Then Fire Bolt; Hit.
3. Combat → End Combat; answer Keep. Begin and end combat again; answer Remove.

*Expected:* a Divine Favor row, no Concentration. The Quarterstaff damage roll has an extra 1d4 Radiant group; Fire Bolt's doesn't. End Combat asks "Remove Divine Favor?"; Keep keeps, Remove removes.
*Covers:* `onuse`, E `roll.before`, `combat.end`.

### Divine Smite
*Prereq:* Level 3 Wizard; Light Crossbow added; in combat.
1. Attack → Quarterstaff; Hit. On the damage roll pick "Divine Smite"; cast at 1st; answer No.
2. Again; cast at 2nd; answer Yes.
3. Attack → Light Crossbow; Hit.
4. Out of an attack: Spells → Divine Smite → Cast.

*Expected:* step 1: the offer appears on the melee damage roll; casting spends the Bonus Action and a slot, asks "Is the target a Fiend or an Undead?", adds a 2d8 Radiant group to the same roll, and the offer goes. Step 2: 4d8. Step 3: no offer (ranged). Step 4: the same question, then its own 2d8 Radiant damage roll.
*Covers:* `roll.actions` (melee gate, once), `onuse` (inside a damage roll, standalone, Fiend answer).

### Divine Word
*Prereq:* Level 13 Wizard.
1. Cast Divine Word.

*Expected:* it spends the Bonus Action in combat; "CHA save DC N. On a failure, use the Divine Word Effects table (current HP); a Celestial, Elemental, Fey or Fiend is sent home for 24 hours". No row.
*Covers:* `onuse`.

### Dominate Beast
*Prereq:* Level 7 Wizard; in combat.
1. Cast Dominate Beast.
2. Trigger the row; answer Failed.
3. Take Turn → React → "Command the beast's Reaction".
4. Trigger; answer Saved.

*Expected:* "WIS save DC N (Advantage if you or your allies are fighting it) or Charmed"; Concentration and a Dominate Beast row. Trigger asks "The beast took damage and repeats the WIS save (DC N). Did it succeed?"; Failed keeps the rows. React spends the reaction without a message. Saved removes both rows.
*Covers:* `onuse`, E `onadd`, `onuse` (both answers), `reaction.list`.

### Dominate Monster
*Prereq:* Level 17 Wizard; in combat.
1. Cast at 8th. Trigger; answer Failed. React → "Command its Reaction".
2. Cast at 9th. Trigger; answer Saved.

*Expected:* step 1: the WIS save alert, Concentration and a row; "It took damage and repeats the WIS save (DC N). Did it succeed?"; the reaction alerts "Your dominated creature takes its Reaction". Step 2: also "Level 9 slot: your Concentration can last up to 8 hours"; Saved ends the spell.
*Covers:* `onuse` (8th, 9th), E `onadd`, `onuse`, `reaction.list`.

### Dominate Person
*Prereq:* Level 9 Wizard; in combat.
1. Cast Dominate Person. Trigger; Failed. React → "Dominate: command its Reaction". Trigger; Saved.

*Expected:* "WIS save DC N (Advantage if you or allies fight it), or Charmed; it repeats the save on taking damage"; the same Trigger question as Dominate Monster; the reaction alerts "The dominated creature takes the Reaction you command"; Saved ends the spell.
*Covers:* `onuse`, E `onadd`, `onuse`, `reaction.list`.

### Dragon's Breath
*Prereq:* Level 5 Wizard; in combat.
1. Cast at 2nd; answer You; pick Fire.
2. Take Turn → Action → "Dragon's Breath: exhale".
3. Cast at 3rd; answer Other.
4. Cast; You; dismiss the type menu.
5. Remove the Concentration row; Add Effect → Dragon's Breath → Cold; Trigger it.

*Expected:* step 1: Concentration and "Dragon's Breath (Fire)". Step 2: "15-ft Cone: DEX save DC N; half damage on a success", then 3d6 Fire. Step 3: "Dragon's Breath: a Magic action exhales a 15-ft Cone: DEX save DC N, 4d6, half on a success" and a "Spell (Dragon's Breath)" row. Step 4: Concentration only. Step 5: 3d6 Cold.
*Covers:* `onuse` (You, Other, dismiss), E `onadd`, `onuse` (cast level, hand-added fallback), `action.list`.

### Dream
*Prereq:* Level 9 Wizard.
1. Cast Dream; answer You to "Are you the dream messenger?".
2. Trigger the row; answer Failed. Trigger again; answer Saved.
3. Long rest. Cast again; answer Other.

*Expected:* step 1: "Dream (You)" with Incapacitated and Can't Move (Speed 0), no Concentration. Failed: "Terrifying message: WIS save DC N. Did it fail? …" then 3d6 Psychic; Saved: no roll. The long rest removes all three rows. Other: "Dream (Other)" alone.
*Covers:* `onuse` (both answers), E `onadd` (both variants), `onuse` (both answers), `longrest.end`.

## E

### Earthquake
*Prereq:* Level 15 Wizard; in combat.
1. Cast Earthquake.
2. Take Turn; End Turn.
3. Trigger the row.

*Expected:* step 1: "Earthquake: creatures on the ground make a DEX save DC N or are Prone and lose Concentration. Structures take 50 Bludgeoning", then a 1d6 pool "Earthquake: fissures (each 1d10 x 10 ft deep)"; Concentration and an Earthquake row. Step 2: the same save alert at End Turn. Step 3: "Collapse: DEX save DC N. Fail: Prone and buried (DC 20 Athletics to escape). Success: half damage", then 12d6 Bludgeoning.
*Covers:* `onuse`, E `onadd`, `turn.end`, `onuse`.

### Eldritch Blast
*Prereq:* Fresh Wizard; then Level 5 Wizard.
1. Combat → Attack → Eldritch Blast; Roll; Hit.
2. As Level 5: attack again; Hit the first beam. Attack again and dismiss the first attack roll.

*Expected:* a ranged spell attack, 1d10 Force on a hit. At Level 5 a second attack roll follows the first (each with its own damage). Dismissing a beam's roll ends the cast with no further beams.
*Covers:* `attack.list`, `onuse` (beam loop, dismiss).

### Elemental Weapon
*Prereq:* Level 9 Wizard; in combat.
1. Cast at 3rd; answer Yours; pick the Quarterstaff; pick Fire.
2. Attack → Quarterstaff; Hit. Attack → Dagger; Hit.
3. Edit the row; pick the Dagger. Attack with each again.
4. Cast at 5th: Yours, Quarterstaff, Cold; attack with it.
5. Cast; answer Other.

*Expected:* step 1: Concentration and "Elemental Weapon (Fire)". Step 2: the Quarterstaff attack roll has a +1 group and its damage a 1d4 Fire group; the Dagger gets nothing. Step 3: now only the Dagger gets them. Step 4: +2 and 2d4 Cold. Step 5: no weapon or type question, a "Spell (Elemental Weapon)" row.
*Covers:* `onuse` (Yours, Other), E `onadd` (weapon, bonus by level), `onedit`, `roll.before` (attack, damage, other weapon).

### Enhance Ability
*Prereq:* Level 5 Wizard.
1. Cast at 2nd; answer Yes; pick DEX.
2. Dice Check → Check → Stealth; then Athletics.
3. Cast at 3rd; answer No.
4. Cast; Yes; dismiss the ability menu.

*Expected:* step 1: "Enhance Ability: 1 creature(s), an ability each. Are you one of them?"; Concentration and "Enhance Ability (DEX)". Step 2: Stealth has Advantage, Athletics doesn't. Step 3: "2 creature(s)"; a "Spell (Enhance Ability)" row. Step 4: Concentration only.
*Covers:* `onuse` (count, Yes, No, dismiss), E `roll.before`.

### Enlarge/Reduce
*Prereq:* Level 3 Wizard; in combat.
1. Cast; You; Enlarge. Attack → Quarterstaff; Hit. Attack → Unarmed Strike; Hit. Attack → Fire Bolt; Hit. Check → Athletics; Save → STR.
2. Cast; You; Reduce. Repeat the Quarterstaff attack and the STR save.
3. Cast; answer Other.

*Expected:* Enlarge: the Quarterstaff damage gets a 1d4 Bludgeoning group, the Unarmed Strike too; Fire Bolt nothing; Athletics and the STR save have Advantage. Reduce: a −1d4 group; the STR save has Disadvantage. Other: "Enlarge/Reduce: an unwilling creature makes a CON save DC N; on a success, no effect" and a "Spell (Enlarge/Reduce)" row.
*Covers:* `onuse` (You, Other), E `roll.before` (Enlarge, Reduce, weapon type, unarmed, STR checks and saves).

### Ensnaring Strike
*Prereq:* Level 3 Wizard; in combat.
1. Attack → Quarterstaff; Hit. On the damage roll pick "Ensnaring Strike"; cast at 1st; answer Failed.
2. Trigger the row.
3. Remove the Concentration row. Attack again; pick it; cast at 2nd; answer Saved.

*Expected:* the offer appears on weapon damage rolls only, once. The cast asks "STR save DC N (Large+: Advantage) or Restrained; escape: STR (Athletics) vs DC N. Did it save?". Failed: Concentration and an Ensnaring Strike row; Trigger rolls 1d6 Piercing. Saved: the Concentration row disappears as the cast ends; no Ensnaring row.
*Covers:* `roll.actions`, `onuse` (both answers), E `onadd`, `onuse`.

### Entangle
*Prereq:* Fresh Wizard.
1. Cast Entangle.

*Expected:* "Each creature in the 20-ft square but you: STR save DC N or Restrained. Escape: an action, STR (Athletics) vs DC N" (your DC twice); Concentration (Entangle) only.
*Covers:* `onuse`.

### Enthrall
*Prereq:* Level 3 Wizard; in combat.
1. Cast Enthrall. End Combat; answer Remove.

*Expected:* "Enthrall: chosen creatures make a WIS save DC N (any you're fighting succeed); …"; a "Spell (Enthrall)" row, no Concentration; End Combat asks "Remove Enthrall?".
*Covers:* `onuse`.

### Etherealness
*Prereq:* Level 15 Wizard.
1. Cast at 7th.
2. Remove the Etherealness row; enter 5.
3. Cast at 8th. Long rest; enter 0.

*Expected:* step 1: an Etherealness row, no alert. Step 2: "Etherealness ends. Feet shunted out of an occupied space (0 = none)?"; 5 deals 10 Force damage to you. Step 3: "Up to 3 willing creatures, you included, within 10 ft of you"; the long rest removes the row and asks the same; 0 deals nothing.
*Covers:* `onuse` (7th, upcast), E `longrest.end`, `onremove` (damage, none).

### Expeditious Retreat
*Prereq:* Fresh Wizard; in combat.
1. Take Turn → Bonus Action → Magic → Expeditious Retreat.
2. End Turn; Take Turn → Bonus Action → "Dash (Expeditious Retreat)".

*Expected:* "You take the Dash action: +30 ft of movement this turn"; Concentration and an Expeditious Retreat row; the offer alerts "Dash: +30 ft of movement this turn" and checks Bonus Action.
*Covers:* `onuse`, E `bonusaction.list`.

### Eyebite
*Prereq:* Level 11 Wizard; in combat.
1. Cast Eyebite. Take Turn → Action → "Eyebite: new target".

*Expected:* "WIS save DC N or Asleep, Panicked or Sickened"; Concentration and an Eyebite row; the action alerts "WIS save DC N or Asleep, Panicked or Sickened (not a creature that saved)".
*Covers:* `onuse`, E `onadd`, `action.list`.

## F

### Faerie Fire
*Prereq:* Fresh Wizard; in combat.
1. Cast Faerie Fire.
2. Attack → Fire Bolt; before rolling pick "Faerie Fire" (detail "outlined target"); Roll.
3. Attack again; Roll first.
4. Dice Check → Save → DEX.

*Expected:* "Each creature in the 20-ft Cube: DEX save DC N or outlined"; Concentration and a Faerie Fire row. The offer adds Advantage (a second d20) and goes; it's absent once dice are rolled, when Advantage is already ticked, and on the save.
*Covers:* `onuse`, E `roll.actions` (attack gate, unrolled, Advantage).

### Faithful Hound
*Prereq:* Level 7 Wizard; in combat.
1. Cast Faithful Hound.
2. Take Turn; answer Bite. End Turn; Take Turn; answer No.
3. Action → "Move Faithful Hound".
4. Long rest.

*Expected:* a Faithful Hound row, no Concentration. Each turn start asks "Faithful Hound: is an enemy within 5 ft of the hound?"; Bite alerts "The hound bites: DEX save DC N or 4d8 Force" and rolls 4d8 Force; No does nothing. Move just checks Action. The long rest removes the row.
*Covers:* `onuse`, E `onadd`, `turn.start` (both answers), `action.list`, `longrest.end`.

### False Life
*Prereq:* Level 3 Wizard, no temp HP.
1. Cast at 1st; Roll.
2. Health → Temp HP 0 (or long rest); cast at 2nd; Roll. Cast again and dismiss the roll.

*Expected:* a "False Life" pool of 2d4+4; the total becomes Temp HP. At 2nd, 2d4+9 (kept only if larger than current temp HP). Dismissing grants nothing.
*Covers:* `onuse` (upcast, dismiss).

### Fear
*Prereq:* Level 5 Wizard.
1. Cast Fear.

*Expected:* "Each creature in the Cone: WIS save DC N or drop what it holds and be Frightened"; Concentration (Fear) only.
*Covers:* `onuse`.

### Feather Fall
*Prereq:* Fresh Wizard at full HP.
1. Cast Feather Fall; answer Yes.
2. Take Damage 1; answer Fire. Take Damage 1; Bludgeoning; answer No to "Feather Fall: is this falling damage?".
3. Take Damage 3; Bludgeoning; answer Yes.
4. Cast again; answer No.

*Expected:* "Up to five falling creatures. Are you one of them?"; a Feather Fall row. Every damage asks its type. Fire and the "No" Bludgeoning hit apply normally. Yes: no HP lost, and the row goes. Step 4: a "Spell (Feather Fall)" row.
*Covers:* `onuse` (Yes, No), E `damage.before` (other type, not falling, falling).

### Feign Death
*Prereq:* Level 5 Wizard.
1. Cast Feign Death (Ritual is fine); answer You.
2. Take Damage 6; answer Fire. Take Damage 6; answer Psychic.
3. Add Effect → Poisoned; answer Immune. Again; answer Add.
4. Short rest. Cast; answer Other.

*Expected:* step 1: Feign Death with Blinded, Incapacitated and Can't Move (Speed 0). Fire takes 3, Psychic 6. "Immune to Poisoned. Add anyway?": Immune adds nothing, Add adds it. The short rest removes Feign Death and its three conditions (the hand-added Poisoned stays). Other: "Spell (Feign Death)".
*Covers:* `onuse` (You, Other), E `onadd`, `damage.before` (Psychic, other), `effect.before`, `shortrest.end`, `longrest.end` (same as short).

### Find Familiar
*Prereq:* Fresh Wizard; in combat.
1. Spells → Find Familiar → Cast → Ritual; accept "Requires burning incense worth 10+ GP, which the spell consumes".
2. Take Turn → Bonus Action → "Familiar's senses".
3. Cast it again.

*Expected:* a Find Familiar row; the offer alerts "Until the start of your next turn, you see and hear through your familiar, with its special senses" and checks Bonus Action. Recasting leaves one row.
*Covers:* `onuse`, E `bonusaction.list`.

### Find Steed
*Prereq:* Level 5 Wizard.
1. Cast at 2nd; pick Fey.
2. Cast at 3rd; pick Fiend.
3. Cast; dismiss the menu.

*Expected:* "Find Steed: use spell level 2 in the Otherworldly Steed stat block", then "Find Steed (Fey)". Step 2: "level 3"; the row is replaced by "Find Steed (Fiend)". Step 3: a plain "Find Steed" row replaces it.
*Covers:* `onuse` (pick, dismiss); E Find Steed's `variants`.

### Finger of Death
*Prereq:* Level 15 Wizard.
1. Cast at 7th; then at 8th.

*Expected:* "CON save DC N; half damage on a success. A Humanoid it kills rises as your Zombie at the start of your next turn", then 7d8+30 Necrotic both times (no upcast).
*Covers:* `onuse`.

### Fire Bolt
*Prereq:* Fresh Wizard; then Level 5 Wizard.
1. Combat → Attack → Fire Bolt; Roll; Hit.
2. As Level 5, attack again; Hit. Then cast it from the Spells page.

*Expected:* a ranged spell attack at INT + PB; 1d10 Fire on a hit, 2d10 at Level 5. The Spells-page cast makes the same attack.
*Covers:* `attack.list`, `onuse`.

### Fire Shield
*Prereq:* Level 7 Wizard.
1. Cast Fire Shield; pick Warm.
2. Take Damage 6; answer Cold, then Melee.
3. Take Damage 6; answer Fire, then Ranged.
4. Short rest. Cast again; pick Chill. Take Damage 6; Fire; Melee.
5. Long rest. Cast; dismiss the menu.

*Expected:* step 1: Fire Shield (Warm) and Resistance (Cold), no Concentration. Step 2: 3 damage; "Fire Shield: if the attacker is within 5 ft, it takes 2d8 Fire" and a 2d8 Fire roll. Step 3: 6 damage, no alert. Step 4: the rest removes both rows; Chill gives Resistance (Fire), 3 damage, and 2d8 Cold. Step 5: Warm.
*Covers:* `onuse` (pick, dismiss), E `onadd` (both variants), `damage.after` (melee, not), `shortrest.end`, `longrest.end`.

### Fire Storm
*Prereq:* Level 13 Wizard.
1. Cast Fire Storm.

*Expected:* "DEX save DC N; half damage on a success", then 7d10 Fire.
*Covers:* `onuse`.

### Fireball
*Prereq:* Level 7 Wizard.
1. Cast at 3rd; then at 4th.

*Expected:* "DEX save DC N; half damage on a success", then 8d6 Fire; at 4th, 9d6.
*Covers:* `onuse` (upcast).

### Flame Blade
*Prereq:* Level 5 Wizard; in combat.
1. Cast at 2nd.
2. Take Turn → Action → "Flame Blade: attack"; Hit.
3. Cast at 3rd; Trigger the row; Hit.

*Expected:* Concentration and a Flame Blade row. The attack is a melee spell attack named Flame Blade; a hit rolls 3d6 + mod Fire; at 3rd, 4d6 + mod.
*Covers:* `onuse`, E `onadd`, `onuse`, `action.list`.

### Flame Strike
*Prereq:* Level 11 Wizard.
1. Cast at 5th; then at 6th.

*Expected:* "DEX save DC N; half damage on a success", then one roll of 5d6 Fire and 5d6 Radiant; at 6th, 6d6 and 6d6.
*Covers:* `onuse` (upcast).

### Flaming Sphere
*Prereq:* Level 5 Wizard; in combat.
1. Cast at 2nd; Trigger the row.
2. Take Turn → Bonus Action → "Flaming Sphere: move"; answer Yes. Next turn, the same; answer No.
3. Cast at 3rd; Trigger.

*Expected:* Concentration and a Flaming Sphere row. Trigger: "Flaming Sphere: DEX save DC N; half damage on a success" and 2d6 Fire. The move asks "Roll the sphere up to 30 ft. Into a creature's space?"; Yes does the same save and roll; No only checks Bonus Action. At 3rd, 3d6.
*Covers:* `onuse`, E `onadd`, `onuse`, `bonusaction.list` (both answers).

### Flesh to Stone
*Prereq:* Level 11 Wizard.
1. Cast Flesh to Stone.
2. Trigger the row → "Target failed", three times.
3. Edit: Successes 2, Failures 0. Trigger → "Target saved".
4. Cast again; Trigger; dismiss the menu.

*Expected:* "CON save DC N (Constructs succeed). Fail: Restrained. Success: Speed 0 until your next turn starts"; Concentration and a row reading "Saved 0 Failed 0". Failures count up; the third alerts "Three failures: the target is Petrified" and the rows stay. After the Edit the widget shows 2 and 0; the save alerts "Three successes: the spell ends" and both rows go. Dismissing changes nothing.
*Covers:* `onuse`, E `onuse` (save, fail, both thresholds, dismiss), `onedit`, `viewdef`.

### Fly
*Prereq:* Level 7 Wizard.
1. Cast at 3rd; answer Yes.
2. Remove the Concentration row.
3. Cast at 4th; Yes. Long rest.
4. Cast; answer No.

*Expected:* "Fly: up to 1 creatures. Are you one of them?"; a Fly row and Fly Speed 60. Step 2: "Fly ends: you fall if you're still aloft"; Fly Speed back to 0. Step 3: "up to 2"; the long rest ends it with no alert (see issues). Step 4: a "Spell (Fly)" row under the Concentration.
*Covers:* `onuse` (count, Yes, No), E `onadd`, `onremove` (by hand, at a rest).

### Fog Cloud
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.

*Expected:* "A 20-foot-radius Sphere of fog, Heavily Obscured", then 40; Concentration only.
*Covers:* `onuse` (upcast).

### Forbiddance
*Prereq:* Level 11 Wizard.
1. Cast Forbiddance; accept "Requires ruby dust worth 1,000+ GP"; answer Necrotic.
2. Trigger the row. Long rest.
3. Cast; Radiant. Edit → Permanent. Long rest. Edit → 24 hours. Long rest.

*Expected:* "Forbiddance (Necrotic)"; Trigger rolls 5d10 Necrotic; the long rest removes it. "Forbiddance (Radiant)" survives the rest while Permanent and goes at the next one after "24 hours".
*Covers:* `onuse` (both answers), E `onadd`, `onuse`, `onedit`, `longrest.end` (both branches).

### Forcecage
*Prereq:* Level 13 Wizard.
1. Cast Forcecage; accept "Requires ruby dust worth 1,500+ GP…". Short rest.

*Expected:* "A trapped creature that uses teleportation or interplanar travel to leave first makes a CHA save DC N"; a "Spell (Forcecage)" row, which the short rest removes.
*Covers:* `onuse`.

### Foresight
*Prereq:* Level 17 Wizard.
1. Cast Foresight; answer You.
2. Check → Arcana; Save → WIS; Attack → Fire Bolt; Begin Combat (Initiative).
3. Cast again; answer Other.
4. Cast; You. Long rest.

*Expected:* a Foresight row; every roll in step 2 has Advantage. Step 3 removes your Foresight row and adds "Spell (Foresight)". Step 4 replaces that Spell row with a Foresight row; the long rest removes it.
*Covers:* `onuse` (removing the old cast, You, Other), E `roll.before`, `longrest.end`.

### Fount of Moonlight
*Prereq:* Level 7 Wizard.
1. Cast Fount of Moonlight. Out of combat, Take Damage 2; answer Radiant.
2. Begin Combat. Attack → Quarterstaff; Hit. Attack → Fire Bolt; Hit.
3. Take Damage 2 (keep Concentration); answer React.
4. Take Damage 2.

*Expected:* Concentration, Fount of Moonlight and Resistance (Radiant). Step 1: 1 damage, no reaction offer. Step 2: the Quarterstaff damage has 2d6 Radiant more; Fire Bolt doesn't. Step 3: "Fount of Moonlight: use your Reaction on the creature that damaged you?"; React spends the reaction and alerts "CON save DC N or Blinded until the end of your next turn". Step 4: no offer (reaction used).
*Covers:* `onuse`, E `onadd`, `roll.before`, `damage.after` (out of combat, React, reaction used).

### Freedom of Movement
*Prereq:* Level 9 Wizard.
1. Cast at 4th; answer Yes.
2. Add Restrained; answer Magical. Add Restrained; answer Not. Add Grappled.
3. Trigger the row; answer Escape. Trigger again.
4. Short rest. Cast at 5th; answer No.

*Expected:* "Freedom of Movement: 1 creature(s). Are you one of them?"; a row; Swim Speed 30. "Freedom of Movement: is it from a spell or other magical effect?": Magical adds nothing, Not adds it. Trigger removes Grappled, then "Also escape nonmagical restraints (Restrained)?"; Escape removes Restrained; the second Trigger asks nothing. The rest removes the row (Swim Speed 0). Step 4: "2 creature(s)"; a "Spell (Freedom of Movement)" row.
*Covers:* `onuse` (count, Yes, No), E `onadd`, `onremove`, `effect.before`, `onuse` (with and without Restrained), `shortrest.end`, `longrest.end`.

### Freezing Sphere
*Prereq:* Level 13 Wizard.
1. Cast at 6th; answer Fire.
2. Cast at 6th; Hold. Cast at 7th; Hold.
3. Trigger the row; then Trigger it again.

*Expected:* Fire: "CON save DC N; half damage on a success", then 10d6 Cold. Hold: no roll; "Freezing Sphere ×2". Each Trigger shows the same alert and rolls that globe's own level (10d6 for the 6th, 11d6 for the 7th), and that globe goes (×1, then none).
*Covers:* `onuse` (Fire, Hold), E `onadd`, `onuse` (cast level kept, removal).

### Friends
*Prereq:* Fresh Wizard; in combat.
1. Cast Friends.
2. Cast Magic Missile; answer Keep; on its damage roll answer Keep.
3. Attack → Fire Bolt; answer End.

*Expected:* "WIS save DC N or Charmed. Succeeds if not Humanoid…"; Concentration (Friends) and a Friends row. Casting asks "Friends ends if this spell forces a saving throw. End it?"; a damage or attack roll asks "Friends ends if you attack or deal damage. End it?". End removes both rows.
*Covers:* `onuse`, E `cast.after`, `roll.before` (attack, damage).

## G

### Gaseous Form
*Prereq:* Level 5 Wizard.
1. Cast at 3rd; answer Yes.
2. Take Damage 4; answer Slashing. Save → DEX. Add Prone; answer Immune.
3. Attack → Fire Bolt; answer Stop. Cast Magic Missile; answer Cancel.
4. Begin Combat; Take Turn → Action → "End Gaseous Form".
5. Remove the Concentration row. Add Effect → Gaseous Form; Take Damage current HP.

*Expected:* "Gaseous Form: up to 1 creatures. Are you one of them?"; Gaseous Form, Can't Speak and Can't Cast rows; Speed 0, Fly Speed 10. Damage halved to 2; the DEX save has Advantage; Prone is refused. "Gaseous Form: you can't attack" (Stop ends the roll as a miss); the cast gate asks "Can't cast spells". Step 4: the three rows go, Speed 30 and Fly Speed 0 return; Concentration (Gaseous Form) stays. Step 5: at 0 HP the hand-added row goes.
*Covers:* `onuse` (count, Yes), E `onadd`, `onremove`, `damage.before`, `damage.after`, `effect.before`, `roll.before` (attack, saves), `action.list`.

### Geas
*Prereq:* Level 9 Wizard.
1. Cast Geas; answer Failed. Trigger the row.
2. Cast again; answer Saved. Cast again; answer Failed.

*Expected:* "WIS save DC N (it succeeds if it can't understand you). Did it fail?"; Failed adds a Geas row (no Concentration); Trigger rolls 5d10 Psychic. Saved adds nothing. Two failed casts show "Geas ×2".
*Covers:* `onuse` (both answers), E `onadd`, `onuse`.

### Giant Insect
*Prereq:* Level 9 Wizard.
1. Cast at 4th; pick Spider.
2. Cast at 5th (confirm breaking Concentration); pick Wasp.
3. Edit the row; enter 7.
4. Cast; dismiss the menu. Remove Concentration; Add Effect → Giant Insect → Centipede.

*Expected:* Concentration and "Giant Insect (Spider)" with "Level 4"; then "Giant Insect (Wasp)", "Level 5"; Edit shows 7. Dismissed: "Giant Insect (Centipede)". Hand-added: "Level 4".
*Covers:* `onuse` (pick, dismiss), E `onadd` (cast level, minimum 4), `onedit`, `viewdef`.

### Glibness
*Prereq:* Level 15 Wizard.
1. Cast Glibness.
2. Check → Persuasion; Roll (repeat until a d20 shows under 15). Check → Arcana.
3. Short rest.

*Expected:* a Glibness row. On the Persuasion check any rolled d20 under 15 shows 15 (a Heroic Inspiration reroll too); Arcana is unaffected. The rest removes the row.
*Covers:* `onuse`, E `roll.after`, `shortrest.end`, `longrest.end`.

### Globe of Invulnerability
*Prereq:* Level 13 Wizard.
1. Cast at 6th.
2. Take Damage 5; Spell; Blocked. Take Damage 5; Spell; No. Take Damage 5; Nonmagical.
3. Save → WIS; Spell; "No effect". Save → WIS; Magic.
4. Cast at 7th; Take Damage 5; Spell.

*Expected:* Concentration and a Globe row. Damage asks its source; Spell asks "Globe: from a spell of level 5 or lower cast outside the barrier?": Blocked takes 0, No takes 5; Nonmagical takes 5 without asking. The Spell-source save asks "Globe: a spell of level 5 or lower cast outside the barrier has no effect on you"; "No effect" ends the roll as a success unrolled; Magic rolls normally. At 7th the questions say level 6.
*Covers:* `onuse`, E `onadd` (cast level), `damage.before` (both answers, not a spell), `roll.before` (both answers, not a spell).

### Glyph of Warding
*Prereq:* Level 7 Wizard; Glyph of Warding and Fly learned and prepared; concentrating on Detect Magic.
1. Cast at 3rd; accept "Requires powdered diamond…"; Explosive Rune: Fire. Trigger it.
2. Cast at 4th; Explosive Rune: Cold; Trigger.
3. Cast at 3rd; Spell Glyph; pick Magic Missile; pay from a 1st-level slot. Trigger.
4. Cast at 3rd; Spell Glyph; pick Fly; answer Cast to any Concentration confirm. Trigger.
5. Cast; Spell Glyph; pick nothing. Cast; dismiss the first menu.

*Expected:* step 1: "Glyph of Warding (Fire)"; Trigger alerts "DEX save DC N; half damage on a success", rolls 5d8 Fire, and the row goes. Step 2: 6d8 Cold. Step 3: the chooser "Store which prepared spell?" lists your prepared spells of level 3 or lower; Magic Missile's slot menu spends a 1st-level slot; a "Glyph of Warding (Spell)" row; Trigger resolves Magic Missile with no slot spent, and the row goes. Step 4: storing Fly asks "Breaks concentration on Detect Magic" (see issues); Trigger gives a Fly row, no question and no Concentration (Detect Magic stays). Step 5: nothing is added either way.
*Covers:* `onuse` (each menu branch, upcast, cancel, dismiss), E `onadd`, `onuse` (explosive, stored spell with NoConcentration).

### Goodberry
*Prereq:* Fresh Wizard.
1. Cast Goodberry.

*Expected:* the Items page gains "Goodberry ×10". (Eating one and the long rest belong to the Goodberry item.)
*Covers:* `onuse`.

### Grasping Vine
*Prereq:* Level 9 Wizard; in combat.
1. Cast at 4th (Bonus Action); Hit.
2. Next turn: Bonus Action → "Vine attack"; Hit. Trigger the row; Miss.
3. Cast at 5th; Hit.

*Expected:* Concentration and a Grasping Vine row; a melee spell attack with 4d8 Bludgeoning, then "Hit: pull it up to 30 ft toward the vine; Grappled if Huge or smaller (escape DC N). The vine holds up to 1". The repeat attack alerts without the count; a miss alerts nothing. At 5th, "up to 2".
*Covers:* `onuse` (hit, miss, upcast), E `onadd`, `onuse`, `bonusaction.list`.

### Grease
*Prereq:* Fresh Wizard; in combat.
1. Cast Grease. End Combat; answer Remove.

*Expected:* "Grease: DEX save DC N or Prone, for each creature in the area, …"; a "Spell (Grease)" row; End Combat asks "Remove Grease?".
*Covers:* `onuse`.

### Greater Invisibility
*Prereq:* Level 7 Wizard; in combat.
1. Cast; answer You. Attack → Fire Bolt; answer Can't.
2. Remove the Concentration row. Cast; answer Other.

*Expected:* Concentration and Invisible; "Invisible: can the target see you?" — Can't gives Advantage. Removing Concentration removes Invisible. Other: "Spell (Greater Invisibility)".
*Covers:* `onuse` (You, Other).

### Greater Restoration
*Prereq:* Level 9 Wizard; Exhaustion added twice, Charmed, Petrified.
1. Cast; accept "Requires diamond dust…"; You; "1 Exhaustion level".
2. Cast: Charmed; then Petrified; then "Curse or reduction".
3. Cast; You; dismiss the menu. Cast; Other.

*Expected:* Exhaustion ×1; Charmed gone; Petrified gone (with its Incapacitated); "Remove the curse or reduction by hand (its row, or the stat's Edit)". Dismissed and Other change nothing.
*Covers:* `onuse` (each option, dismiss, Other).

### Guardian of Faith
*Prereq:* Level 7 Wizard.
1. Cast Guardian of Faith.
2. Trigger; enter 20. Trigger; enter 10.
3. Edit; enter 50. Trigger; enter 20.
4. Cast again; long rest.

*Expected:* a row reading "Dealt 0/60"; the prompt reads "DEX save DC N. Damage dealt (20, or 10 on a success)?"; 20/60, then 30/60; Edit 50/60; the next 20 alerts "The guardian has dealt 60 damage and vanishes" and the row goes. The long rest removes the new one.
*Covers:* `onuse`, E `onadd`, `viewdef`, `onuse` (below and at 60), `onedit`, `longrest.end`.

### Guards and Wards
*Prereq:* Level 11 Wizard.
1. Cast; accept "Requires a silver rod worth 10+ GP"; pick Magic Mouth. Trigger.
2. Long rest. Cast; dismiss the menu.

*Expected:* "Guards and Wards (Magic Mouth)"; Trigger alerts "Webs, Stinking Cloud and Suggestion: save DC N"; the long rest removes it. Dismissed: a plain "Guards and Wards" row.
*Covers:* `onuse` (pick, dismiss), E `onadd`, `onuse`, `longrest.end`.

### Guidance
*Prereq:* Fresh Wizard.
1. Cast Guidance; You; Arcana. Check → Arcana; Check → History.
2. Cast; Other. Cast; You; dismiss the menu.
3. Remove Concentration. Add Effect → Guidance → Sleight of Hand; Check → Sleight of Hand.

*Expected:* Concentration and "Guidance (Arcana)"; Arcana gets a 1d4 group, History doesn't. Other and dismissed each give "Spell (Guidance)". The hand-added row adds 1d4 to Sleight of Hand.
*Covers:* `onuse` (You, Other, dismiss), E `roll.before` (skill match with a spaced name).

### Guiding Bolt
*Prereq:* Level 3 Wizard; in combat.
1. Attack → Guiding Bolt; cast at 1st; Hit.
2. Again at 2nd; Miss.

*Expected:* a ranged spell attack; a hit rolls 4d6 Radiant, then "Guiding Bolt: the next attack roll against the target before the end of your next turn has Advantage". At 2nd a hit would roll 5d6; a miss alerts nothing.
*Covers:* `attack.list`, `onuse` (hit, miss, upcast).

### Gust of Wind
*Prereq:* Level 3 Wizard.
1. Cast Gust of Wind.

*Expected:* "Gust of Wind: each creature in the 60-ft Line makes a STR save DC N or is pushed 15 ft; …"; Concentration only.
*Covers:* `onuse`.

## H

### Hail of Thorns
*Prereq:* Level 3 Wizard; Light Crossbow added; in combat.
1. Attack → Light Crossbow; Hit. On the damage roll pick "Hail of Thorns"; cast at 1st.
2. Attack → Quarterstaff; Hit.
3. Crossbow again; pick it; cast at 2nd.

*Expected:* step 1: the offer appears on the ranged weapon damage roll; the cast spends the Bonus Action and alerts "The target and each creature within 5 ft of it: DEX save DC N; half damage on a success", then opens its own 1d10 Piercing roll with no Hail of Thorns offer; back on the crossbow roll the offer is gone. Step 2: no offer. Step 3: 2d10.
*Covers:* `roll.actions` (ranged weapon gate, own roll, once), `onuse`.

### Hallucinatory Terrain
*Prereq:* Level 7 Wizard.
1. Cast; short rest; long rest.

*Expected:* "Disbelieve: Study action, INT (Investigation) DC N"; a "Spell (Hallucinatory Terrain)" row that survives the short rest and goes at the long rest.
*Covers:* `onuse`.

### Harm
*Prereq:* Level 11 Wizard.
1. Cast Harm.

*Expected:* "CON save DC N. Fail: its HP maximum drops by the damage (not below 1). Success: half damage", then 14d6 Necrotic.
*Covers:* `onuse`.

### Haste
*Prereq:* Level 5 Wizard; in combat.
1. Cast Haste; answer You. Check AC and Speed; Save → DEX; Take Turn.
2. Remove the Concentration row. End Turn; Take Turn; End Turn.
3. Cast; answer Other.
4. Cast; You. Remove the Concentration row; End Combat.
5. Cast; You. Long rest.

*Expected:* step 1: a Haste row; AC +2, Speed 60, the DEX save has Advantage; the turn shows "Action (Haste)" offering Attack, Dash, Disengage, Hide, Utilize. Step 2: AC and Speed return; a Lethargic row with Incapacitated and Can't Move (Speed 0) survives the first End Turn and goes at the second. Step 3: "Spell (Haste)". Step 4: End Combat removes Lethargic. Step 5: the rest ends Haste with no Lethargic (see issues).
*Covers:* `onuse` (You, Other), E Haste `onadd`, `onremove` (by hand, at a rest), `roll.before`, `turn.rows`; E Lethargic `onadd`, `turn.start`, `turn.end`, `combat.end` (End Combat with it up).

### Heal
*Prereq:* Level 13 Wizard below max HP; Blinded, Poisoned ×2 added.
1. Cast at 6th; answer You.
2. Cast at 7th; answer Other.

*Expected:* step 1: a heal roll of a flat 70 heals you (to max); Blinded and both Poisoned go. Step 2: a flat 80 roll that doesn't heal you, then "Heal also ends Blinded, Deafened and Poisoned on the target".
*Covers:* `onuse` (You, Other, upcast).

### Healing Word
*Prereq:* Level 3 Wizard below max HP.
1. Cast at 1st; answer You.
2. Cast at 2nd; answer Other.

*Expected:* a heal roll of 2d4 + mod that asks the target; You heals you. At 2nd, 4d4 + mod; Other leaves your HP.
*Covers:* `onuse` (upcast).

### Heat Metal
*Prereq:* Level 5 Wizard; in combat.
1. Cast at 2nd.
2. Take Turn → Bonus Action → "Heat Metal: again".
3. Cast at 3rd; Trigger the row.

*Expected:* "Heat Metal: CON save DC N or drop it; if it doesn't, Disadvantage on attacks and checks until your next turn" and 2d8 Fire, then Concentration and a Heat Metal row. The Bonus Action repeats both. At 3rd, 3d8 both times.
*Covers:* `onuse`, E `onadd`, `onuse`, `bonusaction.list`.

### Hellish Rebuke
*Prereq:* Level 3 Wizard.
1. Out of combat: Take Damage 1.
2. Begin Combat; Take Damage 1; Cast at 2nd.
3. Take Damage 1.
4. Take Turn; Take Damage of current HP.

*Expected:* step 1: no offer. Step 2: "Hellish Rebuke the creature that damaged you?"; Cast shows "DEX save DC N; half damage on a success", rolls 3d10 Fire, spends the reaction and the slot. Step 3: no offer (reaction used). Step 4: no offer at 0 HP.
*Covers:* `damage.after` (out of combat, reaction used, 0 HP, Cast), `onuse` (upcast).

### Heroes' Feast
*Prereq:* Level 11 Wizard; Poisoned added.
1. Cast; accept "Requires a gem-encrusted bowl…"; answer Yes; Roll the 2d10.
2. Add Frightened; answer Immune. Take Damage 6; answer Poison.
3. Edit; enter 20. Edit; enter 2.
4. Long rest. Cast; answer No. Cast; Yes; dismiss the roll.

*Expected:* step 1: a "Hit Point maximum increase" pool; Max HP and HP rise by its total; Heroes' Feast and Resistance (Poison) rows; Poisoned is gone. Step 2: "Immune to Frightened and Poisoned. Add anyway?" — Immune adds nothing; 3 damage. Step 3: Max HP becomes base + 20 (HP rises by the difference), then base + 2 (HP never above max). Step 4: the rest restores the base Max HP and removes both rows; No adds nothing; a dismissed roll still adds the effect with a random 2d10.
*Covers:* `onuse` (Yes, No, dismissed roll), E `onadd`, `onremove`, `onedit` (up, down), `effect.before`, `longrest.end`.

## Data-only cards

None: every file in this range has code. The only data-only companion (=E Find Steed's
variants) is checked in Find Steed's scenario.

## Suspected card issues

- **Dispel Magic** (`onuse`, line 3): `"Ability" ^Context` is the check's skill, but a cast's Ability is set only from the learned spell's variant (src/cast.c:241), and Learn Spell and the Wizard's own picks learn with ability 0. So for any spell level above the cast level, `^CheckRoll` gets skill 0 and hits `AssertMsg(title, "unknown check")` (src/roll.c:493). Fall back to the class's ability: `"Ability" ^Context [ : 0 = [ _ SpellAbility ] ? ] .`. (The guide's §F.2 says casts carry Ability, so this may be the engine's to fix instead.)
- **Fly, Haste** (=E `onremove`): both skip their end-of-spell consequence with `"Rest" ^Context [] ?`, but no code sets the Rest field: RunShortRest/RunLongRest (src/views/action_menu.c) open no frame, and "Rest" appears in src only in context.c's key list. So Concentration ending at a long rest alerts "Fly ends: you fall…", and Haste adds Lethargic, which then lasts until removed by hand out of combat (it ends only on turn events or End Combat). Chef and Wind Walk rely on the same field. Guide §F.2 and model.md:901 say rests set it.
- **Enhance Ability, Enlarge/Reduce, Greater Invisibility, Greater Restoration, Guidance, Haste** (`onuse`, line 1): all are Action spells of level 5 or lower that Contingency can store, and all ask "Cast on yourself?" or "Are you one of them?" even when Stored. Guide §K.1 says to skip the question then, as Darkvision, Death Ward, Fly and Gaseous Form in this range do.
- **Feather Fall** (=E): the effect ends only when you take falling damage. The spell lasts 1 minute and isn't Concentration, so a landing without damage (or a cast that never ends in a fall) leaves the row forever. Guide §K.2 gives `combat.end` "Remove …?" for 1-minute spells. Feign Death, Fire Shield and others in this range follow their durations.
- **Glyph of Warding** (`onuse`, line 8): the Spell Glyph's `^Prepay` runs the stored spell's gate before anything sets NoConcentration (that mark is set only at Trigger), so storing a Concentration spell while you concentrate asks "Breaks concentration on …"; Don't Cast cancels the store after the Glyph's slot and diamond are spent. Also `"prepared" ^SpellInfo` reads only your own prepared list, so always-prepared spells (from subclasses and feats) can't be stored, though the rules allow any prepared spell.

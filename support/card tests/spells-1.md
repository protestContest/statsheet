# Card tests: spells (1 of 4)

Acid Arrow to Dancing Lights.

Conventions: fixtures are `../Testing.md`'s. The spell a Prereq names is learned and
prepared (Start → Learn Spell). "Cast at Nth" is Spells → the spell → Cast, picking that
slot level. The Fresh Wizard's spell save DC is 13 and spell attack +5 (INT 17, PB 2);
elsewhere "DC" and "mod" mean your spell save DC and INT modifier. Rows are on the
Effects page; Trigger and Edit are in a row's menu (a spell's Edit is in its spellbook
menu). Turn lists are Combat → Take Turn → Action / Bonus Action / React (after Combat →
Begin Combat). Several cards in one file (a spell and its `=E` companion) share one
scenario. Each *Expected* states what the spell's rules text requires and how the app
should show it; where the card's code falls short, the last section says how.

## A

### Acid Arrow
*Prereq:* Level 5 Wizard.
1. Combat → Attack → Acid Arrow; cast at 2nd; Roll; Hit.
2. Trigger the Acid Arrow row.
3. Cast at 3rd; Hit; Trigger the row. Then cast at 2nd and Miss; cast again and dismiss the attack roll.
4. Cast at 3rd, Hit; Begin Combat; End Combat.

*Expected:* the attack list offers Acid Arrow, a ranged spell attack at your spell attack modifier. A hit rolls 4d4 Acid and leaves an "Acid Arrow" row for the 2d4 Acid due at the end of the target's next turn; its Trigger rolls 2d4 Acid and the row goes. At 3rd both grow by 1d4: 5d4, then 3d4. A miss deals half the initial damage only: an alert says the target takes half, the 4d4 Acid roll opens, and no row is added. A dismissed attack does nothing more. The later damage can't outlast the combat: End Combat removes the row.
*Covers:* `attack.list`, `onuse` (hit, miss, dismissed, upcast); Acid Arrow (effect) `onadd`, `onuse`, `combat.end`.

### Acid Splash
*Prereq:* Fresh Wizard.
1. Cast Acid Splash. Repeat on a Level 5 Wizard.

*Expected:* an alert gives the DEX save, DC 13, and that a success takes no damage (no half); then 1d6 Acid. No slot is spent. At level 5 the damage is 2d6.
*Covers:* `onuse`.

### Aid
*Prereq:* Level 5 Wizard below max HP; note Max HP and HP.
1. Cast at 2nd; answer Yes.
2. Edit the Aid row: enter 10. Edit again: enter 5. Edit again and dismiss.
3. Long rest.
4. Cast at 3rd; answer Yes. Cast at 2nd; answer No. Long rest.

*Expected:* the cast asks whether you're one of up to three targets, naming the increase (5). Yes: an "Aid" row, and both Max HP and HP rise by 5. Edit corrects the increase: to 10, both rise 5 more; back to 5, Max HP drops 5 (HP no higher than Max HP); a dismissed Edit changes nothing. The 8-hour spell ends at the long rest: the row goes and Max HP returns. At 3rd the increase is 10 (5 more per slot level above 2), replacing the earlier Aid rather than adding to it. No: a "Spell (Aid)" row, Max HP and HP unchanged; it goes at the long rest.
*Covers:* `onuse` (yes, no, upcast); Aid (effect) `onadd`, `onremove`, `onedit`, `longrest.end`.

### Alter Self
*Prereq:* Level 3 Wizard (Speed 30).
1. Cast; pick Aquatic Adaptation; check Swim Speed on the stat page.
2. Begin Combat; Take Turn → Action → "Alter Self: change option" → Claws.
3. Combat → Attack → "Unarmed Strike (Claws)"; Hit.
4. Change the option to Hooves, then Hooves again; attack. Change to Fangs; attack.
5. Change back to Aquatic Adaptation; remove the Concentration row.
6. Cast again and dismiss the option menu.

*Expected:* Concentration and an "Alter Self (Aquatic Adaptation)" row; Swim Speed equals your Speed (30). Changing the option is a Magic action (detail "Magic action"); Claws drops the Swim Speed to 0 and the row reads (Claws). The attack list has "Unarmed Strike (Claws)": to hit your spellcasting modifier + PB, damage 1d6 + that modifier, Slashing. Hooves: Bludgeoning; picking Hooves again changes nothing, with no alert. Fangs: Piercing. Aquatic Adaptation and Change Appearance give no such attack. Removing Concentration ends the spell: the row and the Swim Speed go. Step 6 leaves a plain "Alter Self" row with no attack entry.
*Covers:* `onuse` (pick, dismissed); Alter Self (effect) `onadd`, `onremove`, `action.list`, `attack.list`.

### Animal Friendship
*Prereq:* Fresh Wizard.
1. Cast at 1st. Short rest; long rest.

*Expected:* an alert: one Beast (one more per slot level above 1), WIS save DC 13 or Charmed, and the spell ends if you or an ally damages it. The 24-hour spell leaves a "Spell (Animal Friendship)" row that survives the short rest and goes at the long rest.
*Covers:* `onuse`.

### Animal Messenger
*Prereq:* Level 5 Wizard.
1. Cast as a Ritual. Long rest.
2. Cast at 3rd. Long rest.

*Expected:* the alert gives the CHA save DC, says a Beast whose CR isn't 0 succeeds automatically, and gives the duration: 24 hours, plus 48 per slot level above 2. The ritual spends no slot; its "Spell (Animal Messenger)" row goes at the long rest. At 3rd the alert says 72 hours, and the row outlasts the next long rest (removed by hand). (See the last section.)
*Covers:* `onuse` (ritual, upcast).

### Animal Shapes
*Prereq:* Level 15 Wizard.
1. Cast; Yes; enter 37 Hit Points.
2. Cast Fire Bolt; Cancel.
3. Begin Combat; Take Turn → Action (look over the list); Bonus Action → "End Animal Shapes".
4. Long rest; cast; No. Long rest; cast; Yes; dismiss the number prompt. Long rest.

*Expected:* Temp HP 37 (the first form's Hit Points), an "Animal Shapes" row, and Can't Cast (the form can't cast spells): Fire Bolt asks "Can't cast spells". On later turns a Magic action can transform you again (an Action entry; no new temp HP). Ending it as a Bonus Action removes both rows, and the form's remaining temp HP vanish (Temp HP 0). No: a "Spell (Animal Shapes)" row, no temp HP. A dismissed prompt gives no temp HP but still adds the row. The 24-hour spell ends at the long rest, rows and all.
*Covers:* `onuse` (yes, no, dismissed); Animal Shapes (effect) `onadd`, `onremove`, `bonusaction.list`, `longrest.end`.

### Animate Dead
*Prereq:* Level 7 Wizard.
1. Cast at 3rd → Animate new Undead.
2. Take Turn → Bonus Action; Edit the row: enter 3; Edit again and dismiss.
3. Cast at 3rd → Reassert control. Cast at 4th and dismiss the menu.
4. Long rest.

*Expected:* the alert says "Up to 1 Undead, each from a different corpse or pile of bones"; an "Animate Dead" row showing "Undead 1". The Bonus Action list has "Command Undead" (detail "within 60 ft"), which only spends the Bonus Action. Edit sets the count to 3; dismissing keeps it. Reassert renews control over up to 4 (two more per slot level above 3); at 4th, a new animation (the dismissed menu's default) is up to 3. Control lasts 24 hours from each cast, so the long rest removes every Animate Dead row. (See the last section.)
*Covers:* `onuse` (new, reassert, dismissed, upcast); Animate Dead (effect) `onadd`, `onedit`, `viewdef`, `bonusaction.list`, `longrest.end`.

### Animate Objects
*Prereq:* Level 11 Wizard.
1. Cast at 5th.
2. Take Turn → Bonus Action.
3. Trigger the row → Medium or smaller; Hit. Trigger → Large; Hit. Trigger → Huge; Hit. Trigger and dismiss.
4. Cast at 6th; Trigger each size again.

*Expected:* Concentration; an alert says up to (mod) objects, a Large one counting as 2 and a Huge one as 3; an "Animate Objects" row. The Bonus Action list has "Command objects" (detail "within 500 ft"), which only spends it. Each Trigger is one object's Slam, a melee attack at your spell attack modifier: 1d4 + 3 Force (Medium or smaller), 2d6 + 3 + mod (Large), 2d12 + 3 + mod (Huge); a dismissed menu does nothing. At 6th each gains a die: 2d4, 3d6, 3d12.
*Covers:* `onuse`; Animate Objects (effect) `onadd`, `bonusaction.list`, `onuse` (each size, dismissed, upcast).

### Antimagic Field
*Prereq:* Level 15 Wizard.
1. Cast. Cast Fire Bolt; Cancel.
2. Remove the Concentration row.

*Expected:* Concentration, an "Antimagic Field" row and Can't Cast: no one casts in the aura, so Fire Bolt asks "Can't cast spells". The row says your magic items and other spells on you are suppressed (the app keeps their numbers; the table applies it). Removing Concentration removes all three.
*Covers:* `onuse`; Antimagic Field (effect) `onadd`.

### Antipathy/Sympathy
*Prereq:* Level 15 Wizard.
1. Cast; pick Sympathy. Trigger the row.
2. Long rest; cast again; dismiss the menu.
3. Long rest. Add Effect → Antipathy/Sympathy → Antipathy; Trigger it.

*Expected:* no Concentration; an "Antipathy/Sympathy (Sympathy)" row whose Trigger shows the WIS save DC (for a creature of the chosen kind coming within 120 ft, or ending its turn farther away). The dismissed menu adds a plain "Antipathy/Sympathy" row beside it. The 10-day spell survives the long rests. The hand-added row's Trigger shows your own DC.
*Covers:* `onuse` (pick, dismissed); Antipathy/Sympathy (effect) `onadd`, `onuse`.

### Arcane Eye
*Prereq:* Level 7 Wizard.
1. Cast. Take Turn → Bonus Action → "Arcane Eye: move". Remove the Concentration row.

*Expected:* Concentration and an "Arcane Eye" row; moving the eye up to 30 ft is a Bonus Action (the entry only spends it). Removing Concentration removes the row.
*Covers:* `onuse`; Arcane Eye (effect) `bonusaction.list`.

### Arcane Gate
*Prereq:* Level 11 Wizard.
1. Cast. Take Turn → Bonus Action → "Arcane Gate: turn portals".

*Expected:* an "Arcane Gate" row under Concentration; changing the portals' facing is a Bonus Action (the entry only spends it).
*Covers:* `onuse`; Arcane Gate (effect) `bonusaction.list`.

### Arcane Hand
*Prereq:* Level 11 Wizard.
1. Cast at 5th → Clenched Fist; Hit.
2. Begin Combat; Take Turn → Bonus Action → "Hand: move and act" → Forceful Hand. End Turn; repeat with Grasping Hand, Interposing Hand, Crush, and dismissing the menu.
3. Cast at 6th → Grasping Hand; then the Bonus Action → Clenched Fist; Crush.
4. Long rest; cast at 5th → Forceful Hand; recast at 5th → Interposing Hand.

*Expected:* Concentration and an "Arcane Hand" row each cast; the cast and each later Bonus Action pick one effect. Clenched Fist: a melee spell attack, 5d8 Force (2d8 more per slot level above 5: 7d8 at 6th). Forceful Hand: STR save DC, or pushed up to 5 + 5 × mod ft. Grasping Hand: DEX save DC, or Grappled with an escape DC equal to your spell save DC. Interposing Hand: you have Half Cover against attacks and effects from or through its space. Crush (Bonus Action only): 4d6 + mod Bludgeoning (6d6 + mod at 6th). A dismissed menu does nothing; the row stays.
*Covers:* `onuse` (all four options, dismissed, upcast); Arcane Hand (effect) `onadd`, `bonusaction.list` (all five options, dismissed).

### Arcane Sword
*Prereq:* Level 13 Wizard.
1. Combat → Attack → Arcane Sword; confirm "Requires a miniature sword worth 250+ GP"; Hit.
2. Take Turn → Bonus Action → "Arcane Sword: attack"; Hit.

*Expected:* the attack list offers Arcane Sword; the cast makes a melee spell attack, 4d12 + mod Force on a hit, and adds an "Arcane Sword" row under Concentration. On later turns a Bonus Action (detail "move 30 ft") repeats the same attack.
*Covers:* `attack.list`, `onuse`; Arcane Sword (effect) `onadd`, `bonusaction.list`.

### Arcane Vigor
*Prereq:* Level 5 Wizard below max HP, 5 Hit Dice left.
1. Cast at 2nd; prompt "Arcane Vigor: Hit Point Dice to roll": enter 2; answer the heal.
2. Cast at 3rd; dismiss the prompt.
3. Stat page: Edit NumHitDie to 0. Cast; Cancel. Cast; Cast anyway.

*Expected:* you roll one or two unexpended Hit Dice (one more per slot level above 2: the prompt allows 1–2, then 1–3) and regain their total + mod: a 2d6 + mod heal on you, and NumHitDie drops by 2. Dismissed: nothing healed or spent but the slot. With no Hit Dice the cast first asks "Arcane Vigor: you have no Hit Point Dice to spend. Cast anyway?"; Cancel spends nothing; Cast anyway spends the slot and alerts "Arcane Vigor: no Hit Point Dice to spend".
*Covers:* `cast.before` (both answers), `onuse` (roll, dismissed, no dice, upcast).

### Armor of Agathys
*Prereq:* Level 3 Wizard.
1. Cast at 1st.
2. Health → Take Damage 3 → "A melee attack". Take Damage 4 → "A ranged attack".
3. Cast at 2nd. Edit the row: cast level 3. Take Damage 2 → melee. Short rest.

*Expected:* Temp HP 5 and an "Armor of Agathys" row. A melee hit alerts that the attacker takes 5 Cold damage (Temp HP 2). The ranged hit doesn't; it empties the temp HP (HP −2), and with no temp HP left the spell ends (the row goes). At 2nd: Temp HP 10 and 10 Cold (5 more of each per slot level above 1); after the Edit the alert says 15. The 1-hour spell ends at the short rest.
*Covers:* `onuse`; Armor of Agathys (effect) `onadd`, `onedit`, `damage.after` (melee, other, temp HP gone), `shortrest.end`, `longrest.end`.

### Arms of Hadar
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.

*Expected:* an alert gives the STR save DC, half damage on a success, and that a failed target can't take Reactions until the start of its next turn; 2d6 Necrotic, then 3d6 at 2nd.
*Covers:* `onuse`.

### Astral Projection
*Prereq:* Level 17 Wizard at full HP.
1. Cast (1-hour casting); confirm the component.
2. Take Damage 5. Then Take Damage more than your HP.
3. Long rest; cast again; Take Turn → Action → "Dismiss Astral Projection".

*Expected:* the confirm reads the whole component: "Requires for each of the spell's targets, one jacinth worth 1,000+ GP and one silver bar worth 100+ GP, all of which the spell consumes". An "Astral Projection" row showing "Body HP" = your HP at the cast. Damage to the astral form lowers HP but not Body HP. At 0 HP the spell ends for you: you aren't dying (HP 1 until you set it), the row goes, and an alert says you're back in your body with (Body HP) Hit Points, to set in the Health menu. Dismissing (a Magic action) shows the same alert. The spell lasts until dismissed: the long rest keeps it.
*Covers:* `onuse`; Astral Projection (effect) `onadd`, `viewdef`, `action.list`, `damage.zero`, `onremove`.

### Augury
*Prereq:* Level 3 Wizard.
1. Cast as a Ritual; confirm "Requires specially marked sticks, bones, cards, or other divinatory tokens worth 25+ GP".
2. Cast it four more times.
3. Spells → Augury → Edit: enter 0. Cast.
4. Long rest; cast once.

*Expected:* the first cast since a long rest always gets an omen: "Augury: the DM gives an omen (Weal, Woe, Weal and woe, or Indifference)". Each later cast before a long rest has a cumulative 25% chance of "Augury: no answer (cast again since your last Long Rest)": 25%, 50%, 75%, and the fifth cast always. Editing the count to 0 makes the next cast a first one (an omen). After the long rest the first cast answers again.
*Covers:* `onuse` (answer, no answer), `onedit`, `longrest.end`.

### Aura of Life
*Prereq:* Level 7 Wizard.
1. Cast. Take Damage 10 → Necrotic.
2. Remove the Concentration row. Add Effect → Aura of Life (an ally's aura).
3. Begin Combat. Take Damage equal to your HP; Exit the death-save screen. Take Turn.
4. End Turn; Take Turn.

*Expected:* Concentration, an "Aura of Life" row and Resistance (Necrotic): the damage type is asked and 10 Necrotic becomes 5. (At 0 HP your own cast's Concentration ends, so the 0-HP rule is tested on an ally's aura, added by hand.) Starting your turn at 0 HP in it, you regain 1 HP (HP 1, no death save). Above 0 HP, the turn's start changes nothing.
*Covers:* `onuse`; Aura of Life (effect) `onadd`, `turn.start` (0 HP, above 0).

### Aura of Purity
*Prereq:* Level 7 Wizard.
1. Cast. Dice Check → Save → CON; answer Poisoned.
2. Save → WIS; answer No condition. Dice Check → Check → Insight.
3. Take Damage 10 → Poison.

*Expected:* Concentration, an "Aura of Purity" row and Resistance (Poison). A save asks once whether it imposes or ends a condition; Blinded, Charmed, Deafened, Frightened, Paralyzed, Poisoned or Stunned brings Advantage (Poisoned here), No condition doesn't; a check asks nothing. 10 Poison damage becomes 5.
*Covers:* `onuse`; Aura of Purity (effect) `onadd`, `roll.before`.

### Aura of Vitality
*Prereq:* Level 5 Wizard below max HP.
1. Cast at 3rd; answer You.
2. Trigger the row; answer Other.
3. Begin Combat; Take Turn; answer the heal You. Open the Bonus Action list.

*Expected:* Concentration and an "Aura of Vitality" row; creating the aura restores 2d6 HP to one creature in it (You raises your HP, Other doesn't). Outside combat the Trigger offers the same heal. At the start of each of your turns the app offers the 2d6 heal; it takes no action, so the Bonus Action stays unspent. (See the last section.)
*Covers:* `onuse`; Aura of Vitality (effect) `onadd`, `onuse`, `bonusaction.list`.

### Awaken
*Prereq:* Level 9 Wizard.
1. Cast (8-hour casting).

*Expected:* confirm "Requires an agate worth 1,000+ GP, which the spell consumes"; then an alert: the target is Charmed by you for 30 days, or until you or your allies damage it. Instantaneous: no row.
*Covers:* `onuse`.

## B

### Bane
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.
2. Remove Concentration. Add Effect → Bane twice.
3. Dice Check → Save → DEX. Combat → Attack → Fire Bolt. Dice Check → Check → Arcana.

*Expected:* alerts: up to 3 creatures (one more per slot level above 1: 4 at 2nd), CHA save DC, and on a failure they subtract 1d4 from attack rolls and saves. Only a Concentration row (the targets are others). With Bane on you from two casters it doesn't stack: the save and the attack each get one −1d4 group; the check gets none.
*Covers:* `onuse`; Bane (effect) `roll.before`.

### Banishing Smite
*Prereq:* Level 11 Wizard with the Quarterstaff.
1. Combat → Attack → Quarterstaff; Hit. On the damage roll pick "Banishing Smite"; cast at 5th.
2. Attack with Fire Bolt; Hit. Attack with Unarmed Strike; Hit.
3. Spells → Banishing Smite → Cast.

*Expected:* a hit with a melee weapon or an Unarmed Strike offers "Banishing Smite" on its damage roll (Fire Bolt's doesn't). Casting it alerts: at 50 HP or fewer after this attack, the target makes a CHA save DC (DC) or is banished (Incapacitated) while the spell lasts; it adds 5d10 Force to the open roll, and the offer is gone. Each cast leaves Concentration. Cast outright: the alert, then its own 5d10 Force roll.
*Covers:* `roll.actions` (melee weapon, unarmed, ranged spell, applied), `onuse` (in a damage roll, alone).

### Banishment
*Prereq:* Level 9 Wizard.
1. Cast at 4th; then at 5th.

*Expected:* an alert: up to 1 creature (one more per slot level above 4: 2 at 5th), CHA save DC, or banished to a demiplane, Incapacitated, while the spell lasts. A Concentration row.
*Covers:* `onuse`.

### Barkskin
*Prereq:* Level 5 Wizard (AC 11).
1. Cast; answer You. Short rest.
2. Cast; answer Other. Short rest.
3. Cast on Mage Armor (AC 14); answer You; Remove the Barkskin row.

*Expected:* no Concentration. You: AC 17 (your AC can't be lower than 17) and a "Barkskin" row; the 1-hour spell ends at the short rest and AC is 11 again. Other: a "Spell (Barkskin)" row, AC unchanged, gone at the short rest. With Mage Armor AC goes 14 → 17 → 14.
*Covers:* `onuse` (you, other); Barkskin (effect) `onadd`, `onremove`, `shortrest.end`, `longrest.end`.

### Beacon of Hope
*Prereq:* Level 5 Wizard below max HP; Add Item → Potion of Healing x2.
1. Cast; answer Yes.
2. Dice Check → Save → WIS; Save → DEX.
3. Use a potion; answer You. Use the other; answer Other.
4. Take Damage equal to your HP; roll a death save.
5. Cast; answer No.

*Expected:* Concentration and a "Beacon of Hope" row. WIS saves and Death Saving Throws have Advantage; the DEX save doesn't. Healing you regain is the maximum possible: the You potion's dice land at their maximum (2d4 + 2 = 10); the Other heal rolls normally. No: a "Spell (Beacon of Hope)" row and no Advantage.
*Covers:* `onuse` (yes, no); Beacon of Hope (effect) `roll.before`, `roll.after`.

### Befuddlement
*Prereq:* Level 15 Wizard.
1. Cast.

*Expected:* an alert gives the INT save DC: on a failure, 10d12 Psychic and the target can't cast spells or take the Magic action (it repeats the save every 30 days); on a success, half damage only. Then 10d12 Psychic. No row.
*Covers:* `onuse`.

### Bestow Curse
*Prereq:* Level 9 Wizard, concentrating on Detect Magic.
1. Cast at 3rd (confirm the break); answer Cursed; pick Necrotic.
2. Combat → Attack → Fire Bolt; Hit; on the damage roll pick "Bestow Curse".
3. Cast at 3rd; answer Saved.
4. Cast Detect Magic; cast Bestow Curse at 5th; Cursed; dismiss the menu. Long rest.
5. Add Effect → Cursed → WIS. Save → WIS; Check → Insight; Save → INT.
6. Add Effect → Cursed → Attacks. Attack with Fire Bolt; before rolling, pick "Cursed: vs the caster".
7. Add Effect → Cursed → Dodge; on its "Caster's DC" row enter 14. Begin Combat; Take Turn.
8. Add Effect → Cursed → Necrotic; Trigger it. Trigger the WIS row.

*Expected:* the cast asks "WIS save DC (DC). Is the target cursed?". Step 1: Concentration (replacing Detect Magic's) and a "Bestow Curse (Necrotic)" row; your damage roll against the target offers an extra 1d8 Necrotic (detail "cursed target"), once per roll. Saved: the spell ends (no Concentration, no row). At 5th the spell needs no Concentration (no break confirm; Detect Magic stays) and lasts 8 hours: a "Bestow Curse (STR)" row (the menu's first option), gone at the long rest. Cursed on you: WIS gives Disadvantage on WIS saves and checks (Insight), not on INT; Attacks offers Disadvantage before the d20 rolls; Dodge: its row shows "DC 14", and your turn's start rolls a WIS save "Cursed" against 14, a failure alerting "Cursed: take the Dodge action this turn"; Necrotic: Trigger rolls 1d8 "Cursed: extra Necrotic" and you take it. The WIS row's Trigger does nothing.
*Covers:* `cast.before` (level 3, 5+), `onuse` (cursed, saved, dismissed); Bestow Curse (effect) `onadd`, `longrest.end`, `roll.actions`; Cursed `setup`, `roll.before`, `roll.actions`, `turn.start`, `onuse`.

### Black Tentacles
*Prereq:* Level 7 Wizard.
1. Cast. Trigger the row.

*Expected:* Concentration; an alert: each creature in the 20-ft square makes a STR save DC (DC), or takes 3d6 Bludgeoning and is Restrained; escaping takes an action and a STR (Athletics) check against your DC. 3d6 Bludgeoning; a "Black Tentacles" row. Trigger (a creature entering or ending its turn there): the same STR save and 3d6 Bludgeoning.
*Covers:* `onuse`; Black Tentacles (effect) `onadd`, `onuse`.

### Blade Barrier
*Prereq:* Level 11 Wizard.
1. Cast. Trigger the row.

*Expected:* Concentration; the DEX save DC with half damage on a success, and 6d10 Force, both at the cast and on each Trigger; a "Blade Barrier" row.
*Covers:* `onuse`; Blade Barrier (effect) `onadd`, `onuse`.

### Blade Ward
*Prereq:* Fresh Wizard.
1. Cast. Trigger the row.

*Expected:* no slot spent; Concentration and a "Blade Ward" row. Trigger opens a 1d4 roll titled "Blade Ward: the attacker subtracts this".
*Covers:* `onuse`; Blade Ward (effect) `onuse`.

### Bless
*Prereq:* Fresh Wizard.
1. Cast; confirm "Requires a Holy Symbol worth 5+ GP"; answer Yes.
2. Dice Check → Save → CON; Combat → Attack → Fire Bolt; Dice Check → Check → Arcana.
3. Add Effect → Bless; roll a save.
4. Cast again; answer No.

*Expected:* the cast asks whether you're one of up to 3 creatures; Yes: Concentration and a "Bless" row. Saves and attack rolls get +1d4; checks don't. Bless from a second source doesn't stack: still one +1d4. No: Concentration and "Spell (Bless)", no dice.
*Covers:* `onuse` (yes, no); Bless (effect) `roll.before`.

### Blight
*Prereq:* Level 9 Wizard.
1. Cast at 4th; then at 5th.

*Expected:* an alert: CON save DC, half damage on a success, and a Plant fails automatically; 8d8 Necrotic, then 9d8 at 5th.
*Covers:* `onuse`.

### Blinding Smite
*Prereq:* Level 7 Wizard with the Quarterstaff.
1. Attack with the Quarterstaff; Hit; pick "Blinding Smite" on the damage roll; cast at 3rd. Next attack: cast at 4th.
2. Attack with Fire Bolt; Hit.
3. Spells → Blinding Smite → Cast at 3rd.

*Expected:* a melee weapon hit offers "Blinding Smite"; casting it alerts that the target is Blinded and makes a CON save DC (DC) at the end of each of its turns to end it, and adds 3d8 Radiant to the open roll (4d8 at 4th); the offer goes once used. No offer on Fire Bolt. Cast outright: the alert and its own 3d8 Radiant roll. Concentration each time.
*Covers:* `roll.actions`, `onuse` (in a damage roll, alone, upcast).

### Blindness/Deafness
*Prereq:* Level 5 Wizard.
1. Cast at 2nd → Not you. Cast at 3rd → You: Deafened.
2. Begin Combat; Take Turn; End Turn (repeat until the save succeeds).
3. Add Effect → Blindness/Deafness → Blinded; Caster's DC 12. End Combat.

*Expected:* no Concentration. The alert: 1 creature (one more per slot level above 2: 2 at 3rd), CON save DC (DC) or Blinded or Deafened, repeating the save at the end of each of its turns. Not you: a "Spell (Blindness/Deafness)" row. You: Deafened: a "Blindness/Deafness (Deafened)" row with Deafened, its DC yours. Each End Turn rolls a CON save "Blindness/Deafness" against it; a success ends it (the row and Deafened go). Hand-added: the row shows "DC 12" and adds Blinded. The 1-minute spell asks at End Combat "Remove Blindness/Deafness?": Remove ends it, Keep keeps it.
*Covers:* `onuse` (not you, you); Blindness/Deafness (effect) `setup`, `onadd` (cast, by hand), `turn.end`, `combat.end`.

### Blink
*Prereq:* Level 5 Wizard.
1. Cast. Begin Combat; Take Turn; End Turn. Repeat until the d6 lands 4–6, then Take Turn.
2. End Combat; Keep. End Combat again (after Begin Combat); Remove.

*Expected:* a "Blink" row, no Concentration. Each End Turn rolls 1d6 "Blink"; on 4–6 an alert says you're on the Ethereal Plane until your next turn, and the next Take Turn alerts that you return to a space within 10 ft of where you left; 1–3 says nothing. The 1-minute spell asks at End Combat "Remove Blink?".
*Covers:* `onuse`; Blink (effect) `turn.end`, `turn.start`, `combat.end`.

### Bubbling Cauldron
*Prereq:* Level 11 Wizard.
1. Cast; confirm "Requires a gilded ladle worth 500+ GP"; pick Potion of Healing.
2. Trigger → You. Trigger → Ally.
3. Begin Combat; Take Turn → Bonus Action → "Bubbling Cauldron: take a potion"; repeat until it's empty.
4. Long rest; cast again (Potion of Healing); check Items. Long rest; cast again; dismiss the menu; Trigger; short rest.

*Expected:* a "Bubbling Cauldron (Potion of Healing)" row with (mod, at least 1) potions as pips. You adds a Potion of Healing to Items, Ally adds nothing; each spends a pip. Taking one is a Bonus Action. The last one alerts "That was the last potion: the cauldron disappears" and the row goes. Casting again makes the cauldron's unconsumed potions from the earlier cast disappear: the Potions of Healing it gave you leave Items. Dismissed: a plain row whose Trigger asks nothing and spends a pip. The 10-minute spell ends at the short rest.
*Covers:* `onuse` (pick, dismissed); Bubbling Cauldron (effect) `state` pool, `onadd`, `onuse` (you, ally, other potion, last), `bonusaction.list`, `shortrest.end`, `longrest.end`.

### Burning Hands
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.

*Expected:* the DEX save DC with half damage on a success; 3d6 Fire, then 4d6 at 2nd.
*Covers:* `onuse`.

## C

### Call Lightning
*Prereq:* Level 7 Wizard.
1. Cast at 3rd; "Outdoors in a storm? (+1d10 damage)" → No. Trigger the row.
2. Begin Combat; Take Turn → Action → "Call Lightning: bolt".
3. Cast at 4th; Yes. Trigger.

*Expected:* each bolt alerts the DEX save DC, half damage on a success. No: 3d10 Lightning, Concentration and a "Call Lightning" row; another bolt is a Magic action (the Action entry) or, out of combat, the Trigger: 3d10 each. At 4th in a storm: 1d10 per slot level above 3 plus 1d10 for the storm, 5d10; a "Call Lightning (Storm)" row whose Trigger rolls 5d10.
*Covers:* `onuse` (storm, no storm, upcast); Call Lightning (effect) `onadd`, `onuse`, `action.list`.

### Calm Emotions
*Prereq:* Level 3 Wizard.
1. Cast.

*Expected:* an alert: each Humanoid in the Sphere makes a CHA save DC (DC) (the effects on a failure are the table's); a Concentration row only.
*Covers:* `onuse`.

### Chain Lightning
*Prereq:* Level 13 Wizard.
1. Cast at 6th; then at 7th.

*Expected:* an alert: up to 4 targets (the first and three leaps; one more leap per slot level above 6: 5 at 7th), DEX save DC, half damage on a success; 10d8 Lightning both times.
*Covers:* `onuse`.

### Charm Monster
*Prereq:* Level 9 Wizard.
1. Cast at 4th; then at 5th. Short rest.

*Expected:* an alert: up to 1 creature (2 at 5th), WIS save DC (DC) with Advantage if you or your allies are fighting it, or Charmed until the spell ends or you or your allies damage it. "Spell (Charm Monster)" rows; the 1-hour spell ends at the short rest.
*Covers:* `onuse`.

### Charm Person
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd. Short rest.

*Expected:* the same alert for up to 1 Humanoid (2 at 2nd); a "Spell (Charm Person)" row each, gone at the short rest (1 hour).
*Covers:* `onuse`.

### Chill Touch
*Prereq:* Fresh Wizard.
1. Combat → Attack → Chill Touch; Hit. Again; Miss. Repeat on a Level 5 Wizard.

*Expected:* a melee spell attack at +5; a hit rolls 1d10 Necrotic, then alerts that the target can't regain Hit Points until the end of your next turn; a miss shows nothing. At level 5, 2d10.
*Covers:* `attack.list`, `onuse` (hit, miss).

### Chromatic Orb
*Prereq:* Level 3 Wizard.
1. Combat → Attack → Chromatic Orb; cast at 1st; confirm "Requires a diamond worth 50+ GP"; pick Fire; Hit.
2. On the damage roll, type the d8s 4, 4, 2.
3. Leap; Hit; type a pair again.
4. Cast at 2nd; Cold; Hit with a pair; Leap; Hit with a pair; Leap; Hit with a pair.
5. Cast once more and dismiss the type menu.

*Expected:* a ranged spell attack, 3d8 Fire on a hit (1d8 more per slot level above 1). Two matching d8s ask "Matching d8s: the orb leaps to a creature within 30 ft it hasn't targeted. Attack it?" (Leap/Stop); Leap makes a new attack and damage roll. The orb leaps at most as many times as the slot's level: at 1st the second pair doesn't ask; at 2nd, 4d8 Cold and two leaps, the third pair not asking. No pair, a miss or Stop ends the cast. A dismissed type menu ends it (the slot is spent).
*Covers:* `attack.list`, `state`, `onuse` (leap loop, leaps left, stop, miss, dismissed), `roll.after`.

### Circle of Death
*Prereq:* Level 13 Wizard.
1. Cast at 6th; then at 7th.

*Expected:* confirm "Requires the powder of a crushed black pearl worth 500+ GP"; the CON save DC, half damage on a success; 8d8 Necrotic, then 10d8 at 7th (2d8 per slot level above 6).
*Covers:* `onuse`.

### Circle of Power
*Prereq:* Level 9 Wizard.
1. Cast. (Answer each Concentration save's source question "Nothing magical".)
2. Dice Check → Save → DEX → "A spell"; pass it. Take Damage 10 → None.
3. Save → "Nothing magical". Take Damage 4.
4. Save → "Other magic"; fail it. Take Damage 6.
5. Save → "A spell". Begin Combat; Take Turn; Take Damage 3.

*Expected:* Concentration and a "Circle of Power" row. Saves against spells and magical effects have Advantage; the nonmagical one doesn't. A successful save against a magical effect that allows half damage means no damage: after step 2's save the damage asks whether it's half damage from a save you succeeded on, and None takes 0. Damage after a nonmagical or failed save takes its full amount without asking. Step 5's damage isn't from that save: full damage, no question.
*Covers:* `onuse`; Circle of Power (effect) `state`, `roll.before`, `damage.before` (none, take it, not pending), `turn.start`.

### Clairvoyance
*Prereq:* Level 5 Wizard.
1. Cast at 3rd (10-minute casting); confirm its focus; pick Hearing.
2. Trigger the row. Take Turn → Bonus Action → "Clairvoyance: switch".
3. Cast again; dismiss the menu.

*Expected:* the confirm reads the whole component: "Requires a focus worth 100+ GP, either a jeweled horn for hearing or a glass eye for seeing". Concentration and a "Clairvoyance (Hearing)" row; switching sense is a Bonus Action: the Trigger switches it to (Seeing), the Bonus Action back to (Hearing). Dismissed: (Seeing).
*Covers:* `onuse` (pick, dismissed); Clairvoyance (effect) `onuse`, `bonusaction.list`.

### Cloud of Daggers
*Prereq:* Level 5 Wizard.
1. Cast at 2nd. Trigger the row.
2. Take Turn → Action → "Cloud of Daggers: move" → Yes. Repeat → No.
3. Cast at 3rd; Trigger.

*Expected:* Concentration; 4d4 Slashing at the cast and on each Trigger; a "Cloud of Daggers" row. Moving the Cube is a Magic action (detail "Magic action, 30 ft"); it asks "Did the Cube move into a creature's space?": Yes rolls 4d4, No only spends the Action. At 3rd, 6d4 (2d4 per slot level above 2) both times.
*Covers:* `onuse` (upcast); Cloud of Daggers (effect) `onadd`, `onuse`, `action.list` (yes, no).

### Cloudkill
*Prereq:* Level 11 Wizard.
1. Cast at 5th. Trigger the row.
2. Cast at 6th; Trigger.
3. Remove Concentration; Add Effect → Cloudkill; Trigger.

*Expected:* the CON save DC, half damage on a success, each time; 5d8 Poison at the cast and on Trigger, 6d8 at 6th (the cast's level is kept); the hand-added row rolls 5d8.
*Covers:* `onuse`; Cloudkill (effect) `onadd`, `onuse` (captured level, fallback).

### Color Spray
*Prereq:* Fresh Wizard.
1. Cast.

*Expected:* an alert: CON save DC 13, or Blinded until the end of your next turn; no row.
*Covers:* `onuse`.

### Command
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.

*Expected:* an alert: up to 1 creature (2 at 2nd), WIS save DC (DC), or it follows the command on its next turn.
*Covers:* `onuse`.

### Commune
*Prereq:* Level 9 Wizard.
1. Cast as a Ritual five times.
2. Spells → Commune → Edit: enter 0. Cast.
3. Long rest; cast once.

*Expected:* the first cast since a long rest always answers: "Commune: ask up to three yes-or-no questions"; later casts risk "Commune: no answer (cast again since your last Long Rest)" at a cumulative 25% each: 25%, 50%, 75%, then always. Editing the count to 0 makes the next cast answer. After the long rest it answers again.
*Covers:* `onuse`, `onedit`, `longrest.end`.

### Compelled Duel
*Prereq:* Level 5 Wizard.
1. Cast; Saved.
2. Cast; Failed.
3. Combat → Attack → Fire Bolt: at "Compelled Duel ends if you cast a spell on an enemy other than its target" pick Keep; on the attack roll pick "End Compelled Duel".
4. Cast; Failed. Cast Magic Missile → End.
5. Cast; Failed. Cast Detect Magic.
6. Cast; Failed. Begin Combat; Take Turn; End Turn → Keep; Take Turn; End Turn → End.

*Expected:* the cast asks for the WIS save (DC), naming the failure's effects. Saved: the spell ends (no Concentration). Failed: Concentration and a "Compelled Duel" row. The spell ends if you attack another creature (the attack roll's offer, detail "attacking another creature"), cast a spell on another enemy (asked after a cast; End ends it), or end your turn more than 30 ft from the target (asked at End Turn). A Concentration spell ends it anyway: Detect Magic asks only "Breaks concentration on Compelled Duel".
*Covers:* `onuse` (failed, saved); Compelled Duel (effect) `roll.actions`, `cast.after` (keep, end, concentration spell), `turn.end`.

### Compulsion
*Prereq:* Level 7 Wizard.
1. Cast. Take Turn → Bonus Action → "Compulsion: direction".

*Expected:* an alert: creatures of your choice make a WIS save DC (DC) or are Charmed, each repeating the save after its forced move; Concentration and a "Compulsion" row; designating a direction is a Bonus Action (detail "Charmed targets") that only spends it.
*Covers:* `onuse`; Compulsion (effect) `bonusaction.list`.

### Cone of Cold
*Prereq:* Level 11 Wizard.
1. Cast at 5th; then at 6th.

*Expected:* the CON save DC, half damage on a success; 8d8 Cold, then 9d8 at 6th.
*Covers:* `onuse`.

### Confusion
*Prereq:* Level 9 Wizard.
1. Cast at 4th; then at 5th.

*Expected:* Concentration; an alert: each creature in a 10-ft-radius Sphere makes a WIS save DC (DC) or is confused (the 1d10 table), repeating the save at the end of each of its turns; at 5th the radius is 15 ft.
*Covers:* `onuse`.

### Conjure Animals
*Prereq:* Level 7 Wizard.
1. Cast at 3rd. Dice Check → Save → STR → Yes; again → No. Save → DEX.
2. Trigger the row. Cast at 4th; Trigger.

*Expected:* Concentration and a "Conjure Animals" row. STR saves ask "Within 5 ft of your pack?": Yes gives Advantage, No doesn't; other saves ask nothing. Trigger: the DEX save DC, no damage on a success, 3d10 Slashing on a failure (4d10 at 4th).
*Covers:* `onuse`; Conjure Animals (effect) `onadd`, `roll.before`, `onuse`.

### Conjure Barrage
*Prereq:* Level 7 Wizard.
1. Cast at 3rd; then at 4th.

*Expected:* no component confirm (the weapon is priced in CP); the DEX save DC, half damage on a success; 5d8 Force, then 6d8 at 4th.
*Covers:* `onuse`.

### Conjure Celestial
*Prereq:* Level 15 Wizard below max HP.
1. Cast at 7th. Trigger → Healing Light → You. Trigger → Searing Light. Trigger and dismiss.
2. Cast at 8th; Trigger each light.

*Expected:* Concentration, a "Conjure Celestial" row, and an alert to Trigger the row to bathe each creature in the Cylinder in a light. Healing Light: a 4d12 + mod heal (asking the target; You heals you); Searing Light: the DEX save DC, half damage on a success, 6d12 Radiant; dismissed: nothing. At 8th: 5d12 + mod and 7d12.
*Covers:* `onuse`; Conjure Celestial (effect) `onadd`, `onuse` (both lights, dismissed, upcast).

### Conjure Elemental
*Prereq:* Level 11 Wizard.
1. Cast at 5th → "Water: Cold". Trigger → Engulf (8d8). Trigger → "Restrained, fails again (4d8)". Trigger and dismiss.
2. Long rest; recast with Air and Earth at 5th, then Fire at 6th, triggering Engulf each time.
3. Recast and dismiss the element menu.

*Expected:* Concentration and a "Conjure Elemental (Water)" row. Each Trigger shows the DEX save DC (a failure is damage, and Restrained the first time) and rolls 8d8 Cold for the first save, 4d8 Cold for a Restrained creature's repeat. Air deals Lightning, Earth Thunder; Fire at 6th: 9d8 Fire (1d8 per slot level above 5). A dismissed element menu leaves only the Concentration row.
*Covers:* `onuse` (each element, dismissed); Conjure Elemental (effect) `onadd`, `onuse` (both options, each type, dismissed, upcast).

### Conjure Fey
*Prereq:* Level 13 Wizard.
1. Cast at 6th; Hit. Take Turn → Bonus Action → "Conjure Fey: attack"; Miss.
2. Cast at 7th; Hit.

*Expected:* Concentration and a "Conjure Fey" row; the spirit's melee spell attack "Conjure Fey": a hit rolls 3d12 + mod Psychic and alerts that the target is Frightened until the start of your next turn; a miss alerts nothing. On later turns a Bonus Action teleports it and repeats the attack. At 7th, 4d12 + mod.
*Covers:* `onuse` (hit, upcast); Conjure Fey (effect) `onadd`, `bonusaction.list` (hit, miss).

### Conjure Minor Elementals
*Prereq:* Level 9 Wizard with the Quarterstaff.
1. Cast at 4th. Attack with the Quarterstaff; Hit; on the damage roll pick "Minor Elementals" → Cold.
2. Attack with Fire Bolt; Hit; pick the offer and dismiss its menu; pick it again → Acid.
3. Cast Magic Missile.
4. Cast at 5th; attack and pick the offer.

*Expected:* Concentration and a "Conjure Minor Elementals" row. Any attack's damage roll offers "Minor Elementals" (detail "target in the aura"): 2d8 of the chosen type (Acid, Cold, Fire or Lightning), once per roll; a dismissed menu changes nothing and the offer stays. Magic Missile's damage (not an attack) doesn't offer it. At 5th, 3d8.
*Covers:* `onuse`; Conjure Minor Elementals (effect) `onadd`, `roll.actions` (offer, dismissed, applied, upcast).

### Conjure Volley
*Prereq:* Level 9 Wizard.
1. Cast at 5th.

*Expected:* no component confirm; the DEX save DC, half damage on a success; 8d8 Force.
*Covers:* `onuse`.

### Conjure Woodland Beings
*Prereq:* Level 9 Wizard.
1. Cast at 4th. Trigger the row. Take Turn → Bonus Action → Disengage.
2. Cast at 5th; Trigger.

*Expected:* Concentration and a row; Trigger: the WIS save DC, half damage on a success, 5d8 Force (6d8 at 5th). You can Disengage as a Bonus Action: the list has "Disengage" (detail "Woodland Beings"), which only spends it.
*Covers:* `onuse`; Conjure Woodland Beings (effect) `onadd`, `onuse`, `bonusaction.list`.

### Contact Other Plane
*Prereq:* Level 9 Wizard.
1. Cast as a Ritual; pass the INT save (DC 15, "Failure: 6d6 Psychic, Incapacitated").
2. Cast; fail the save (type a 1); roll the damage.
3. Cast; dismiss the save.
4. Long rest.

*Expected:* the cast rolls your DC 15 INT save. A pass alerts that you can ask up to five questions, each answered in one word, and adds nothing. A failure: you take 6d6 Psychic (a roll "Psychic damage to you", taken as damage) and are Incapacitated until you finish a long rest: a "Contact Other Plane" row with Incapacitated. A dismissed save does nothing. The long rest removes the row and Incapacitated.
*Covers:* `onuse` (pass, fail, dismissed); Contact Other Plane (effect) `onadd`, `longrest.end`.

### Contagion
*Prereq:* Level 11 Wizard.
1. Cast at 5th; Saved.
2. Cast at 5th; Failed; pick CON. Long rest. Cast; Failed; dismiss the ability menu.

*Expected:* the cast asks "CON save DC (DC). Did the target fail?". Saved: nothing. Failed: 11d8 Necrotic, then the chosen ability: a "Contagion (CON)" row tracking the Poisoned target. The 7-day spell survives the long rest. After a dismissed ability menu the contagion still needs its row (a plain "Contagion"). (See the last section.)
*Covers:* `onuse` (saved, failed, dismissed); Contagion (effect) variants.

### Contingency
*Prereq:* Level 11 Wizard (Magic Missile and Shield prepared, Burning Hands not).
1. Cast at 6th; dismiss the "Contingent spell (level 5 or lower, an Action to cast)" picker.
2. Cast at 6th; pick Magic Missile; confirm the statuette; pick 2nd for Magic Missile.
3. Trigger the row → Cancel; Trigger → Trigger.
4. Long rest; cast at 6th; pick Magic Missile; dismiss its slot menu.
5. Add Effect → Contingency; Trigger it.

*Expected:* the picker lists the spells of level 5 or lower you can cast now with a casting time of an action: prepared ones, cantrips included (Magic Missile, Mage Armor, Fire Bolt…), not Shield (a Reaction) nor Burning Hands (unprepared). An empty pick cancels with no slot spent. Step 2 spends slots for both spells (a 6th and a 2nd) and adds "Contingency (Magic Missile)". Its Trigger asks "Magic Missile takes effect on you now?": Cancel keeps it; Trigger resolves Magic Missile at 2nd (four darts) with no slot, and Contingency ends. Step 4 alerts "The contingent spell wasn't paid for" (the 6th is spent, no row). The hand-added row alerts "No contingent spell is stored".
*Covers:* `cast.before` (pick, empty), `onuse` (stored, not paid); Contingency (effect) `onadd`, `onuse` (none stored, cancel, trigger).

### Control Water
*Prereq:* Level 9 Wizard.
1. Cast at 4th → Whirlpool. Trigger the row.
2. Take Turn → Action → "Control Water: effect" → Flood; Trigger the row. Again → Flood; again, dismiss.
3. Cast again; dismiss the menu.

*Expected:* Concentration and a "Control Water (Whirlpool)" row. Whirlpool's Trigger alerts the STR save DC (DC), half damage on a success, and that swimming away takes an action and a STR (Athletics) check against your DC; it rolls 2d8 Bludgeoning. Changing the effect is a Magic action (detail "Magic action"): the row turns to (Flood), and Flood deals no damage, so its Trigger rolls nothing. Flood again and a dismissal change nothing, with no alert. A dismissed cast menu adds a plain row.
*Covers:* `onuse` (pick, dismissed); Control Water (effect) `onadd`, `action.list` (change, same, dismissed), `onuse`.

### Control Weather
*Prereq:* Level 15 Wizard.
1. Cast; at "Control Weather: you must be outdoors. Cast anyway?" pick Cancel.
2. Cast; Cast. Trigger the row.

*Expected:* Cancel spends nothing. Casting adds Concentration and a "Control Weather" row, alerts "Change precipitation, temperature or wind by one stage" and rolls 1d4 "Control Weather: tens of minutes until it takes effect" (1d4 × 10 minutes); Trigger (a later change) repeats both.
*Covers:* `cast.before` (both answers), `onuse`; Control Weather (effect) `onuse`.

### Cordon of Arrows
*Prereq:* Level 5 Wizard.
1. Cast at 2nd. Trigger the row.
2. Edit: enter 1. Trigger.
3. Cast at 3rd. Long rest.

*Expected:* a "Cordon of Arrows" row showing 4 pieces. Trigger (a piece strikes a creature) alerts the DEX save DC, 2d4 Piercing on a failure, rolls 2d4 Piercing and counts the piece off (3). The spell ends when none remain: at 1, the Trigger's roll removes the row. At 3rd, 6 pieces (two more per slot level above 2). The 8-hour spell ends at the long rest.
*Covers:* `onuse`; Cordon of Arrows (effect) `onadd`, `viewdef`, `onuse` (count down, last), `onedit`, `longrest.end`.

### Counterspell
*Prereq:* Level 5 Wizard; Can't Speak added.
1. Begin Combat; React → Magic → Counterspell.

*Expected:* no Can't Speak confirm (Somatic only); an alert: the caster makes a CON save DC (DC), and on a failure the spell dissipates and its slot isn't expended. A 3rd-level slot and the reaction are spent.
*Covers:* `onuse`.

### Create or Destroy Water
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.

*Expected:* an alert: create or destroy up to 10 gallons of water, or rain or clear fog in a 30-foot Cube; at 2nd, 20 gallons or a 35-foot Cube.
*Covers:* `onuse`.

### Create Undead
*Prereq:* Level 13 Wizard.
1. Cast at 6th; at "You can cast this only at night. Is it night?" pick Cancel.
2. Cast at 6th; Cast; confirm the onyx. Take Turn → Bonus Action.
3. Cast at 7th. Long rest.

*Expected:* Cancel spends nothing. Then "Requires one 150+ GP black onyx stone for each corpse", and an alert to animate, or reassert control over, up to 3 Ghouls for 24 hours; a "Create Undead" row; commanding them is a Bonus Action ("Create Undead: command"). At 7th, up to 4 Ghouls. Control lasts 24 hours: the long rest removes the row.
*Covers:* `cast.before` (both answers), `onuse` (6th, 7th); Create Undead (effect) `bonusaction.list`, `longrest.end`.

### Creation
*Prereq:* Level 11 Wizard.
1. Cast at 5th; then at 6th. Long rest.

*Expected:* an alert: an object up to a 5-foot Cube, then 10-foot at 6th. Its duration depends on the material (24 hours down to 1 minute), so the "Spell (Creation)" rows (Special duration) stay until removed by hand; they survive the long rest.
*Covers:* `onuse`.

### Crown of Madness
*Prereq:* Level 3 Wizard.
1. Begin Combat; Take Turn; cast Crown of Madness; open the Action list; End Turn.
2. Take Turn; End Turn → Keep.
3. Take Turn → Action → "Crown of Madness: maintain"; End Turn.
4. Take Turn; End Turn → End.

*Expected:* an alert: WIS save DC (DC) or Charmed (a non-Humanoid succeeds), repeating the save at the end of its turns; Concentration and a "Crown of Madness" row. The Magic action to maintain is due only on later turns: on the casting turn the entry is dimmed and End Turn asks nothing. On later turns it's enabled (detail "Magic action"); a turn ended without it asks "Crown of Madness: you didn't take the Magic action. End the spell?": Keep keeps it, End removes Concentration and the row. After taking it, End Turn asks nothing.
*Covers:* `onuse`; Crown of Madness (effect) `state`, `turn.start`, `action.list`, `turn.end` (keep, end, maintained).

### Crusader's Mantle
*Prereq:* Level 5 Wizard with the Quarterstaff.
1. Cast. Attack with the Quarterstaff, Unarmed Strike and Fire Bolt; Hit each.

*Expected:* Concentration and a "Crusader's Mantle" row; hits with a weapon or an Unarmed Strike deal an extra 1d4 Radiant (a group in the Quarterstaff's and the Unarmed Strike's damage rolls); Fire Bolt's doesn't.
*Covers:* `onuse`; Crusader's Mantle (effect) `roll.before`.

### Cure Wounds
*Prereq:* Level 3 Wizard below max HP.
1. Cast at 1st → You. Cast at 2nd → Other.

*Expected:* a 2d8 + mod heal on you (never past max HP); at 2nd, 4d8 + mod (2d8 per slot level above 1), no HP change for Other.
*Covers:* `onuse`.

## D

### Dancing Lights
*Prereq:* Fresh Wizard.
1. Cast. Take Turn → Bonus Action → "Move Dancing Lights".

*Expected:* no slot spent; Concentration and a "Dancing Lights" row. Moving the lights is a Bonus Action: the entry alerts "Move the lights up to 60 ft; each stays within 20 ft of another and within 120 ft of you".
*Covers:* `onuse`; Dancing Lights (effect) `bonusaction.list`.

## Data-only cards

| Card | Check |
|---|---|
| Contagion (effect) | Add Effect → Contagion offers STR to CHA (the ability whose saves the Poisoned target has Disadvantage on), and the row reads "Contagion (CON)" (also reached from the spell above). |

## Where the code differs from the description

- **Animal Messenger** (flags `VSRE`, `duration: 24 hr`): the description adds 48 hours per slot level above 2, and the alert says so (72 hours at 3rd), but the generic "Spell (Animal Messenger)" row follows the card's fixed `24 hr` and goes at the next long rest even when the spell lasts 72 hours or more.
- **Animal Shapes** (the effect has no `action.list`): "On later turns, you can take a Magic action to transform the targets again" has no Action entry, and neither the cast nor the row's text mentions it.
- **Animate Dead (effect)** (`policy: many` with `longrest.end: ^RemoveSelf`): control from every cast lasts 24 hours, but only the oldest instance of the group reacts, so after several casts a long rest removes one row and the others survive another day. The stacked row ("Animate Dead x3") shows only the oldest's Undead count, and a "Reassert control" cast adds another row (Undead 4) though it renews creatures already counted rather than adding new ones. The guide's group idiom (`"Animate Dead" ^HasEffect "Animate Dead" ^RemoveEffect`) would end them together.
- **Aura of Vitality (effect)** (`bonusaction.list: { { "Aura of Vitality: heal" [ ^UseSelf ] … } }`, no `turn.start`): the description heals "at the start of each of your turns", which takes no action. Nothing is offered at the turn's start, and the Bonus Action entry spends your Bonus Action. A `turn.start` confirm (or an offer that spends nothing) would match.
- **Befuddlement** (`onuse`: `"INT save DC %d; half damage only on a success" ^Alert`): the failed save's lasting effect (the target can't cast spells or take the Magic action; it repeats the save every 30 days; Greater Restoration, Heal or Wish end it) isn't shown anywhere.
- **Bestow Curse (effect)** (`longrest.end: "lvl" ^GetState 9 < [ ^RemoveSelf ] ?`, `policy: many`): two curses of the same variant hit the one-reactor rule; worse, an older 9th-level row (kept) is the reactor, so a newer 5th–8th-level row of that variant (8 or 24 hours) is never removed at a long rest.
- **Blindness/Deafness (effect)** (`turn.end: "CON" "dc" ^GetState … ^SaveRoll 1 = …`) and **Cursed** (`turn.start: "WIS" "dc" ^GetState "Cursed" ^SaveRoll 0 = …`): when the Caster's DC row is left unset (hand-added and dismissed), dc is 0 and `^SaveRoll` returns an unjudged total. Blindness/Deafness then ends only on a total of exactly 1, and Cursed never alerts.
- **Bubbling Cauldron** (`onuse` of the effect: `0 1 ^Variant ^AddItem`): "Potions obtained from the cauldron that aren't consumed disappear when you cast this spell again", but the potions it gives you become ordinary Items that nothing marks or removes; a recast leaves them in Items.
- **Circle of Power (effect)** (`roll.before: … "Advantage" ^SetFlag 1 "pending" ^SetState`): the no-damage rule is for a save you succeed on against a half-damage effect, but every magical save sets `pending`, including failed saves, saves with no damage, and the Concentration save that follows each hit. Out of combat nothing clears it (`turn.start` only fires in Take Turn), so the next unrelated damage asks "half damage from a save you succeeded on?".
- **Contagion** (`onuse`: `{"STR" … "CHA"} : ^Menu : 0 < [ _ _ ] ?`): after a failed save and the 11d8, dismissing the ability menu adds no row, so the 7-day contagion isn't tracked at all (other cards, Antipathy/Sympathy and Control Water, add a plain row for a dismissed menu).
- **Control Water (effect)** (`onuse` always alerts the Whirlpool's save and rolls `2 8 0 "Bludgeoning" ^DamageRoll`): only the Whirlpool deals damage, but Trigger rolls the Whirlpool's save and 2d8 whatever effect the row shows (Flood, Part Water, Redirect Flow, or none).

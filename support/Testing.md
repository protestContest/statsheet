# Testing

Manual scenarios for mGBA (and real hardware where marked). Each is a short, realistic
moment of play that exercises engine code; the cards are only vehicles, so a scenario
names whichever card shows the mechanism most plainly. Engine logic is also covered by
`make test` (test/README.md), and `make emu SESSION=…` replays scripted sessions; these
scenarios are for what only playing shows.

Check a scenario off in place when every expected outcome holds. Write down anything
else odd you notice, even outside the scenario.

## Fixtures

Scenarios start from one of these.

- **Fresh Wizard.** New Game; name it; Wizard, Sage, Human, any two languages; keep
  the seeded ability scores. On the Features checklist: Wizard's skills Investigation
  and Medicine, equipment A; Spellcasting's cantrips Fire Bolt, Ray of Frost and Mage
  Hand, and a spellbook of Magic Missile, Shield, Detect Magic, Mage Armor, Burning
  Hands and Find Familiar; Sage's ability scores INT +2 and CON +1, equipment A; Magic
  Initiate (Wizard): Light, Prestidigitation and Sleep; Human's Skillful Perception,
  Versatile Lucky; Done. Then on the Spells page prepare Magic Missile, Shield, Detect
  Magic and Mage Armor.
- **Level N Wizard.** The Fresh Wizard, then System → Level Up to N, filling each
  level's rows (spells as offered). At 3 pick the subclass the scenario names.
- **Learn a spell** any scenario needs from the spellbook page: Start → Learn Spell.
  It lists every spell you don't know, at any level. Prepare it there too.
- **Give a condition or effect** from the Effects page: Start → Add Effect.

Start-menu paths are written Start → Group → Entry.

## 1. Making a character

**1.1 Creation, start to save.** *Prereq:* fresh SRAM.
1. New Game; type a name ([Start] accepts).
2. Walk the rail: Class, Background, Species, Languages, Ability Scores, Features.
3. On the Features checklist, leave the cursor where it starts, then fill every row.
4. Done on the rail; power-cycle; Continue.

*Expected:* the rail checks each step and opens the next; the Features checklist is a
tree (Wizard, Sage, Human and Spellcasting with their rows; Magic Initiate nested
under Sage, Lucky under Human once picked; cards with one row folded into it) with the cursor on the first row to do;
nothing opens a menu at grant; Continue loads the character with HP full, the starting
gear on the Items page and its Gold, and the Features page grouped under "Level 1".

**1.2 Walking away from creation.** *Prereq:* fresh SRAM.
1. New Game; pick Class and Background; [B] back to the rail; [B] → Abandon.
2. New Game again and finish creation.

*Expected:* no save after step 1; the second character has nothing of the first
(no extra proficiencies, Gold or items).

**1.3 Changing your mind.** *Prereq:* Fresh Wizard.
1. Features: [A] on the Level 1 header to reopen its checklist.
2. Wizard's skills: change Investigation/Medicine to Insight/Nature.
3. Sage's ability scores: move the +2 from INT to WIS.
4. Human's Versatile: change Lucky to Tough.
5. Close; check the stat page and Features.

*Expected:* the reopened rows show the old picks checked; afterward Investigation and
Medicine are no longer proficient, Insight and Nature are; INT is back to its seed and
WIS is +2; Lucky's row and pin are gone and Max HP is 2 higher. Nothing is doubled.

## 2. Levels

**2.1 Levels 2 and 3, with a subclass.** *Prereq:* Fresh Wizard.
1. System → Level Up → confirm. Note the Level 2 checklist, fill it, Done.
2. Level up again; on Level 3's checklist pick Abjurer as the subclass.

*Expected:* each level-up checklist opens with a Stats node (Max HP, slots and
prepared-spell count, before → after) and a "learn two spells" row; picking Abjurer
adds Arcane Ward's row to the same open checklist; HP rises by the Max HP gained; the
Features page shows Level 3, Level 2, Level 1, newest first, each with what it brought.

**2.2 A feat, a cancelled level, a lowered level.** *Prereq:* Level 3 Wizard.
1. Level up to 4. On the Feat row pick Tough; then reopen it and pick Ability Score
   Improvement instead (+2 INT).
2. Level up again; on the checklist press [B] and cancel the level-up.
3. Stat page: Edit the Level stat back to 3, then open Features.

*Expected:* Tough raises Max HP by 8, then is replaced by ASI's row nested under Feat
(Max HP back down; INT +2). Cancelling returns to level 4 exactly as saved
(Level, HP, learned spells). Lowering to 3 removes Level 4's header and everything it
brought (the feat, its INT, its spells).

## 3. Rolls

**3.1 A skill check with help.** *Prereq:* Fresh Wizard.
1. Dice Check → Check → Investigation. Tick Advantage and Disadvantage, then untick one.
2. Roll. Use Heroic Inspiration on the d20; Roll again.
3. On a later check, after rolling, use Lucky.

*Expected:* both ticked roll a single d20; each alone adds a second; Heroic
Inspiration unrolls the chosen die, unlocks the parameters, and only that die
rerolls; Heroic Inspiration is spent (a Human gets it back at a long rest). Lucky appears only after the d20 rolls and without
Advantage, adds a d20, spends a point, and disappears at 0.

**3.2 The questions a roll asks once.** *Prereq:* Fresh Wizard; Blinded and Deafened
added.
1. Check → Perception.

*Expected:* "Does the check rely on…" is asked once, before the dialog; answering
Sight brings Blinded's reminder.

**3.3 A spell attack that crits.** *Prereq:* Fresh Wizard.
1. Combat → Attack → Fire Bolt; Roll. Repeat on later turns until a d20 lands 20.
2. Hit; roll the damage.

*Expected:* the attack adds INT + PB; on a natural 20 Hit comes with Crit and the damage
roll doubles Fire Bolt's dice; otherwise one d10.

**3.4 A roll inside a roll.** *Prereq:* Level 14 Evoker (shared with 6.4; the
longest setup here), Resistance (Necrotic) added.
1. Cast Magic Missile from a 1st-level slot; Overchannel on its damage roll.
2. Cast it again; Overchannel again.

*Expected:* each Overchannel maximizes the dice. The second opens a 2d12 Necrotic roll
on top of Magic Missile's, applies it to you unhalved, and returns to Magic Missile's
roll as it was.

## 4. Damage, healing and dying

**4.1 Taking a hit.** *Prereq:* Level 5 Wizard (about 30 HP); Resistance (Fire)
added; Health → Temp HP 5; concentrating on Detect Magic.
1. Health → Take Damage 12; answer Fire.
2. Health → Take Damage 24; answer Untyped.

*Expected:* the damage type is asked (a typed Resistance is in play). Fire halves it to
6, temp HP take 5, HP drop 1, and a CON save DC 10 to keep Concentration opens. Step 2:
HP drop 24, the save is DC 12; failing ends Concentration and Detect Magic's row.

**4.2 Going down.** *Prereq:* Fresh Wizard at full HP, concentrating on Detect Magic.
1. Take Damage equal to current HP + 1.
2. On the death screen: Roll two saves; Start → Stabilize; Start → Exit.
3. Take Damage 1 (at 0 HP); answer the crit question No.
4. Exit again; Health → Heal 5.
5. Take Damage of current HP + max HP.

*Expected:* step 1 opens the death-save screen with Concentration ended. Each save is a
normal roll dialog (DC 10; a natural 1 counts two failures; a natural 20 regains 1 HP
and closes the screen). Stabilize rolls the ally's check and can show stable; Exit
leaves the screen at 0 HP. Damage at 0 asks "Was it a critical hit?" and reopens the
screen with one more failure. Healing brings HP to 5. Step 5 opens the screen dead.

**4.3 Healing and temporary HP.** *Prereq:* Fresh Wizard below max HP; a Potion of
Healing (Add Item).
1. Temp HP 8, then Temp HP 5.
2. Use the potion; answer You.
3. Long rest.

*Expected:* temp HP stay 8; the header shows HP + temp HP. The potion opens a heal roll
and heals you, never past max, and the potion row's count drops. The long rest clears
temp HP and restores HP.

## 5. Effects and conditions

**5.1 Stacking and sources.** *Prereq:* Fresh Wizard.
1. Add Exhaustion three times.
2. Add Paralyzed, then Stunned; remove Stunned; remove Paralyzed.
3. Long rest.

*Expected:* one "Exhaustion ×3" row, Speed −15, a single −6 group on d20 tests.
Incapacitated shows ×2, then ×1, then goes. The long rest removes one Exhaustion level.

**5.2 Variants and vetoes.** *Prereq:* Fresh Wizard.
1. Add Cover → Half; then Cover → Three-Quarters.
2. Add Petrified; then add Poisoned.

3. Add Cover → Three-Quarters again.

*Expected:* AC +2, then +5 (the second replaces the first; DEX saves get the same
bonus); adding the same variant again opens its row's menu instead. Adding Poisoned
while Petrified asks first; declining adds nothing.

## 6. Casting

**6.1 Choosing how to cast.** *Prereq:* Level 5 Wizard.
1. Spells: Magic Missile → Cast. Pick level 3.
2. Sleep → Cast.
3. Detect Magic → Cast → Ritual.
4. Burning Hands (unprepared) → Cast from a slot.

*Expected:* the method menu lists each slot level you have (spent ones dimmed); level 3
shoots five darts and spends a 3rd-level slot. Sleep also offers Magic Initiate's free
cast, which spends no slot and is then gone until a long rest. The ritual spends no
slot. Burning Hands confirms "isn't prepared!" first.

**6.2 Gates.** *Prereq:* Fresh Wizard.
1. Add Can't Speak; cast Magic Missile. Decline.
2. Add Can't Cast too; cast Fire Bolt. Decline.
3. Remove both; learn Identify (a 100+ GP pearl); cast it.

*Expected:* each confirm, declined, cancels with nothing spent. With both effects only
the Can't Cast confirm appears. Identify confirms its costly component.

**6.3 Concentration.** *Prereq:* Level 3 Wizard; Bless learned and prepared.
1. Cast Bless, answering that you're a target.
2. Cast Detect Magic; confirm the break.
3. Remove the Concentration row by hand from the Effects page.

*Expected:* Bless shows "Concentration (Bless)" and a Bless row. Detect Magic's confirm
names Bless; after it, Bless's rows are gone. Removing Concentration by hand takes
Detect Magic's row with it.

**6.4 Spells that last, and spells kept for later.** *Prereq:* Level 14 Evoker (as in
3.4); Cloudkill, Contingency and Alarm learned and prepared.
1. Cast Alarm (no Concentration). Short rest; then long rest.
2. Cast Cloudkill at 6th; Trigger its row.
3. Cast Contingency, storing Magic Missile; Trigger its row.

*Expected:* Alarm leaves a "Spell (Alarm)" row that survives the short rest and goes at
the long rest. Cloudkill's later Trigger rolls 6d8 (the cast's level, kept). Contingency
asks for the contingent spell, confirms its costly statuette and spends both slots up
front; the Trigger asks "takes effect on you now?", casts Magic Missile with no slot,
and the row goes.

**6.5 Reactions to damage.** *Prereq:* Fresh Wizard with Hellish Rebuke learned and
prepared.
1. Out of combat, Take Damage 1.
2. Combat → Begin Combat; Take Damage 1; Cast.
3. Take Damage 1 again.

*Expected:* out of combat nothing is offered. In combat the app asks "Hellish Rebuke
the creature that damaged you?"; Cast shows the DEX save DC, rolls 2d10 Fire and spends
the reaction and a slot. With the reaction used, the third hit offers nothing.

## 7. Spellbook

**7.1 Managing the book.** *Prereq:* Fresh Wizard.
1. Learn Spell → 1st → Feather Fall.
2. Prepare it (four are already prepared: swap one out).
3. [B] on the spellbook page; [B] again.
4. Forget Feather Fall.

*Expected:* the new spell appears; a full prepared list offers a swap; [B] toggles the
"Prepared Spells" view and back; Forget confirms and removes it.

## 8. Pools and rests

**8.1 A short rest.** *Prereq:* Level 3 Wizard, below max HP, a 1st-level slot spent.
1. Health → Short Rest. Spend a Hit Die; use Arcane Recovery; Done.

*Expected:* the checklist offers Spend Hit Dice (a heal roll of HD + CON) and Arcane
Recovery's slot dialog within its budget; the slot comes back; short-rest pools refill;
long-rest ones don't.

**8.2 A long rest, and backing out.** *Prereq:* Level 3 Wizard with spent slots, a
spent Arcane Recovery, temp HP.
1. Long Rest; on its checklist press [B].
2. Long Rest again; Done.

*Expected:* backing out restores nothing. Done restores HP, Hit Dice and slots, clears
temp HP, refills long pools, and saves.

## 9. Equipment

**9.1 Weapons from data.** *Prereq:* Fresh Wizard; Add Item a Quarterstaff (+1) and a
Light Crossbow.
1. Combat → Attack; look over the list; attack with each kind once.

*Expected:* the plain and +1 Quarterstaffs each with a two-handed (versatile) entry,
the Daggers once (the pair shares an entry) plus a thrown entry, the Light Crossbow,
Unarmed Strike, Grapple and Shove. The +1 adds to hit and damage; the crossbow and
thrown Dagger use DEX; Grapple and Shove show their save DC.

**9.2 Armor and AC.** *Prereq:* Fresh Wizard (no armor training).
1. Add and equip Leather Armor; then a Shield; then try a second Shield.
2. Unequip both; cast Mage Armor on yourself; equip the Leather Armor again.
3. With the Leather Armor on, cast Magic Missile; roll a DEX save.

*Expected:* AC goes 10+DEX → 11+DEX → +2; the second shield is refused. Untrained:
an Untrained Armor effect appears while worn and goes when it's off, the cast confirms
"armor you aren't trained with", and the DEX save has Disadvantage. Mage Armor gives
13+DEX and ends when the armor goes on.

**9.3 Heavy armor.** *Prereq:* Fresh Wizard; add Plate Armor.
1. Equip it; check Speed; roll a Stealth check.

*Expected:* AC 18 with no DEX; Speed −10 (STR under 15); Stealth has Disadvantage.

**9.4 Magic items.** *Prereq:* Fresh Wizard.
1. Add Item → Amulet of Health.
2. Attune it without equipping; then equip it; then unequip it.
3. Add and attune three more attunable items.

*Expected:* adding offers to pay its 4000 GP price (you can't afford it) or take it
free. CON becomes 19 only while attuned and equipped. The fourth attunement is
refused.

**9.5 Gear and tools.** *Prereq:* Fresh Wizard.
1. Open the Backpack; Put item in; Take out.
2. Use Calligrapher's Supplies.

*Expected:* the Scholar's Pack arrived as a Backpack holding its contents (Book, Ink, 10
Parchment…); moving works. The tools' Use lists "Write forgery-proof flourishes (DC
15)" and rolls a DEX check plus PB (the Sage is proficient).

## 10. Combat

**10.1 A turn.** *Prereq:* Fresh Wizard.
1. Combat → Begin Combat (roll Initiative).
2. On the Combat page: Start Turn. Move over Action; Dodge from its list. [L] to
   Features and [R] back.
3. Bonus Action → Magic (needs a Bonus Action spell: learn Misty Step).
4. Cast Fire Bolt from the Spellbook; Cancel. End Turn; React → Shield; React again.
5. Cast Fire Bolt from the Spellbook; Yes.
6. Add Cover; End Combat.

*Expected:* Begin Combat lands on the Combat page (Start Turn, Defend, React, End
Combat), and the Combat menu swaps Begin Combat for End Combat. Each row's list shows
beside the rail as the cursor reaches it. The rail keeps its marks across pages. Dodge adds Dodging and checks Action. Misty Step checks Bonus
Action. Fire Bolt asks (the Action is spent), with Perform anyway. Shield raises AC by 5 and spends the reaction; the second React asks. Between
turns Fire Bolt asks "Start turn?"; Yes starts it and casts nothing. The new
turn clears the reaction and Bonus Action, and Dodging and Shield end. End Combat runs
`combat.end` offers (Cover asks to go), then lands on the Effects page.

**10.2 Extra actions.** *Prereq:* Level 5 Wizard; Haste learned.
1. In combat, cast Haste on yourself; Start Turn.

*Expected:* an "Action (Haste)" row offering only the hasted actions; it goes when Haste
ends.

## 11. Pages and the Start menu

**11.1 Features page.** *Prereq:* Level 4 Diviner.
1. Scroll the Features page; open Portent's detail → [Left] to Unpin, [A] (OK is selected first); open another
   feature's detail → Pin.
2. [A] on the Level 3 header.

*Expected:* the pinned features first, with no header (Heroic Inspiration, Lucky, Portent by default),
then levels newest first, a line above each level's header; within a level, usable or widget rows, then passive, then class,
background and species. A pinned feature shows in both places; pins survive a save.
The header reopens that level's checklist with its choices.

**11.2 Stats page proficiencies.** *Prereq:* Fresh Wizard (Acolyte, picked languages).
1. On the Stats page, set a skill's tier to E; set it back.
2. Scroll to the bottom: Weapons, Armor, Weapon masteries, Tools, Languages.
3. Languages' Add... → a language; Tools' Add... → Other... → type a name.
4. Uncheck the language just added. Save and reload.

*Expected:* E adds twice the Proficiency Bonus to the skill. Each section lists the
rows held (Simple Weapons; the background's tool with its tier; Common and the two
picked languages), then Add..., which offers only names not held. The typed tool
appears as a row. Unchecking the added language removes it; the typed tool survives
the reload by name.

**11.3 Menus and idle.** *Prereq:* Fresh Wizard.
1. Start on each page.
2. Leave the app untouched for two minutes on a page; then with a card detail open.

*Expected:* Dice Check, Combat, Health, System, then the page's extra (Add Feature,
Add Effect, Add Item, Learn Spell). The page idles to a blank screen; any button
returns to it without acting. Over an open detail it doesn't sleep. (Waking needs real
hardware: mGBA stops in sleep.)

## 12. Saves

**12.1 The full round trip.** *Prereq:* Level 5 Diviner, mid-combat (a turn started),
with Exhaustion ×2, concentrating on Bless with its row, a part-spent Lucky, Magic
Weapon cast at 3rd on the Quarterstaff (+2), a filled Backpack, a pinned feature.
1. System → Save; power-cycle; Continue.

*Expected:* everything matches (rows, counts, pools, Portent's dice, the +2 weapon, the
pin); no alerts or doubled stats on load.

**12.2 Several characters.** *Prereq:* two saves.
1. Load each; change something; Save; load the other.
2. Delete one from the Continue list.

*Expected:* nothing bleeds between characters; the remaining save loads.

## 13. Real hardware

- **Scanning** (the reader bring-up is `../hardware/DESIGN.md` §10): Scan Card → preview
  → Add for each kind (a spell learned, an item added, a feature granted,
  an effect added); a rescanned card dedups; companions are defined but not assigned.
- **Without a reader:** Scan Card says "No reader connected".
- **Idle sleep:** wakes on any button; the GBA SP backlight turns off while asleep.
- **Saves** on real SRAM: 12.1.

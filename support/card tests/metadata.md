# Card tests: metadata

Manual scenarios for the card **metadata**: every non-code key in "card authoring.md"
Part II that changes what the app does. Card code (`onadd`, hooks, `onuse` bodies) is
covered per card elsewhere; here a card is only a vehicle for a key, chosen because it
shows the key plainly.

*Expected* says what the docs say the key does ("card authoring.md" Part II, "card
format.md", "model.md"), and, where the vehicle card's own rules matter, what its
description says; never what the engine happens to do. Where the engine differs, the
expected outcome stays as documented and the difference is listed at the end.

Fixtures are Testing.md's: **Fresh Wizard** (STR 8, DEX 12, CON 14, INT 17, WIS 14,
CHA 10; PB +2; 13 GP; Simple weapons, no armor training; Lucky from Human's
Versatile), **Level N Wizard** ("Level 3 Diviner" names the subclass picked at 3),
**Learn a spell** (Start → Learn Spell lists every spell you don't know, any class),
**Give an effect** (Start → Add Effect), and Add Item / Add Feature from the Items and
Features pages. Ability scores are changed for a scenario from the Stat page's editor.
Check a scenario off in place when every expected outcome holds.

## Keys shared by every kind

### `category` (features)
*Card:* Wizard (`Class`), Sage (`Background`), Human (`Species`), Lucky (`Origin
Feats`), Heroic Inspiration (`Other`), Portent (`Wizard`).
*Prereq:* fresh SRAM.
1. New Game; open Class, then Background, then Species on the rail.
2. Finish creation as for the Fresh Wizard.
3. Features page: look at Level 1's rows; [Select] on Lucky, Sage, Heroic Inspiration.
4. Start → Add Feature; open each category.

*Expected:* the creation pickers are driven by `category` (§C.1): Class lists only
Wizard, Background the 16 backgrounds, Species the 10 species. On the Features page
Wizard, Sage and Human are the last rows of Level 1 (origin cards come after the rest,
model.md "The Features page"). Each detail header shows the card's category: "Origin
Feats", "Background", "Other". Add Feature groups the feature cards by category
(Species, Background, Origin Feats, General Feats, Epic Boons, the class's own
"Wizard"); each list holds only cards of that category. Background lists the 15 you
don't have; Origin Feats offers Magic Initiate again (`policy: many`) but not Lucky
(held, unique); feats whose `prereq` fails are dimmed (§C.2: "pickers dim feats that
fail"), so every Epic Boon is.

### `category` (items)
*Card:* Backpack (`Containers`), Antitoxin (`Consumable`), Amulet of Health (`Magical`),
Calligrapher's Supplies (`Tools`).
*Prereq:* Fresh Wizard.
1. Items page: Start → Add Item; open each category; [B] out.
2. [Select] on Amulet of Health in the Magical list.

*Expected:* the seven item categories of §C.1 (Weapons, Armor, Adventuring Gear,
Tools, Consumable, Containers, Magical); each list holds exactly the item cards with
that `category` (Backpack under Containers, Antitoxin under Consumable, Calligrapher's
Supplies under Tools). The detail header shows "Magical".

### `category` (effects)
*Card:* Poisoned (`Conditions`), Cover (`Combat`), Darkvision (`Senses`), Resistance
(`Other`); Heroism's effect (`Spell Effects`), Manacled (`Item Effects`), both
companions.
*Prereq:* Fresh Wizard.
1. Effects page: Start → Add Effect; open each category.
2. Spell Effects → Heroism. Then Item Effects → Manacled.
3. [Select] on the Poisoned entry in Conditions.

*Expected:* the effect categories of §C.1: Conditions, Combat, Senses, Spell Effects,
Feature Effects, Item Effects, Other, each listing its cards. Concentration and Spell
never appear (installed by the engine, §J). Heroism and Manacled are hand-added cards
(§J: "you add it by hand"; §K.1: Bane or Heroism from an ally): Heroism's setup row
asks the caster's modifier as it's added (§K.1); Manacled asks Unchained or Chained
(§J). The detail header shows "Conditions" (§C.1: category shows in the detail
header).

### `policy` (effects)
*Card:* Resistance (`many`), Cover (`unique`).
*Prereq:* Fresh Wizard.
1. Add Effect → Other → Resistance → Fire, twice; then Resistance → Cold.
2. Health → Take Damage 10; answer Fire.
3. Add Cover → Half; then Cover → Three-Quarters; then Cover → Three-Quarters again.

*Expected:* one row "Resistance (Fire)" with a count of 2 and a separate "Resistance
(Cold)" row (§D.2: a group is name + variant, stacked into one row). The damage is
halved once, rounding down: 5 (only the oldest of a group reacts, and Resistance
applies once). Cover: AC +2, then +5 with the Half row gone (a unique add replaces
any variant, §J); the same variant again opens that row's menu and adds nothing (§J).

### `policy` (items)
*Card:* Potion of Healing (`many`), Dagger (default `unique`), Ammunition (`many`,
variants).
*Prereq:* Fresh Wizard.
1. Add Item → Magical → Potion of Healing (Free), twice.
2. Look at the Daggers from the starting gear.
3. Add Ammunition → Arrows twice, then Ammunition → Bolts.
4. Put the potion stack in the Backpack; add one more Potion of Healing.
5. Use the loose potion; then Use a potion from the stack in the Backpack.

*Expected:* the potions are one row with a count of 2; the two Daggers are two rows;
Arrows stack to one row (count 2) and Bolts are a separate row (§D.2: a stack is one
name and variant). The potion added after the move is a new loose row: a `many` item
stacks per container (model.md "Instances"). Each Use heals 2d4 + 2 (the potion's
description) and takes one unit (§C.2, `onuse` consumed: a stack loses one, a single
item is removed): the loose row goes, the stack drops to 1.

### `policy` (features)
*Card:* Magic Initiate (`many`, held from Sage), Lucky (`unique`, held from Human).
*Prereq:* Level 3 Wizard.
1. Level up to 4; open the Feat row's picker.
2. Pick Magic Initiate; fill its rows (Cleric list).
3. Start → Add Feature → Origin Feats.

*Expected:* in the picker Lucky is dimmed (held, not repeatable) and Magic Initiate is
enabled although held (§H.6 `^ChooseFeat`; Magic Initiate's description: "You can take
this feat more than once"). Picking it adds a second "Magic Initiate" instance under
"Feat (Level 4)" (§D.2 `many`: every add is a new instance); the first, with its Wizard
spells, is untouched. Add Feature offers Magic Initiate again and not Lucky.

### `variants`
*Card:* Quarterstaff (items), Darkvision (effects).
*Prereq:* Fresh Wizard.
1. Add Item → Weapons → Quarterstaff; look at the menu; pick "+1" (Free).
2. Add Effect → Senses → Darkvision; look at the menu; pick "120 ft".
3. Add Item → Quarterstaff and Add Effect → Darkvision again; [B] at the variant menu.

*Expected:* the item menu lists the plain item first, then the variants
("Quarterstaff", "+1", "+2", "+3", §E.6); the row reads "Quarterstaff (+1)". The effect
menu asks which variant ("60 ft", "120 ft", "150 ft", §J); the row reads "Darkvision
(120 ft)". Backing out of either variant menu adds nothing.

### `state`: plain slots (number, list)
*Card:* Mirror Image's effect (`dups: 3`), Wizard (`skills: {}`).
*Prereq:* Level 3 Wizard; Mirror Image learned and prepared.
1. Cast Mirror Image. Look at its row on the Effects page.
2. Row menu → Edit; set 1.
3. Features: [A] on Level 1; reopen Wizard's Skill Proficiencies.
4. Cast Mirror Image again.

*Expected:* the new instance starts from the declared initial value: three duplicates
(the spell's description: "three illusory duplicates"), shown as three full pips.
After Edit, one. The skills row reopens with the two picks checked (§D.1: picks live in
a plain list slot; model.md: the dialogs pre-check `current`). The recast replaces the
effect (`unique`) with a new instance at its card's initial value: three again.

### `state`: pool, `long` reset, live max
*Card:* Lucky (`luck: pool [PB] long`).
*Prereq:* Level 4 Wizard; Lucky unspent.
1. Features → Lucky → Edit: note the Luck pool.
2. Use Lucky once on a check (Testing 3.1); Short Rest (Done).
3. Level up to 5; Edit Lucky.
4. Long Rest; Edit Lucky.

*Expected:* Luck 2 of 2 (PB), shown as pips on its row (§H.14: pools get a charges
widget). After the use, 1 of 2; the short rest doesn't refill it (the description:
"regain … when you finish a Long Rest"). At level 5 the max follows PB live, 3, but the
remaining stays 1 (§D.1: the extra comes back at the next refill or by Edit). The long
rest refills it to 3 of 3. Edit sets the remaining count (model.md "State type: pool").

### `state`: pool, `short` reset
*Card:* Orc (`rush: pool [PB] short`).
*Prereq:* New Game: Wizard, Sage, Orc.
1. Combat → Begin Combat; Take Turn → Bonus Action → Adrenaline Rush, twice; look at the
   entry. End Combat.
2. Short Rest (Done); look at the entry again (Begin Combat, Take Turn).
3. Use it once; End Combat; Long Rest; look again.

*Expected:* the pool starts full, 2 of 2 (§D.1: a new instance's pools fill): the entry
reads "2 left", and two uses leave 0, the entry dimmed. The description: "you regain all
expended uses when you finish a Short or Long Rest": the short rest refills it ("2
left"), and the long rest refills a `short` pool too (§D.1): "2 left".

### `state`: pool, `long` reset with a random `regain`
*Card:* Wand of Magic Missiles (`charges: pool [7] long [6 ^Rand 1 +]`).
*Prereq:* Fresh Wizard.
1. Add Item → Magical → Wand of Magic Missiles (Free); Equip it.
2. Use it, expending 3 charges; Use again for 3 (1 left).
3. Short Rest; then Long Rest. Repeat steps 2–3 a few times.

*Expected:* the Items row shows 7 pips (a pool's widget, §H.14). Each Use casts Magic
Missile at the level of the charges spent (1 charge level 1, +1 level per extra charge,
3 at most: the description), spending no slot. The short rest regains nothing; each long
rest ("daily at dawn", model.md: on a long rest) regains 1d6 + 1, capped at 7: from 1
left, between 3 and 7, varying between runs (not always full).

### `state`: pool, `turn` reset
*Card:* Savage Attacker (`turn: pool [1] turn`).
*Prereq:* Fresh Wizard; Add Feature → Origin Feats → Savage Attacker.
1. Out of combat: attack with the Quarterstaff, hit, use Savage Attacker on the damage
   roll; Edit Savage Attacker.
2. Combat → Begin Combat; Take Turn → Action → Attack → Quarterstaff; on the damage
   roll use Savage Attacker; Edit it.
3. Attack again this turn (Combat → Attack); look at the damage roll's offers.
4. End Turn; Take Turn; Edit. Spend it again; Combat → End Combat; Edit.
5. Spend it again (Begin Combat, Take Turn, attack); Short Rest and Long Rest; Edit.

*Expected:* the description: once per turn, roll the weapon's damage dice twice and use
either roll. In combat the pool spends: 0 of 1, and the next damage roll that turn
offers it dimmed. A `turn` pool refills when your turn starts and when combat ends
(§D.1): 1 of 1 after the new turn and after End Combat. Rests don't refill it (it isn't
a `short` or `long` pool): still 0 of 1 until a turn starts or combat ends. Out of
combat nothing refills the pool (§K.2: there the player corrects it by Edit); this card
spends it only in combat, so step 1 leaves 1 of 1.

### `state`: pool, `never` reset
*Card:* Healer's Kit (`uses: pool [10] never`).
*Prereq:* Fresh Wizard; Add Item → Adventuring Gear → Healer's Kit (Free).
1. Use it three times.
2. Short Rest; Long Rest.
3. Edit → set 10.

*Expected:* 10 pips, then 7 (the description: ten uses, one per stabilization). No rest
refills a `never` pool: still 7. Edit shows the pool's remaining count and sets it.

### `state`: a pool's max reads state `onadd` set
*Card:* Bubbling Cauldron's effect (`mod: 1`, `potions: pool ["mod" ^GetState] never`).
*Prereq:* Level 11 Wizard; Bubbling Cauldron learned and prepared; note SpellMod.
1. Cast it; pick Potion of Healing. Look at its Effects row.

*Expected:* the row shows pips equal to your spellcasting modifier (the description's
number of potions), all full, not the slot's initial 1: a new instance's pools fill
after its `onadd` (§D.1, model.md execution rule 8).

### `viewdef` (presence)
*Card:* Heroic Inspiration (viewdef `^Check`), Portent (two `^Value`s), Lucky and
Arcane Recovery (pools, no viewdef), Ritual Adept (neither).
*Prereq:* Level 3 Diviner.
1. Features page: look at each row's right side; Use Heroic Inspiration on a roll.
2. Look at the order of the rows under Level 1.

*Expected:* Heroic Inspiration shows a checkbox that checks when spent; Portent shows
its two numbers; Lucky and Arcane Recovery show pips from their pools (§H.14: "Pools get
a charges widget automatically"); Ritual Adept shows just its name. Within Level 1,
rows with something to do or see (an `onuse` or a widget, pips included) come first,
then passive ones (Ritual Adept), then the origin cards (model.md "The Features
page").

### Code keys by presence (`onuse`, `onedit`, `setup`, pools)
*Card:* Mirror Image's effect (onedit, no onuse), Cloudkill's effect (onuse),
Comprehend Languages (no onuse), Backpack (no onuse, no tool), Arcane Recovery (a pool
only), Lucky (onuse and a pool).
*Prereq:* Level 9 Wizard; Mirror Image and Cloudkill learned and prepared.
1. Cast Mirror Image and Cloudkill; open each row's menu on the Effects page.
2. Learn Comprehend Languages; cast it.
3. Items: [A] on the Backpack. Features: [A] on Arcane Recovery, then on Lucky.

*Expected:* (§C.2) `onuse` gives a Use entry, labelled Trigger on an effect's row;
`onedit` gives Edit, where pools and setup rows also appear. Mirror Image's menu has
Edit and Remove, no Trigger; Cloudkill's has Trigger. Comprehend Languages casts and
pays a slot with no code of its own ("a spell with no `onuse` still casts and pays").
The Backpack's menu has no Use. Arcane Recovery offers only its Edit (the uses pool),
no Use; Lucky offers both Use and Edit.

### Hook scopes (`equipped`, `attuned`, `prepared`)
*Card:* Costume (`roll.actions, equipped`), Cloak of Elvenkind (`roll.before,
attuned`, wearable), Ray of Sickness (`attack.list, prepared`).
*Prereq:* Fresh Wizard; Costume and Cloak of Elvenkind added (Free); Ray of Sickness
learned, not prepared.
1. Check → Deception with the Costume carried; then Equip it and check again.
2. Attune the Cloak without equipping it; Check → Stealth. Equip it; Check → Stealth.
   Unequip it.
3. Combat → Attack: look for Ray of Sickness. Prepare it; look again.

*Expected:* (§G.1) the Costume offer appears only while it's worn (its description:
"while wearing a Costume"). The Cloak's Advantage on Stealth applies only while it's
attuned and equipped (a wearable's attuned window), and stops when unequipped. Ray of
Sickness is absent from the attack list until prepared, then listed; Fire Bolt and Ray
of Frost are always listed (cantrips always count as prepared).

## Spells

### `level`
*Card:* Fire Bolt (0), Magic Missile (1), Misty Step (2).
*Prereq:* Level 5 Wizard (slots 4/3/2); Misty Step learned.
1. Spells: Fire Bolt → Cast. Magic Missile → Cast. Misty Step → Cast.
2. Spend every level 2 slot; Magic Missile → Cast again.
3. Start → Learn Spell: look at the order. Open Fire Bolt's actions.

*Expected:* a cantrip spends no slot. Magic Missile offers its own level and every
higher level you have slots of (1, 2 and 3: upcasting, model.md "The cast pipeline");
Misty Step's start at 2. A level with no slot left can't be picked. Spells list in
(level, name) order, cantrips first (card format.md: listing pages show the ROM's
(level, name) order). Fire Bolt needs no Prepare: cantrips always count as prepared
(§G.1).

### `school`
*Card:* Shield (Abjuration), Magic Missile (Evocation), Arcane Ward (reads it).
*Prereq:* Level 3 Abjurer.
1. [Select] Shield and Fire Bolt in the spellbook.
2. Cast Magic Missile from a slot. Then cast Shield from a slot.

*Expected:* the details show each spell's level and school (Level 1 Abjuration; an
Evocation cantrip). Arcane Ward's description: "When you cast an Abjuration spell with a
spell slot, you can … create a magical ward": Magic Missile offers no ward; Shield
offers to create it.

### `time`
*Card:* Magic Missile (Action), Misty Step (Bonus Action), Shield (Reaction), Identify
(`1 min`), Mage Armor (Action).
*Prereq:* Level 3 Wizard; Misty Step and Identify learned, both prepared.
1. Combat → Begin Combat; Take Turn → Action → Magic; [B]. Bonus Action → Magic; [B].
   Combat → React; [B].
2. Take Turn → Action → Magic → Magic Missile (Level 1). Then from the Spells page
   cast Mage Armor (Level 1) on yourself.
3. From the Spells page cast Identify as a Ritual.
4. End Combat; cast Mage Armor again from the spellbook.

*Expected:* `time` puts each spell in its turn list (§C.3): Action → Magic lists the
prepared Action spells (not Shield, Misty Step or Identify); Bonus Action → Magic lists
Misty Step; React lists Shield (and Opportunity Attack). Mage Armor cast from the
spellbook in combat spends its casting time, the Action, already used: it asks, with
Perform anyway (§G.8). It is also the turn's second slot: the cast gate reminds of the
one-slot-per-turn rule (model.md "The cast pipeline", Gate). Identify, a 1-minute
casting time, is in no turn list and marks none of Action, Bonus Action or reaction.
Out of combat nothing is marked and nothing warns.

### `range`, `duration` (display)
*Card:* Fire Bolt (120 ft), Shield (Self, 1 round), Mage Armor (Touch, 8 hr),
Clairvoyance (1 mile, time 10 min), Sending (Unlimited), Mirage Arcane (Sight), Misty
Step (Bonus Action), Detect Magic.
*Prereq:* Fresh Wizard; the spells learned.
1. Look at the spellbook's columns; [Select] each.

*Expected:* the docs fix the values, not their layout: each spell shows its own `time`,
`range` and `duration` (§C.3), abbreviated where a column is narrow but never cut off or
overlapping a neighbor (check "Bonus Action" and "Unlimited"). Detect Magic: Action,
Self, 10 min; Clairvoyance: 10 min, 1 mile, 10 min.

### `flags`: V and S
*Card:* Magic Missile (VS), Minor Illusion (S only).
*Prereq:* Fresh Wizard; Minor Illusion learned.
1. Add Effect → Other → Can't Speak.
2. Cast Magic Missile; Cancel. Cast Minor Illusion.

*Expected:* (§J) with Can't Speak, a Verbal spell confirms first ("Can't speak…"), and
can be cast anyway; Cancel spends nothing. Minor Illusion (no V) casts with no confirm.
The details show the components (VS; S).

### `flags`: C
*Card:* Detect Magic (VSCR), Bless (VSC).
*Prereq:* Level 3 Wizard; Bless learned and prepared.
1. Cast Detect Magic; then Bless.

*Expected:* both read as concentration spells. Casting Detect Magic adds
"Concentration (Detect Magic)" with the spell's own row beside it (model.md
"Concentration and its spell's effects"). Bless confirms that it breaks concentration
on Detect Magic, then "Requires a Holy Symbol worth 5+ GP" (its material is priced,
§C.3), and, cast, its Concentration replaces Detect Magic's, which goes with everything
Detect Magic added (Testing 6.3 has the rest).

### `flags`: R
*Card:* Detect Magic (prepared ritual), Identify (known, unprepared ritual), Magic
Missile (no R).
*Prereq:* Level 3 Wizard; Identify learned, not prepared.
1. Detect Magic → Cast. Magic Missile → Cast. Identify → Cast.

*Expected:* a prepared ritual spell gets a built-in Ritual method that spends no slot
(model.md "Other spell flows"); Magic Missile has none. Identify, unprepared, gets no
built-in Ritual; Ritual Adept adds its own ritual offer (its description: "You needn't
have the spell prepared"), and Identify's slot levels confirm that it isn't prepared
(the built-in unprepared gate).

### `flags`: E and the `duration`-based Spell row expiry
*Card:* Grease (1 min), Speak with Animals (10 min), Comprehend Languages (1 hr),
Darkvision (8 hr), Magic Aura (24 hr), Arcane Lock (Until dispelled); Magic Missile (no
E).
*Prereq:* Level 5 Wizard; those six learned and prepared (swap others out).
1. Cast each (the two rituals as rituals; Darkvision on yourself). Cast Magic Missile.
2. Combat → Begin Combat; End Combat; answer Keep.
3. Short Rest.
4. Long Rest.
5. Cast Darkvision again on yourself; remove its "Spell (Darkvision)" row by hand.

*Expected:* each E spell adds the generic "Spell (Name)" row (§C.3); Darkvision on
yourself also adds "Darkvision (150 ft)"; Magic Missile adds no row. The row ends by its
spell's `duration` (model.md, §K.2): End Combat offers to remove Grease (1 minute; Keep
keeps it); the short rest removes Speak with Animals and Comprehend Languages only; the
long rest removes Darkvision (and its 150 ft row) and Magic Aura; Grease and Arcane
Lock stay (removed by hand). Removing the Spell row by hand removes the Darkvision
effect it owns (§K.1: the effects take the row as their Source).

### `material` (costly components and `M`)
*Card:* Identify (`a pearl worth 100+ GP`), Arcane Lock (`gold dust worth 25+ GP…`),
Mage Armor (`a piece of cured leather`), Spell Scroll.
*Prereq:* Level 3 Wizard; Identify and Arcane Lock learned and prepared.
1. Cast Mage Armor. Cast Identify from a slot; Don't Cast. Cast it; Cast. Cast Arcane
   Lock.
2. Add Item → Magical → Spell Scroll → Level 1 (Free); on its "Scroll's spell" row
   pick Identify. Use it.
3. [Select] Mage Armor.

*Expected:* (§C.3) only a component priced in GP confirms: Mage Armor casts with no
component confirm; Identify confirms "Requires a pearl worth 100+ GP" and Don't Cast
spends nothing; Arcane Lock confirms its gold dust. The scroll casts Identify with no
"Requires" confirm (the scroll's description: "cast its spell without Material
components"; §F.3 `NoMaterial`). Mage Armor's material, not priced, shows on the card:
its detail shows "a piece of cured leather".

### `classes`
*Card:* Cure Wounds (Bard Cleric Druid Paladin Ranger), Magic Missile (Wizard), Spell
Scroll, Spellcasting Spells (filters on it).
*Prereq:* Fresh Wizard.
1. Level up to 2; open the "learn two spells" row; look for Cure Wounds; finish.
2. Start → Learn Spell → look for Cure Wounds.
3. Add two Spell Scrolls (Level 1): one Cure Wounds, one Magic Missile. Use each.

*Expected:* the level-up row offers only Wizard spells (Spellcasting's "two Wizard
spells"): no Cure Wounds. Learn Spell lists it (any class). The scroll's description:
"If the spell is on your spell list, you can read the scroll … Otherwise, the scroll is
unintelligible": the Cure Wounds scroll first asks "Not on your spell list: read
anyway?", before anything is cast; the Magic Missile scroll casts.

## Features

### `class`, `subclass`, `level` (single)
*Card:* Portent (Wizard, Diviner, 3), Arcane Ward (Wizard, Abjurer, 3), Scholar
(Wizard, 2), Memorize Spell (Wizard, 5).
*Prereq:* Fresh Wizard.
1. Level up to 2, then 3 picking Diviner; then to 5.
2. Stat page: set Level to 4.

*Expected:* the grant sweep grants by membership and level (model.md "Granting"):
Scholar arrives at 2; Portent and Divination Savant at 3 (no Arcane Ward or other
subclasses' features); Memorize Spell at 5; each under its level's header. Setting
Level 4 revokes Level 5 and Memorize Spell with it (model.md "Levels as instances");
Portent stays.

### `subclass` (changing the pick)
*Card:* Wizard Subclass, Portent, Divination Savant, Arcane Ward.
*Prereq:* Level 3 Diviner.
1. Features: [A] on Level 3; reopen Wizard Subclass; pick Abjurer.

*Expected:* "Wizard Subclass (Abjurer)"; Arcane Ward and Abjuration Savant arrive, and
Portent, Divination Savant and the Divination spells it added go (model.md: "re-picking
replaces the subtree in place").

### `level` (a list)
*Card:* Feat (`level: 4 8 12 16`, `policy: many`), Divination Savant (`3 5 7 … 17`).
*Prereq:* Level 3 Diviner.
1. Level up to 4 (Feat: Ability Score Improvement), then to 5 and 8 (Feat: Alert).
2. Stat page: set Level to 6.
3. On a Fresh Wizard: Start → Add Feature → Wizard; read the order.

*Expected:* one instance per listed level, its variant the level (§C.4): "Feat (Level
4)", "Feat (Level 8)", "Divination Savant (Level 3)", "(Level 5)", "(Level 7)", each
under its level with its own row and pick. Lowering to 6 removes Level 7 and 8 with
"Feat (Level 8)", Alert, and "Divination Savant (Level 7)"; "Feat (Level 4)" and its
INT stay. Add Feature lists the cards in the ROM's order, by the primary's (level,
name), a list level by its first element (card format.md "ROM packing"): Spellcasting's
companions (packed with Spellcasting, level 1), then Scholar (2), the level-3 cards
(Abjuration Savant, Arcane Ward, Divination Savant, … Wizard Subclass), then Feat (4).

### `level` with no `class` (every character's)
*Card:* Heroic Inspiration (`level: 1`, `category: Other`, no class).
*Prereq:* fresh SRAM.
1. Create any character; open the Features page.

*Expected:* Heroic Inspiration is granted at Level 1 whatever the class, background and
species (§C.4: a feature with `level` and no membership belongs to every character).

### `pinned`
*Card:* Heroic Inspiration, Lucky, Portent (`pinned: 1`); Arcane Recovery (none).
*Prereq:* Level 3 Diviner.
1. Features page: look at Pinned. Unpin Lucky ([Select] → [Start]); pin Arcane Recovery.
2. System → Save; power-cycle; Continue.

*Expected:* Pinned lists Heroic Inspiration, Lucky and Portent by default, each also
under its level; Arcane Recovery isn't pinned. Pinned is a per-instance flag, saved
(model.md "The Features page"): the changed pins survive the reload.

### `abilities`
*Card:* Wizard (`abilities: {8 12 13 15 14 10}`).
*Prereq:* fresh SRAM.
1. New Game; open Ability Scores before picking a class; [B].
2. Pick Wizard; open Ability Scores.

*Expected:* with no class there's no seed. After picking Wizard the standard array is
seeded from the class card (§C.4): STR 8, DEX 12, CON 13, INT 15, WIS 14, CHA 10.

### `prereq`
*Card:* Keen Mind (Level 4+, INT 13+), Heavily Armored (Level 4+, Medium armor
training), Athlete (Level 4+, STR or DEX 13+), Boon of Fate (Level 19+).
*Prereq:* Level 3 Wizard.
1. Level up to 4; open the Feat row's picker; read each.
2. Back out; Stat page: set DEX 14; reopen the Feat picker.
3. Start → Add Feature → General Feats, then Epic Boons.

*Expected:* (§C.2, §H.6) pickers dim feats that fail: Keen Mind is enabled; Heavily
Armored, Athlete (STR 8, DEX 12) and every Epic Boon are dimmed and can't be picked;
[Select] still reads them. With DEX 14 Athlete is enabled. Add Feature dims the same
feats.

## Items

### `flags`: `wearable`
*Card:* Leather Armor.
*Prereq:* Fresh Wizard; Leather Armor added (Free).
1. Check AC; open its menu; Equip; check AC and the Effects page; Unequip.

*Expected:* the menu has Equip (then Unequip). A wearable works only while equipped
(§C.5): AC 11 while carried, 12 (11 + DEX) while equipped, 11 again after. While worn,
the Untrained Armor effect is on the Effects page (§E.7: no Light armor training).

### `flags`: `holdable`
*Card:* Arcane Focus (holdable), Wand of Magic Missiles (holdable, checks `^Equipped`).
*Prereq:* Fresh Wizard; both added (Free).
1. Open each menu. Use the wand unequipped; Cancel. Equip it; Use it.

*Expected:* both can be equipped (held) and neither attuned. The wand works "while
holding it" (its description): unequipped, its Use asks whether you're holding it
before anything is spent; equipped, it goes straight to the charges question.

### `flags`: `attunable`
*Card:* Cloak of Protection, Ring of Protection, Bracers of Defense, Amulet of Health
(all wearable attunable).
*Prereq:* Fresh Wizard; the four added (Free).
1. Attune the Cloak; check AC and saves. Equip it; check again.
2. Attune the Ring and the Amulet; open the Bracers' menu.
3. Unattune the Amulet; Short Rest.
4. Drop the attuned Cloak.

*Expected:* a wearable attunable item works while attuned and equipped (§G.1, model.md
"Equipment"): attuned but unequipped, the Cloak does nothing; equipped, AC +1 and saves
+1 (its description). With three attuned the Bracers can't be attuned (max 3). The
short rest checklist has an Attune step (model.md "Resting"). Dropping the Cloak closes
its windows first: the bonuses go with it.

### `flags`: `container`
*Card:* Backpack, Chest.
*Prereq:* Fresh Wizard (a Backpack with the Scholar's Pack contents).
1. Backpack menu: Put item in → a Dagger; on the Dagger, Take out.
2. Add Item → Containers → Chest (Free), twice. Put the Backpack in a Chest; then try
   to put that Chest in the Backpack.
3. Drop the Chest holding the Backpack.

*Expected:* only containers offer Put item in, and a contained entry offers Take out
(§C.5). The Chest takes the Backpack; putting the Chest inside its own contents is
refused. Dropping the Chest removes its contents too (removal cascades by Source, and
an item's Source is its container: model.md "Instances", "The save"). The two Chests are
two rows (a `container` is never `many`).

### `time` (items)
*Card:* Potion of Healing (`Bonus Action`), Healer's Kit (none: Action).
*Prereq:* Fresh Wizard; two Potions of Healing and a Healer's Kit added (Free).
1. Combat → Begin Combat; Take Turn → Bonus Action → Magic; [B]. Action → Magic; [B].
2. From the Items page use a potion, then the other.

*Expected:* `time` picks which turn list shows the item's Use (§C.5): the Bonus Action
list holds the Potion of Healing; the Action list holds the Healer's Kit (Magic is for
"a magic item"; the kit, by its description "a Utilize action", belongs under Utilize:
model.md "Taking a turn"), not the potion. Using the potion from the Items page spends
the Bonus Action (model.md: "a potion is a Bonus Action"); the second asks, with Perform
anyway. Out of combat nothing is marked.

### `price`
*Card:* Arcane Focus (`price: 10 20 10 5 10` per variant), Scholar's Pack (40),
Quarterstaff (1; +N from rarity), Leather Armor, Plate Armor, Goodberry (no price).
*Prereq:* Fresh Wizard (13 GP).
1. Add Arcane Focus → Rod; Pay.
2. Add Arcane Focus → Orb; Pay.
3. Add Arcane Focus (plain); Free.
4. Add Quarterstaff → +1; Leather Armor → +1; Plate Armor → +3; Free each.
5. Add Goodberry. Add Scholar's Pack; Pay.

*Expected:* (§C.5, §E.6) "Pay 10 Gold?" for the Rod: Gold 13 → 3. "Pay 20 Gold?" for the
Orb: an alert that you're short, Gold unchanged. A plain Arcane Focus costs the first
listed price: 10. Quarterstaff (+1) asks 400 (uncommon), Leather Armor (+1) 4000 (armor
one rarity step up: rare), Plate Armor (+3) 200000 (legendary). Goodberry asks nothing.
The Scholar's Pack asks 40. Starting gear added by a card's code never asks (only the
Add Item menu asks).

### `contains`
*Card:* Scholar's Pack, Diplomat's Pack.
*Prereq:* Fresh Wizard.
1. Add Item → Adventuring Gear → Diplomat's Pack (Free). Open the new Chest.
2. Add Scholar's Pack (Free).

*Expected:* a pack is replaced by its items, the rest going into the first container it
lists (§C.5): no "Diplomat's Pack" row; a Chest holding Fine Clothes, Ink, Ink Pen x5,
Lamp, two Map or Scroll Cases (each its own row: containers never stack), Oil x4, Paper
x5, Parchment x5, Perfume, Tinderbox (the pack's description). The Scholar's Pack gives
a second Backpack holding Book, Ink, Ink Pen, Lamp, Oil x10, Parchment x10, Tinderbox.

### `weapon:` (category, finesse, thrown, ranged, versatile, flat, heavy, +N)
*Card:* Dagger, Handaxe, Spear, Dart, Blowgun, Greataxe, Longbow.
*Prereq:* Fresh Wizard (STR 8, DEX 12, Simple weapons only); add one each (Free).
1. Combat → Attack; read every entry's detail.
2. Attack with the Greataxe and the Longbow.
3. Put a Dagger in the Backpack; Attack again.

*Expected:* (§E.6, model.md "Attacks") to hit is ability modifier + PB when proficient
+ magic bonus; damage the dice + ability modifier. Dagger (finesse: the better, DEX) +3,
1d4+1, plus "Dagger (thrown)" the same (one entry for both Daggers: same-label offers
collapse). Handaxe (STR) +1, 1d6-1, and "Handaxe (thrown)" also on STR (thrown melee
weapons use STR). Spear: "Spear" 1d6-1, a two-handed entry 1d8-1, a thrown entry. Dart
(`ranged … thrown`): one ranged entry, +3, 1d4+1, no melee entry. Blowgun: +1 (martial:
no PB), 2 Piercing (a flat 1 plus DEX). Greataxe: -1 to hit, 1d12-1, with Disadvantage
(heavy, STR under 13); Longbow +1, 1d8+1, Disadvantage too (heavy, DEX under 13). A
Dagger inside the Backpack is still carried: listed.

### `armor:` (light, medium, heavy, shield, str, stealth, +N)
*Card:* Leather Armor (light 11), Hide Armor (medium 12), Ring Mail (heavy 14 stealth),
Chain Mail (heavy 16 str 13 stealth), Padded Armor (light 11 stealth), Shield.
*Prereq:* Fresh Wizard (DEX 12, no armor training); each added (Free).
1. Equip Leather: AC. On the Effects page remove Untrained Armor by hand; Check →
   Stealth.
2. Unequip Leather; equip Hide: AC. Stat page: DEX 18; AC with Hide, then with Leather.
   DEX back to 12.
3. One at a time (unequip the last first): Ring Mail: AC, Speed, and Stealth after
   removing Untrained Armor. Chain Mail: AC, Speed; unequip it: Speed. Padded: Stealth
   after removing Untrained Armor.
4. With Leather on, Equip a Shield; add Shield (+2) and try to equip it too; then swap
   the two.

*Expected:* (§E.7) every piece, Shield included, brings Untrained Armor while worn (no
training): Disadvantage on STR and DEX D20 Tests, which is why the Stealth checks are
made after removing it. Leather 12 (11 + DEX), Stealth normal. Hide 13 (DEX capped at
+2); at DEX 18 Hide 14 while Leather gives 15. Ring Mail 14 with no DEX, Speed 30,
Stealth with Disadvantage; Chain Mail 16, Speed 20 (STR 8 under 13), back to 30 when
removed. Padded gives Stealth Disadvantage though light. The Shield adds 2 (AC 14); a
second shield is refused (§E.6: one shield at a time); Shield (+2) adds 4 (AC 16). A
shield leaves `ArmorType` alone.

### `tool:`
*Card:* Calligrapher's Supplies (one entry, DEX), Gaming Set (variants, two entries,
WIS).
*Prereq:* Fresh Wizard (Sage: Calligrapher's Supplies proficiency); Gaming Set → Dice
added (Free).
1. Use Calligrapher's Supplies.
2. Use the Gaming Set (Dice).
3. Combat → Begin Combat; Take Turn → Action → Utilize.

*Expected:* (§E.8) owning a tool is enough: neither needs equipping. Calligrapher's
Supplies rolls its one entry: a DEX check, DC 15, +1 DEX +2 PB (Sage's proficiency).
The Gaming Set offers its two Utilize entries, "Discern whether someone is cheating"
(DC 10) and "Win the game" (DC 20); the check is WIS +2 with no PB (no `DiceProf`), and
its Skill is "Dice". In combat, Utilize is an ability check (model.md "Taking a turn":
"Search, Study, Influence, Utilize: the matching ability check").

## Keys not exercised

Re-checked against res/ and src/ on 2026-10-07.

- **`variant`** (F, E, I): no ROM card declares it. Add Item, Add Effect, the detail
  titles and the scan path read it (`CardVariant`), so it can only be seen by scanning
  or sideloading a card that carries one. Add Feature and the grant sweep don't (below).
- **`variants` on features** (Elf, Dragonborn, Gnome, Goliath, Tiefling, Resilient,
  Elemental Adept, Magic Initiate): the Species picker and Add Feature grant variant 0;
  each card's own `setup` row picks the variant with `^SetVariant`, as model.md
  "Choices and variants" describes.
- **`contains` on a feature** (a class or background's starting gear, read at
  creation's Done), **`contains` on a container** (its starting contents), and
  **`"Gold" n`** in a manifest: no ROM card uses them (the Wizard and backgrounds give
  gear from `setup` and Gold with `^SetStat`).
- **`state` plain string slot** (`form: "Bear"`): no ROM card declares one.
- **A `regain` quote on a `short` pool**: no ROM card has one (the Wand's random
  `regain` is on a `long` pool).
- **Spell row expiry for `1 round` and `2 hr`**: the generic Spell card handles them,
  but no `E` spell has those durations (the ROM's `E` durations: 1 min, 10 min, 1 hr,
  8 hr, 24 hr, 10 days, Until dispelled, Special). `6 rounds` (Tsunami) is
  Concentration, not E.
- **`weapon:` category `improvised`**: no ROM item uses it. `light`, `two-handed`,
  `reach`, `loading`, `ammunition` have no engine effect (prose; readable only through
  `^ItemInfo`).
- **`flags: attunable` without `wearable`/`holdable`** (the attuned window open while
  merely attuned): every attunable ROM item is wearable.
- **`time: Reaction` on an item**: no ROM item uses it (React lists such items).
- **`class` as a negative match**: there is one class card, so "not your class" can't
  be shown.
- **`onequip` / `onunequip`**: supported (item.c) but no ROM card uses them.
- **`M` flag**: set by the packer from `material` (pack_cards.c:803; `M` in `flags` is
  rejected), readable as `"flags" ^SpellInfo` bit 32; no card reads it. The spell
  detail's header shows V S C R; the material text leads the description.

## Where the engine differs from the docs

- **Effect details show no category.** card authoring.md §C.1 (line 190): `category`
  is "grouping in pickers and the detail header", for every kind. src/views/
  card_detail.c:328–354 (`RunEffectDefDetail`, `RunEffectDefDetailButton`,
  `RunEffectDetail`) pass no header, so an effect's detail never shows "Conditions",
  "Senses"… (the comment at line 326 calls this deliberate). Seen in `category`
  (effects).
- **No one-slot-per-turn reminder.** model.md "The cast pipeline" (line 748) lists among
  the built-in gate checks "spending a second slot this turn (the 2024
  one-slot-per-turn rule, from the turn state)". src/cast.c:156 `Gate` has no such check
  and src/combat.c keeps no per-turn slot count, so a second slot cast in one turn
  passes silently. Seen in `time`.
- **The Action list's Magic and Utilize.** model.md "Taking a turn" (lines 495, 500):
  Magic casts an Action spell "or use[s] a magic item"; Utilize is "the matching ability
  check". src/views/combat_menu.c:83 `MagicPick` lists every Action-time item with an
  `onuse`, magic or not (the Healer's Kit, whose description calls it a Utilize action),
  and combat_menu.c:146 only marks Utilize used: no check, and a tool (a `tool:` Use
  with no `onuse`) is on no turn list. Seen in `time` (items) and `tool:`.
- **Add Feature and the grant sweep ignore `variant`.** card authoring.md §C.1 (line
  193): "the instance takes it when this card itself is assigned". src/views/
  feature_page.c:429 grants the picked card with variant 0, and so do the sweep's
  single-level grants (src/feature.c:356, `RunGrantSweep`); only Add Item, Add Effect
  and a scan read it. Latent: no ROM card declares `variant`.
- **A second suit of armor is refused.** src/item.c:656–659 refuses equipping armor
  while `ArmorType` > 0 ("You're already wearing armor"). The docs state only the
  shield rule (§E.6 line 431, model.md "Equipment": "Shields: one at a time"); the armor
  rule is the engine's own, undocumented.

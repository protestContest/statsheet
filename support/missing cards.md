# Missing Cards

XPHB content with no card in `res/` yet, by type. Feats checked against
the 5etools XPHB data; equipment checked against the 2024 Player's
Handbook equipment tables (2026-07-20). When a card here gets built,
delete its line. Magic items (from the 2024 DMG) are out of scope —
only equipment printed in the 2024 PHB is tracked here.

## Feats

8 of 77 XPHB feats exist (Alert, Lucky, Magic Initiate, Tough,
Elemental Adept, Fey Touched, Resilient, War Caster).

### Origin (6 of 10 missing)

Each of these is referenced by background cards, which currently carry
an alert-stub setup row ("has no card yet; track it at the table").
Building the card should also upgrade the stub to a real source-tagged
grant.

- Crafter (Artisan)
- Healer (Hermit)
- Musician (Entertainer)
- Savage Attacker (Soldier)
- Skilled (Charlatan, Noble, Scribe)
- Tavern Brawler (Sailor)

### General (39 of 43 missing)

- Ability Score Improvement (also the L4/8/12/16 class feature — see below)
- Actor
- Athlete
- Charger
- Chef
- Crossbow Expert
- Crusher
- Defensive Duelist
- Dual Wielder
- Durable
- Grappler
- Great Weapon Master
- Heavily Armored
- Heavy Armor Master
- Inspiring Leader
- Keen Mind
- Lightly Armored
- Mage Slayer
- Martial Weapon Training
- Medium Armor Master
- Moderately Armored
- Mounted Combatant
- Observant
- Piercer
- Poisoner
- Polearm Master
- Ritual Caster
- Sentinel
- Shadow-Touched
- Sharpshooter
- Shield Master
- Skill Expert
- Skulker
- Slasher
- Speedy
- Spell Sniper
- Telekinetic
- Telepathic
- Weapon Master

Partial: Resilient exists only as the hard-coded "Resilient:
Constitution"; the real feat chooses the ability.

### Fighting Style (all 12 missing)

No wizard path reaches these; only relevant for scanned cards or a
future multiclass.

- Archery
- Blessed Warrior
- Blind Fighting
- Defense
- Druidic Warrior
- Dueling
- Great Weapon Fighting
- Interception
- Protection
- Thrown Weapon Fighting
- Two-Weapon Fighting
- Unarmed Fighting

### Epic Boon (all 12 missing)

Reachable at level 19, where the ASI can be swapped for a boon.

- Boon of Combat Prowess
- Boon of Dimensional Travel
- Boon of Energy Resistance
- Boon of Fate
- Boon of Fortitude
- Boon of Irresistible Offense
- Boon of Recovery
- Boon of Skill
- Boon of Speed
- Boon of Spell Recall
- Boon of Truesight
- Boon of the Night Spirit

## Weapons

The full 2024 PHB weapons table (36 weapons). Weapon cards live in
`res/Items/` (tagged `=I`, with a `listattacks` row). 3 of 36 exist
(Dagger, Quarterstaff, Light Crossbow). The 2024 Wizard has Simple
Weapons proficiency, so the simple weapons below are PC-usable; the
martial weapons are only relevant for scanned cards or a future
multiclass (as with Fighting Style feats).

### Simple Melee (8 of 10 missing)

- Club
- Greatclub
- Handaxe
- Javelin
- Light Hammer
- Mace
- Sickle
- Spear

### Simple Ranged (3 of 4 missing)

- Dart
- Shortbow
- Sling

### Martial Melee (all 18 missing)

- Battleaxe
- Flail
- Glaive
- Greataxe
- Greatsword
- Halberd
- Lance
- Longsword
- Maul
- Morningstar
- Pike
- Rapier
- Scimitar
- Shortsword
- Trident
- War Pick
- Warhammer
- Whip

### Martial Ranged (all 4 missing)

- Blowgun
- Hand Crossbow
- Heavy Crossbow
- Longbow

## Armor

The full 2024 PHB armor table (13 entries; roster unchanged from 2014).
Armor cards live in `res/Items/` (tagged `=I`). 2 of 13 exist (Leather
Armor, Shield). The Wizard has no armor proficiency, so these matter
only for scanned cards, Mage Armor comparisons, or a future multiclass
— low priority. Stealth Disadvantage and the Strength requirement
(−10 ft speed in 2024) are the main trackable mechanics.

### Light (2 of 3 missing)

- Padded Armor
- Studded Leather Armor

### Medium (all 5 missing)

- Hide Armor
- Chain Shirt
- Scale Mail
- Breastplate
- Half Plate Armor

### Heavy (all 4 missing)

- Ring Mail
- Chain Mail
- Splint Armor
- Plate Armor

## Tools

The full 2024 PHB tool list (37). None exist yet. Tools are mostly
inventory/proficiency markers with no sheet mechanics beyond a
proficiency grant, so this is low priority overall — but they are what
backgrounds and the Artisan/Musician origin feats hand out, so the few
that are actually granted are the ones worth building first.

### Artisan's Tools (all 17 missing)

- Alchemist's Supplies
- Brewer's Supplies
- Calligrapher's Supplies
- Carpenter's Tools
- Cartographer's Tools
- Cobbler's Tools
- Cook's Utensils
- Glassblower's Tools
- Jeweler's Tools
- Leatherworker's Tools
- Mason's Tools
- Painter's Supplies
- Potter's Tools
- Smith's Tools
- Tinker's Tools
- Weaver's Tools
- Woodcarver's Tools

### Gaming Sets (all 4 missing)

- Dice
- Dragonchess Set
- Playing Cards
- Three-Dragon Ante Set

### Musical Instruments (all 10 missing)

- Bagpipes
- Drum
- Dulcimer
- Flute
- Horn
- Lute
- Lyre
- Pan Flute
- Shawm
- Viol

### Other Tools (all 6 missing)

- Disguise Kit
- Forgery Kit
- Herbalism Kit
- Navigator's Tools
- Poisoner's Kit
- Thieves' Tools

## Adventuring Gear

The 2024 PHB Adventuring Gear table, minus the consumables (tracked
under Other items below). 74 rows; 1 exists (Arcane Focus). Most are
pure inventory with no sheet mechanics — low priority — but a few carry
trackable rules (Healer's Kit uses, Component Pouch as a focus,
Caltrops / Ball Bearings / Net / Hunting Trap effects, the light
sources). Items with listed variants are noted in parentheses.
Equipment Packs are bundle rows (contents drawn from other gear) —
lowest priority.

Note: Spellbook is NOT a row in the 2024 PHB gear table (dropped in the
revision), so it is not listed here despite `res/Items/spellbook.txt`
existing.

- Ammunition (Arrows / Bolts / Bullets / Needles)
- Backpack
- Ball Bearings
- Barrel
- Basket
- Bedroll
- Bell
- Blanket
- Block and Tackle
- Book
- Bottle, Glass
- Bucket
- Burglar's Pack
- Caltrops
- Candle
- Case, Crossbow Bolt
- Case, Map or Scroll
- Chain
- Chest
- Climber's Kit
- Clothes, Fine
- Clothes, Traveler's
- Component Pouch
- Costume
- Crowbar
- Diplomat's Pack
- Druidic Focus (Sprig of Mistletoe / Wooden Staff / Yew Wand)
- Dungeoneer's Pack
- Entertainer's Pack
- Explorer's Pack
- Flask
- Grappling Hook
- Healer's Kit
- Holy Symbol (Amulet / Emblem / Reliquary)
- Hunting Trap
- Ink
- Ink Pen
- Jug
- Ladder
- Lamp
- Lantern, Bullseye
- Lantern, Hooded
- Lock
- Magnifying Glass
- Manacles
- Map
- Mirror
- Net
- Oil
- Paper
- Parchment
- Perfume
- Pole
- Pot, Iron
- Pouch
- Priest's Pack
- Quiver
- Ram, Portable
- Rations
- Robe
- Rope
- Sack
- Scholar's Pack
- Shovel
- Signal Whistle
- Spikes, Iron
- Spyglass
- String
- Tent
- Tinderbox
- Torch
- Vial
- Waterskin

## Other items

Consumables printed in the 2024 PHB, pulled out of the gear table above
because they have countable uses or thrown-item mechanics. 8 PHB rows;
2 exist (Alchemist's Fire, Potion of Healing).

- Acid
- Antitoxin
- Holy Water
- Poison, Basic
- Spell Scroll (Cantrip)
- Spell Scroll (Level 1)

Notes:

- Potion of Healing is the ONLY healing potion in the 2024 PHB. Greater,
  Superior, and Supreme Healing are 2024 DMG magic items — out of scope
  per the skip-magic-items decision (a `potion-of-greater-healing.txt`
  card exists regardless).
- Spell Scroll (Cantrip / Level 1) are PHB gear rows but straddle
  magic-item territory; the wizard scribing interaction (cast once OR
  copy into the spellbook) is future mechanics worth owning. A
  hard-coded `spell-scroll-fireball.txt` exists today.
  - Build ONE generic Spell Scroll, not a card per spell (sanctioned by
    design.md "No item versions" — the spell is state, not a version).
    The contained spell is data: a `state` slot holds the spell (a name
    hash, set at scan/setup time; an unset slot is a blank scroll), and
    `onuse` reads the slot instead of a literal —
    `"scrollspell" ^State 0 ^ExpendCast` in place of today's hard-coded
    `"Fireball" 0 ^ExpendCast`. This is the same "hold a chosen spell in
    a slot" pattern the feats use (Magic Initiate / Fey Touched via
    `^ChooseSpells`; learned spells via `^LearnPicks`). Save DC / attack
    bonus can derive from the stored spell's level rather than be
    authored per tier. Open questions: how the spell is set (a value on
    the physical tag vs. a setup pick), and confirming `^ExpendCast`
    accepts the spell hash off the stack the same as a literal.

## Combat effects

Effect cards for PHB combat mechanics not tied to a spell — siblings to
the existing `dodging.txt` / `fire-resistance.txt` — plus one universal
attack option. None exist yet. (Kept principled: the rest of the action
economy — Dash, Disengage, Help, Ready, Search, Study, Influence,
Utilize — stays prose, as do movement/positioning and Surprise; Dodge
is the lone action with a card because it creates a rollable DEX-save
state.)

### Cover (2 missing)

Clean AC / DEX-save deltas, modeled like `dodging.txt` — bump on add,
reverse on remove, plus a DEX-save preroll. Total Cover stays prose
("can't be targeted" has no delta to track).

- Half Cover (+2 AC, +2 to DEX saves)
- Three-Quarters Cover (+5 AC, +5 to DEX saves)

### Resistance — generic (1 card)

`fire-resistance.txt` is hard-coded to `"Fire" ^Resist`; the other ~12
damage types recur constantly (Potion of Resistance, Absorb Elements,
monster traits). Build ONE generic Resistance effect with the damage
type in a state slot — `predamage: "restype" ^State ^Resist` — the same
state-as-parameter trick as the generic Spell Scroll. Retire the
hard-coded fire card once it lands. Vulnerability and Immunity can
follow the same shape if wanted.

### Unarmed Strike (feature, or built-in)

Every PC can make one (1 + STR bludgeoning, or the Grapple / Shove
options); nothing represents it today. A universally-granted feature
offering the attack via `listattacks` (like a weapon's offer) plus
Grapple / Shove. Open call: a scannable card vs. a built-in sheet attack
— it's universal, so built-in may fit better.

### Senses (optional family)

`darkvision.txt` exists; Blindsight, Truesight, Tremorsense are its
siblings. Only worth cards if you want shared senses referenced by name
(the `^AddDependent "Darkvision"` pattern The Third Eye uses); otherwise
they stay inline in whatever grants them.

## Wizard class features

- Ability Score Improvement (levels 4, 8, 12, 16) — nothing fires at
  these levels today; the level-up flow has no ASI/feat offer at all
- Epic Boon (level 19)

## Wizard subclass features

- Projected Ward (Abjurer 6)
- Spell Breaker (Abjurer 10)
- Greater Portent (Diviner 14)
- Potent Cantrip (Evoker 3)
- Overchannel (Evoker 14)
- Phantasmal Creatures (Illusionist 6)
- Illusory Reality (Illusionist 14)

## Complete types

- Spells: 391/391 XPHB spells present. 140 of them have deferred
  statlang — an alert-only onuse. Find them: `grep -l "statlang
  deferred" res/Spells/*.txt`
- Species: 10/10
- Backgrounds: 16/16
- Conditions: all XPHB conditions have E cards

## Related gaps (not cards)

- The Add Feature menu lists every ungranted F card unfiltered; 69 new
  feat cards would need a `feat: 1`-style marker filter (the
  species/background marker pattern) to stay usable
- Containers (Chest, the equipment Packs, a component pouch as a holder,
  Bag of Holding) need the container mechanic designed in design.md
  ("Inventory" → Containers): a `container` flag, a `contains:` seed
  manifest, a per-entry `containedIn` back-reference, and the `^AddItem`
  / `^PutItemIn` traps. None of that exists in code yet.

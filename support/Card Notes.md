# Card Notes

Feedback on authored cards

The dice roll dialog should allow inspecting the dice groups and advantage/disadvantage options to see what contributed to it. Should be relatively easy to record the "source" in the relevant traps.

Some conditions/effects add other effects. We should probably track the source of each effect so we can automatically remove them. E.g. someone may be Incapacitated by being petrified and from a spell - the "Incapacitated" effect should show up once, and inspect should show what sources added it. When the spell effect ends, the player is still incapacitated until all sources are removed. Effects with sources are called "dependent" effects, and are removed when their source ends or causes them to end.

We should keep track of the player's ability to speak, which we can check when casting spells with a verbal component, reminding the player when cast.

Lots of spell choice stuff needs the ability to filter spells by various attributes.

Lots of things change how some stats (esp AC) are calculated in complex ways, like setting the minimum to 19. Maybe we need some hooks that can filter any stat's computed value? That would be nice, to make the "adj" field player-only.

Might want to make it easier for hooks to filter by roll type - also need a way to get additional roll information, like what kind of saving throw, what kind of damage, etc.

Blinded
- should show reminder on ability checks

Deafened
- shoudl show reminder on ability checks

Dodging
- should check for Incapacitated, speed = 0
- should filter by DEX saving throws (may need code update)

Exhaustion
- should keep track of ranks of exhaustion
- should adjust D20 rolls -2 per rank
- long rest should reduce ranks/remove effect

Grappled
- should set speed to 0

Incapacitated
- should end concentration when added

Paralyzed
- should add Incapacitated
- should show reminder on STR and DEX saving throws

Petrified
- should add Incapacitated
- should show reminder on STR and DEX saving throws
- should add resistance to all damage
- should add poison immunity

Restrained
- should set speed to 0
- should filter by DEX saving throws/attck rolls

Stunned
- should add Incapacitated
- should remind on STR/DEX saving throws

Unconscious
- should add incapacitated and prone
- remidner on STR/DEX saving throws

Abjuration Savant
- levelup: choose spell dialog

Alert
- levelup: adjust initiative
- show swap reminder on initiative rolls

Divination Savant
- onadd: choose 2 L1 divination spells

Elemental Adept
- levelup: choose damage type
- reminder on damage from spells with that type (maybe too complex to support?)
- add roll modifier for damage rolls of type with result of 1 (may need to add damage type info to damage rolls)

Evocation Savant
- onadd: choose 2 L1 evocation spells

Expert Divination
- recover slot dialog on casting relevant spells

Fey Touched
- onadd: choose spells. add misty step spell.
- preparedspells: include misty step
- use private slot when casting either spell

Illusion Savant
- onadd: choose spells

Improved Illusions
- onadd: add Minor Illusion, or choose cantrip.

Magic Initiate
- make generic, with spell list the version
- onadd: learn spells
- use private slot when casting those spells

Resilient
- make generic, with ability as the version
- figure out how to set ability proficiency stat

Ritual Adept
- offer any ritual spells as "prepared"

Scholar
- onadd: choose the skill

Sculpt Spells
- show reminder when casting relevant spells

Signature Spells
- onadd: choose spells
- offer chosen spells as prepared
- consume slot when casting those spells at L3

Spell Mastery
- onadd: choose spells
- longrest: offer to change spells

Spellcasting
- description doesn't seem canonical
- this should handle lots of things

Tough
- onadd: adjust HP max (probably need to store level at grant)
- levleup: increase HP max

War Caster
- filter by concentration saves. proabably needs code adjustment to discern.

Alchemist's Fire
- should do a full ranged attack flow

Amulet of Health
- guard on CON > 19
- needs to check both worn and attuned

Bracers of Defense
- need to check both worn and attuned
- how to check for wearing armor/holding shield?

Cloak of Elvenkind
- should filter offer on Stealth check rolls

Headband of Intellect
- similar to amulet of health

Headband of Intellect
- record that player is wearing armor

Shield +1
- is this a separate item, or can any item be enchanted? do we need another flag for that?

Spell Scroll of Fireball
- should make spell scrolls generic, with a version

Wand of Magic Missiles
- should make wands generic, with a version



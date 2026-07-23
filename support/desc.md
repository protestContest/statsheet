# StatSheet

## Stats

A "stat" is one of a defined set of global variables. For example, "HP" and "SpellSaveDC" are stats. Each stat defines how it's calculated—this can be a constant, or it can be a simple expression based on other stats. The stat calculations must form a DAG (no circular definitions). Each stat also has a manual adjustment that is added to its calculated value to form its actual value.

The app keeps track of a player's stats, and the player can manually adjust the stats at any time. When any stat is adjusted, all stats that were calculated with its value are recalculated and updated automatically. Stats can be adjusted in other ways, for example if a spell grants a bonus to a player's AC.

## Cards

The player has a collection of cards. There are four types of cards: features, effects, items, and spells. They all work mostly the same, but differ in some ways. Each card has a description which can be viewed at any time by pressing [Select]. This allows the player to see the actual handbook text, to reference and to resolve any aspect not trackable by the app.

Cards interact with different subsystems through "lifecycle expressions" and "hooks". A lifecycle expression is some event that happens directly to a card—for example, when a feature is added, its "onadd" expression is called; when an item is used, its "onuse" expression is called. A hook is an event that calls an expression for all cards that have an expression for it. The "listattacks" hook allows any card to return a type of attack, so the player can choose one when attacking.

### Features

A feature is a persistent modification to the player. A feature can interact with any system it chooses to. For example, the "Heroic Inspiration" offers the player to reroll a die after seeing a dice roll result. If used, it marks itself as "used" and won't offer again, until the player takes a long rest.

### Effects

An effect is like a feature, but its existence is transient. Conditions like "Poisoned" are effects—"Poisoned" automatically applies disadvantage to attack rolls and ability checks. Many spells grant an effect that is essentially the spell text itself. For example, the "Light" spell adds the "Spell (Light)" effect. Many effects, especially spell effects, don't modify the app tracking at all, and are simply listed on the Effects page to help keep track of a player's state. Many effects note their duration on the Effects page, so a player can easily determine what effects are still valid and which they can remove as the game progresses.

The "Concentration" effect is a special effect that tracks a spell the player is concentrating on. It also automatically prompts the user for a saving throw when taking damage.

### Items

An item is anything a player might carry in their inventory, including weapons, armor, potions, tools, and adventuring gear. Some items are consumable and disappear when used. Weapons will offer attacks when the player chooses to attack.

### Spells

Spells can interact in especially diverse ways. Some can be used as attacks; some ask for a saving throw and deal damage; some add effects to the player; some are simply references for the player to resolve at the table. Casting a spell can consume a spell slot (or another slot offered by a feature).

## Rolling Dice

Rolling dice is a core mechanic.

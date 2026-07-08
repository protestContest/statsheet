# Design

StatSheet is a GBA app intended to replace a player's D&D character sheet. It keeps track of all of a player's stats, and allows easily performing common actions and responding to events.

A session consists of many elements of play, not all of which affect a player's stats. StatSheet is only intended to track stats, so much of a session is irrelevant. However, stats can change when an *event* occurs, whether that's something the DM says occurs or it's an action the player takes. The app allows the player to take relevant actions or to record relevant events that may affect the player's stats.

While the app has the ability to perform common actions and record common events, sometimes something will happen that could affect a player's stats in an arbitrary way. The app supports adjusting stats arbitrarily, and dependant stats recalculate automatically.

In general, the app responds to a player's actions or game events. The player can choose to perform these actions:

- Make an attack
- Cast a spell
- Activate a feature
- Short/long rest
- Change prepared spells

The player can also respond to these events:

- Take damage or heal
- Add or remove a condition
- Make a skill/ability check
- Make a saving throw or death save
- Roll initiative

A player can also arbitrarily adjust any stat or make any arbitrary dice roll.

## Stats

Stats are the core of the app. Any numeric value is stored as a stat. Stats have a "calc expression" from which they are calculated - this can be a constant, or an expression that depends on other stat values. Each stat also has an "adjustment" that can be arbitrarily changed. The stat's value is the calculated value plus the adjustment. When a stat is adjusted, it is recalculated, and any dependent stat is recursively recalculated. A stat's value can be referenced in many places. All stats are listed on the stats page, where they can be manually adjusted by the player at any time.

## Effects

An effect is any ongoing state, such as a condition or an active spell. Effects are listed on the effects page, where they can be canceled at any time. Effects can install custom behavior to happen in response to predetermined events, called "hooks". For example, the "concentration" effect may add behavior to the "player took damage" hook to roll a CON save and potentially cancel itself.

Many spells add an effect equivalent to the spell; those aren't listed here.

### Concentration

A spell requiring concentration can add this effect. If concentration is already active, the old spell's effect is dropped and replaced by the new one. On the "take damage" hook, a CON save is rolled and the current spell's effect dropped on failure.

## Features

Features are permanant capabilities a player has. A feature may control one or more stats, may draw itself as a widget on the features page, and may be activated by the player.

### Spells

Each spell level has an equivalent feature, for example, "Level 1 Spells". Each of these will show the total spell slots, with some number used. Activating this feature will show a "Cast spell" dialog, allowing the player to choose a prepared spell of that level or lower to cast.

These features add a "long rest" hook that clears the used spell count. It also reminds the player to replace any prepared spells.

### Heroic Inspiration

This controls a toggle stat, which can be cleared under certain conditions. It adds a "post-roll" hook, allowing the player to reroll an ability check, attack roll, or saving throw, expending the toggle.

### Arcane Recovery

This adds a "short rest" hook that shows a dialog allowing the player to reclaim some spell slots. It controls an `ArcaneRecoveryUsed` toggle stat, which is cleared on a "long rest" hook.

### Portent

This controls two "portent die" stats, which are rerolled on a "long rest" hook. It also controls two "portent used" toggles, which are cleared on "long rest". On the "pre-roll" hook, it prompts the user to instead use one of the portent dies for ability checks, attack rolls, and saving throws. The feature can be activated to expend one of the rolls for another player.

### Memorize Spell

This adds a "short rest" hook to remind the player to replace one prepared spell.

### Expert Divination

This adds a "spell cast" hook that shows a dialog to allow the user to recover a spell slot when they cast a divination spell.

### The Third Eye

This can be activated to allow the player to choose an effect to add. On a "long rest" or "short rest" hook, the effect is removed and the toggle cleared. The effects available are "darkvision", "greater comprehension", and "see invisibility free cast".

## Rolling Dice

Dice rolls are common. A roll is composed of two parts: the "test roll" and a "pool roll". The test roll is a d20 test, which can be done with advantage/disadvantage, and can result in a nat 1 or nat 20. The pool roll is any combination of any number of dice, plus a constant modifier. A "crit" flag can double the number of dice in the pool roll.

The "roll dice" flow is called with a base spec and controls user dice rolls:

- The "pre-roll" hook fires with a "type" attribute. Behaviors for this hook return a pool roll spec, advantage/disadvantage vote, and a list of actions. The pool specs are combined, advantages are combined into one advantage/disadvantage/neither, and the list of actions collected in addition to the "Roll" action.
- The roll dialog is shown. It allows the player to manually adjust the roll spec parameters, and to choose one of the actions.

The "Roll" action performs the following:

- The dice are rolled and the result is shown, along with whether it was a nat 20 or nat 1.
- The "post-roll" hook fires with "type", "spec", and "value" attributes. Behaviors for this hook return a list of actions.
- The player can choose one of the actions, or dismiss the dialog. Each action accepts the original spec as a parameter. For example, the "Use Inspiration" action would repeat the "Roll" action.

### Make an attack

A player can choose "Attack" from the action menu. The player chooses an attack - usually a weapon or spell, or a generic attack. Some weapons allow the player to choose an option, e.g. two-handed. Each attack has a roll spec for attack and damage rolls. The attack flow:

- A "post-roll" hook is added to allow the user to advance from the attack roll.
- The attack roll is done with the attack spec (almost always including a head roll).
- The earlier hook added the "Hit" and "Miss" actions. The player selects which based on the target.
- On "Hit", the damage roll is done with the damage spec. If the player rolled a nat 20, the crit flag is enabled.
- The player announces the damage result.

## Inventory

A player has an inventory, including weapons and other items. An item can be "equipped", and can have some arbitrary effect on the "equip item" and "unequip item" hooks. For weapons, these would add and remove the weapon's attack to the player's attack list. Some items can add or remove other effects. Some items can also be "used", like a potion, which activates some arbitrary behavior. A player can drop any item, and any item can be added to the player's inventory. Items can have their own state, such as number of charges. Inventory is displayed on the inventory page. Selecting an item shows a menu with "Use", "Equip"/"Unequip", and "Drop" actions (when those have any behavior associated).

A player can add any pre-defined item to their inventory. They can also add a custom item, which allows them to input the item name, but can have no effects. The behavior of custom items must be tracked externally.

## Data Cards

Items, spells, features, effects, and stats can be scanned in via a barcode. A custom scanning device will scan a QR code (or other code of some kind) and transmit the item data over a link cable. The item data will include the type (item, spell, feature, effect, stat), name, description, and other data depending on the type. Most will include some statlang code - for example, an item might have "equip" and "unequip" expressions - a weapon would add/remove an attack in these. Custom items will be saved in the save file.

## Stat Calculation

Stats are written in a DSL called Statlang. The stat calculation DAG is defined in ROM, and includes each stat's ID, calculation expression, and a list of stat IDs that depend on it. At startup, a hashmap is created mapping each ID to its ROM address. An array of each stat's calculated value and adjustment value is also allocated and computed.

Stats in the DAG aren't the only symbols in the namespace, though. Other objects, like spells and effects, can also have Statlang expression, which can reference DAG stats by name. However, these symbols don't have computed/adjustment values, and aren't included in the recalculation DAG. Their expressions are executed based on some external trigger. Another hashmap is created at startup that maps the IDs of all Statlang symbols to their expressions in ROM.

## UI Architecture

In this UI framework, the central object is a "view". A view has a boundary rectangle and methods to draw itself, to handle input, and callbacks for when it's activated and destroyed. At any time, one view is the "active view" - an input loop runs, calling the view's input method. The active view can choose to delegate input to child views, to activate any other view, or to give up control of input.

Active views form a stack. When a view is activated, it's pushed onto the stack. Its activate method is called, then its draw method, then the input loop runs until the view releases control. The view's activate callback is called again (with a deactivate flag), the view is popped off the stack, and control returns to the previous view.

There are three basic types of views: pages, dialogs, and menus. A page is a view that controls most of the screen. The root view is the "page list", which manages a list of page views. The page list draws the title bar and delegates the rest of the screen to the selected page. The [L] and [R] buttons cycle between pages. The [Start] button pulls up the action menu. All other input is delegated to the page view. Each page draws and handles input differently.

A dialog is a popup that appears over a page. It's shown in a window of a custom size. The [B] button dismisses the dialog. The D-pad moves between different controls in the dialog. [A] activates a control. Usually a dialog will include one or more buttons that, when activated, dismiss the dialog.

A menu is a kind of dialog that shows a vertical list of options. [Up] and [Down] move through the options, and [A] selects one. [B] dismisses the menu. Each option has some behavior associated with it when activated.

Control views are small views that can take over input in a standard way. In general, a control can be "selected" (usually by moving a cursor to it) or not, and "activated" (in the usual view sense) or not. An active control should draw a box around itself and show some hints on what input is acceptable; for example, arrows indicating how it can change.

A common control view is the adjustable number view. It shows a number. When selected, a box is drawn around the view. When activated, arrows appear (either on the left/right or top/bottom), and pressing the corresponding D-pad buttons change the number value. [A] accepts the new value, and [B] cancels. The number shown in the active state may differ from the inactive state. Number views are often used for showing and editing stats - the inactive state shows the stat total value, while the active state may show the same or show just the adjustment value, with a +/- sign. The number view thus has "get value" and "set value" callbacks, and a "show sign" option.

Another view is the scroll view. A scroll view can operate horizontally or vertically. When a scroll view is drawn, it draws its child view at some offset. Pressing the D-pad buttons corresponding to the scroll view's axis changes the offset and redraws the child view. The scroll view shows a small scroll bar on the right or bottom - it's simply a white box, 3px wide, with a 1px gray track inside, and a 1px dark gray thumb whose size is proportional to the scrollable area, and position reflects the scroll position. The child view is clipped to the scroll view's bounds. Usually, a scroll view will scroll one line of text at a time.

One important view is the text view. This simply contains a block of text, drawing it in the view's bounds, wrapping words in a greedy fashion. Text is clipped to the bounding rectangle.

Sprites are a separate UI object. Sprites use the GBA's object system to render. A sprite is instantiated from a "sprite definition". The sprite def includes the sprite size, palette number, animation speed, and a list of frames, each simply the base tile of the frame. In the input loop, active sprites are advanced by one frame based on their speed. Sprites are drawn on top of all other UI elements. A sprite's tiles are not bound to its def; they are loaded into the sprite's frame region at runtime from a compressed tile resource, and can be swapped for a different resource later - for example, the dice sprite loads the art for the currently selected die type. The tile resource includes its size, palette, frame count, and pixel data in tilesheet format, and the loaded resource sets the sprite's live frame count. Because tiles are only resident while needed, the static sprite sheet loads only its used tiles, leaving the rest of object VRAM free for dynamically loaded tiles.

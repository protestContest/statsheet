# Design

This document covers the platform and UI of StatSheet: the stat system, the statlang
runtime, storage (data cards and the save), and the views, pages and dialogs. The game
model (instances, flows, hooks, rolls, casting, damage, effects, resting, character
building) is specified in model.md, and the exact card reference is card authoring.md
Part II.

## Stats

Every number on the sheet is a stat. A stat has a **formula** (a constant, or a
statlang expression over other stats) and an **adjustment**; its value is the formula's
result plus the adjustment. Stats form a DAG: changing a stat's adjustment recalculates
it and, recursively, every stat that depends on it.

- **Values are formulas plus adjustments, nothing else.** There are no post-computation
  filters (minimums, caps). Recalculation is a pure function of stats, evaluated in a
  bare stats-only context.
- **Cards change stats by deltas** on the adjustment, reversed when the card leaves, so
  any number of sources compose and the player's own adjustments stay underneath.
- **Counter stats** (`CantWalk`, `WieldingShield`) carry
  binary states several sources can impose: each source adds +1 or −1 and the formula
  reads "positive = imposed".
- **Proficiency is flags in formulas.** Skills and saves fold their `…Prof` / `…Exp`
  flag stats into their formulas (`SaveCON = ModCON SaveCONProf PB * +`), so granting a
  proficiency is a flag write and the bonus tracks PB.

The full stat namespace is card authoring.md §I.

### The stats page

The stats page shows every stat and the proficiency set, in sections, so it answers
any question the DM asks ("do you speak Elvish?", "can you fly?") and corrects
anything the app can't otherwise express. Any stat or proficiency can be adjusted at
any time.

| Section | Stats |
|---|---|
| Character | the name ([A] renames it, saved at once), Level, Class, Subclass, Species, Background, Proficiency Bonus, Gold, max attuned |
| Health | HP, Max HP, Temp HP, Hit Dice (charges: the dice, spent ones filled) and die, the Max HP bonuses, Dying with the death-save tallies beside it (Pass and Fail, three charges each) |
| Defense | AC and its parts: armor base, DEX cap, AC bonus, AC floor, armor type, wielding a shield |
| Movement | Speed and its bonus, Fly, Climb, Swim, CantWalk |
| Abilities | each score with its modifier and save tier; editing a score edits your own (the base: the score shown is the higher of it and any item's floor); a floor shows only while an item sets one |
| Skills | each skill with its tier, Passive Perception, Initiative |
| Combat | the attack modifiers, Grapple and Shove DCs, Attacks, Action, Bonus Action and reaction used, save bonus |
| Spellcasting | spellcasting ability, spell attack, save DC and modifier, L1–L9 slots used/max, highest spell level, cantrips known, prepared spells, cantrip dice |
| Proficiencies | every proficiency held but skills and saves (weapons, armor, masteries, tools, languages, Initiative): one row each, its name and its kind; then Add... |

On/off stats show as checkboxes, and the armor type is a list (None, Light, Medium,
Heavy). Counters show their count: editing one is how a
desync gets fixed when a card's own Edit can't. A skill's tier is a selector (-/P/E),
a save's (-/P). In Proficiencies, a row's presence is the proficiency: [A] on it
offers Remove (a hand edit to tier 0). Add... asks the kind, then offers its names
not yet held (every weapon, tool and mastery card, the categories, the standard
languages, Initiative) and Other..., which types a name; it becomes a row at tier 1,
a hand edit like any other.

### Stat calculation

The DAG is packed into ROM: each stat's id, its formula, and the ids of the stats that
depend on it. At startup a hashmap maps each stat id to its ROM record, and an array of
calculated values and adjustments is allocated and computed. Card expressions can read
DAG stats by name, but card code is not part of the DAG; it runs when its trigger fires.

## The statlang runtime

The language itself is specified in statlang.md. This section covers how the host
stores its values.

### Strings

A quoted string compiles to its 32-bit hash, pushed like any other value. A single
interned-string map (hash → address) finds the text wherever it lives:

- the ROM's symbol table ("card format.md", "The symbol table") holds every string
  known at build time, hashed into the map at startup; packed cards refer to these by
  index;
- registering a scanned card registers every string literal in its code, so a hash
  can reach display before its literal ever runs (a save-restored state slot, a label
  built in an earlier evaluation);
- the interpreter interns inline strings when it executes them.

Because a string value is its hash, it is stable across ROM, cards and the save, and
compares with `=`. The packer fails on a collision between ROM strings; a collision
with a card string is negligible at this scale.

Hash → text resolution is total: `GetString` of an unknown hash registers and returns a
hex placeholder (`#3F2A9C01`) under that hash and logs it, instead of asserting. A
display string can never crash the table.

**Formatted strings** are the second kind. `^Format` takes a format hash with `%d`,
`%+d` and `%s` placeholders plus their values, registers the formatted text under its
hash in the evaluation context's strings arena, and pushes the hash. So every display
parameter takes a hash. A format with no placeholders or line breaks allocates nothing. The text is
freed with the arena; every use nests inside the evaluation or flow that built it.

### Lists

`{ … }` evaluates each item, appends it to a vec, stores the vec in the evaluation
context's list table, and pushes its id (the table index). **Id 0 is never allocated**,
so "a list, or 0" is always unambiguous. Lists nest by id. The ops are `#` (length),
`@` (read) and `!` (write an existing slot). `!` cannot reshape a list; reshaping
happens only through traps, which can keep related lists consistent.

Ops act on the interpreter's own data (stack, quotes, lists); traps act on the host
(stats are written with `^SetStat`, not `!`).

List ids are transient: valid only in their context and never stored in a stat;
`^SetState` copies a list's values into the slot. A caller passes a list in with `AddList` (ownership transfers) and takes one back
with `ClaimList` (recursively, for nested lists); anything unclaimed is freed with the
context. A flow's context (model.md "Context") owns the lists and formatted strings of
everything that runs inside the flow, and frees them when the flow closes.

### Recursion and the auxiliary stack

Statlang has no loop op. `$` jumps back to the start of the enclosing quote: a
tail-recursive loop in constant call-stack depth. The **auxiliary stack** (`(` parks
the top value, `)` restores it) is per-evaluation and LIFO, so combinators can keep
bookkeeping off the data stack while a called quote runs. Together they let `times`,
`while` and `dip` be written in statlang. Full semantics: statlang.md "Recursion" and
"The aux stack".

There are **no variables**: a bare symbol is always a stat, and an unknown symbol is an
error. That keeps dependency scans exact. Expression-local scratch is the aux stack;
flow-level facts are context fields (model.md "Context").

## Cards

Features, effects, items and spells are all cards. The ROM defines every card the app
knows; a definition is inert until the character holds an **instance** of it. Instance
semantics (policy, variants, Source and cascade, Self, scopes) are model.md
"Instances", "Context" and "Card format". ROM definitions and scanned definitions share
one structure, resolved against whichever block holds them (card format.md).

### Card interactions in the UI

- **[Select] reads the card.** Anywhere a card surfaces (a page row, a menu entry, an
  offer button, a checklist node, a row of any menu or picker named for one), [Select]
  opens its card detail view.
- **Use and Edit.** A card that declares `onuse` gets a **Use** entry and one that
  declares `onedit` an **Edit** entry, in the kind's menu (an effect's row menu, the
  item menu, a spell's actions menu). Where [A] invokes a card directly (a feature row),
  it runs the sole entry, shows a Use / Edit menu when there are both, and does nothing
  when there are neither.
- **The Edit menu** also lists the card's `setup` rows and pools automatically (card
  authoring.md §C.2). It is a plain menu, not a checklist: random access, remembered
  values in the dimmed column, no Done row, and [B] leaves.

### Widget rows

A card's `viewdef` builds its row's widgets out of widget traps (card authoring.md
§H.14). Each trap pops its arguments, creates a view and pushes it; the views left on
the stack become the row, laid out left to right. Widgets only reflect values; they are
never edited in place.

- A widget argument that reflects a value is a **quote**, kept as a live binding and
  re-evaluated on every redraw with Self = the instance.
- The row is a pure function of the instance's state: a `^SetState` write **rebuilds**
  the row, so a label built from state at build time also refreshes.
- A row observes the core stats its `viewdef` references (found by scanning its
  symbols) and repaints when one changes.
- Trap-built widgets are the same view types as the rest of the UI, heap-allocated and
  owned by the row, which frees them through the view's destroy callback.

## Descriptions and the card detail view

Descriptions are **compressed when stored**: an LZSS resource in ROM (under a suffixed
name, so a description can't collide with another resource), and compressed inside a
scanned card's resident block. The one exception is the tag payload in transit, where
descriptions ride raw under the payload's outer LZSS block; the scan commit compresses
each one as it copies the definition to the heap. The detail view fetches the text with
`GetDescription` (decompressing into the heap) and frees it on close. A ROM definition
whose description is still an inline C string follows the same contract: freeing a
pointer outside the allocator's domain is a no-op.

The **card detail view** is the one reader for every kind:

- the title;
- a metadata header: a left text line plus a right-aligned compact segment (a spell's
  "Level 3 Evocation" and "1min 10ft Inst VS"; an item's category; a feature's
  category and the level it came at), and an optional second line (an item's flag
  words). An effect shows its category;
- a rule, then the description as wrapped, scrollable text.

An offer's detail is its owner's, stamped by the engine (model.md "Offers"). A generic
"Spell" row opens its spell's card. A detail opened from inside a roll is read-only,
with no Cast or Use. On a spell's detail outside a roll, [Start] reaches the spell's
actions menu. The scan preview is the detail view with an **Add** footer button.

## Data cards

Items, spells, features and effects can be scanned from physical cards: NFC tags
(stickers on card stock) read by a custom reader on the link cable. The device, tags
and link protocol are in `../hardware/DESIGN.md`.

### Payload

The game receives the tag's payload verbatim: one resource data block (res archive v0).

- **Descriptions are raw inside the payload**, and one outer LZSS pass compresses prose
  and code together. Compressing them twice is pure loss. The write station emits the
  outer block compressed or stored, whichever is smaller.
- **Text is MacRoman.** Sources stay UTF-8; the packer transcodes names, literals and
  descriptions to MacRoman (the ROM font's encoding), hashes the stored bytes, and fails
  the build on a character with no MacRoman form. The font (Geneva, a classic Mac
  bitmap font) draws MacRoman up to 0xD9 (ASCII, accents, curly quotes, dashes, "…");
  the linter fails a card on any character past it ("·", "€" draw as a box).
- **Capacity:** about 870 bytes usable on NTAG216 (the default tag), up to about 3.4KB
  on MIFARE Classic 4K. Table-heavy items (a Wand of Wonder's d100 table) can need the
  larger card.

A physical card defines one primary card and embeds its companions (a spell plus the
effect it leaves), so it never assumes the device already defines them. The game's own
sources mirror this: one file per logical card, with effects unique to it inline and
shared effects (conditions, senses) in their own files, referenced by name. Definition
lookup returns the first match and ROM definitions register first, so a ROM card
shadows a scanned copy of the same name.

### The scan flow

**Scan Card** (Start → System) opens a scan dialog that shows the reader's state (no
reader, sleeping, scanning, data ready) and keeps commanding scan windows until a tag
arrives or the player dismisses it. Dismissing sends SLEEP so the reader's field powers
off at once.

On a tag, the dialog reads the payload (CRC-checked), acknowledges it, and shows the
card in the detail view as a **preview**:

- **Add** defines everything the card carries (if not already defined) and assigns the
  primary by kind: learn the spell, add the item, grant the feature, add the effect.
  Companions are defined but not assigned. A commit is a save checkpoint, and the flow
  returns to scanning.
- **[B]** discards the scan and defines nothing.

## The save

### SRAM layout

SRAM holds one shared card-definition pool and up to three characters:

1. the magic, `BSQ2`;
2. the **card-def pool**, length-prefixed: every scanned (non-ROM) definition, stored
   once and compressed as one block;
3. the character records, walked sequentially. Each starts with `u16 length` (the
   whole record), `u8 version` and `char name[16]` (up to 15 characters). An unknown
   version is skipped by length; an older one is converted as it loads. An
   erased or zero length terminates the walk.

The record's payload (stat adjustments, the shared instance counter, modes, strings and
the unified instance list) and the restore rules are model.md "The save".

A write rewrites from the changed record to the end (compact-on-write); deleting a
character is the same compaction with its record omitted. This is acceptable because
SRAM is touched only at checkpoints.

### The card-def pool

- **Scanned definitions are global; instances are per character.** A card scanned by
  any character joins the pool for everyone, deduped by name; the commit's assignment
  lands only on the scanning character.
- **Resident form.** The pool holds definitions with their descriptions already
  compressed, so the pool pass compresses code and tables, where cross-card sharing
  lives.
- **Streaming codec.** LZSS back-references reach at most 4KB, so loading decompresses
  straight from SRAM into per-definition heap copies, and saving feeds the compressor
  from the resident table. Neither direction builds a whole-pool buffer.
- At boot the pool loads and joins the ROM definitions in the name → definition map
  before the splash, so every character's load and the scan dedup see both.

### Checkpoints

The save writes when play naturally pauses: finishing character creation (the record's
birth), finishing a rest, finishing a Level Up, committing a scan, and the explicit
**Save** entry (Start → System). It also saves **every 30 seconds** while a page has
control, never inside a flow. Any save shows a floppy in the title bar for a second.

## System limits

- **ROM: 32MB.** Packed resources (cards, descriptions, strings, stats, sprites);
  effectively unconstrained at our scale.
- **SRAM: 32KB** (byte-wide bus, declared by marker string, supported by flashcarts and
  emulators), shared by the pool and every character. The pool has about 20KB of
  headroom (30+ scans worst case at NTAG sizes, realistically 50–70); a character costs
  about 2–4KB. If it is ever outgrown, FLASH1M (128KB) is a storage-layer swap, not a
  format change.
- **EWRAM: 256KB.** The heap. ROM cards are read in place (card format.md) and cost
  only index entries; the pool's resident copies and all runtime state share the rest.

## UI architecture

### Views and the view stack

The central object is the **view**: a rectangle with draw and input methods, and
activate and destroy callbacks. One view is active at a time; an input loop calls its
input method. It can delegate input to children, activate another view, or give up
control.

Active views form a stack. Activating a view pushes it, calls its activate callback,
draws it, and runs the input loop until it releases control; then its activate
callback runs again (deactivating), it is popped, and control returns to the view
beneath.

- **Shown / hidden vs activate.** Visibility and focus are separate transitions. The
  run stack notifies a view shown on push and hidden on pop; the page list forwards to
  its current page. Activate keeps its focus meaning (a deactivated view can still be
  visible under a modal). Pages attach their observers to shown / hidden.
- **Redraw rule.** Covered pixels are the run stack's job: a closing dialog
  invalidates its rect and the stack repaints. A view redraws itself only when its own
  state changed, never as hole repair. A newly opening view flushes any pending hole
  first, so a menu chain closing into a dialog erases before the dialog paints.
- **Dialogs with no page beneath** (creation, checklists run from the boot flow) erase
  themselves on close (`DismissDialog` clears the rect to the app background), so the
  next dialog draws on a clean field.
- **Sprites** are hardware overlays that draw over every window, so sprite policy is
  per view: pages hide their cursors on focus loss, and the roll dialog keeps its die
  visible only under its own inline controls.

There are three basic kinds of view: pages, dialogs and menus.

### Pages

The root view is the **page list**, which delegates the screen to the selected page.
[L] and [R] cycle the pages: **Features, Combat (in combat), Effects, Items, Spellbook,
Stats**. Each page
draws its own title bar through the shared page shell. [Start] opens the Start menu;
all other input goes to the page. Page rows are one line tall. An empty page says so,
centered ("No effects"). Moving past a list's end wraps to its other end, the top with
its header.

**Combat page.** Only in combat (model.md "The Combat page"): a rail on the left, drawn
like creation's, and beside it the list its selected row opens. The rail has its own
cursor; [Right] or [A] moves it into the list, [B] or [Left] back.

**Features page.** Grouped by level (the level each feature came at), newest first,
every level with its header, empty or not, below the pinned features (no header) and above a Character section, a line above each section's header (what the `Character` card grants
every character; `Rules` cards, core rules, never show);
see model.md "The Features page". [A] on a feature row is the Use / Edit dispatch
above; [A] on a level header reopens that level's checklist.

**Effects page.** One row per (name, variant) group, with a count when the group has
several instances ("Exhaustion ×3"). The row's widgets bind to the group's oldest
instance. [A] opens the row menu: **Trigger** (the effect's Use) and Edit when declared, and
**Remove**, which
removes one instance. **Add Effect** (the page's Start-menu extra) adds any defined
effect; if it is already active, it opens that row's menu instead.

**Items page.** Everything scrolls together:

- row 0 is **Gold**, its number right-aligned and directly editable;
- then one row per top-level item: the name, the card's widgets, and right-aligned
  trailers (worn and attuned markers, then the count);
- identical stateless items are one row with a count (model.md "Items stack"). Stacks
  are per container: three torches in a chest and two loose are two rows.

[A] opens the **item menu**, each entry shown only when it applies: Attack (a weapon's
attack-list entries), Use, Edit, Equip / Unequip, Attune / Unattune, Put item in, Take
out, Sell, Drop. **Sell** shows its price and confirms it in a number prompt: a
`Treasure` item's own price (gems, art objects, trade goods "retain their full value"),
anything else half of it ("Equipment fetches half its cost when sold"; free rules,
Equipment). It adds the Gold and removes one unit. A container sells only empty. Edit includes the item's own price (a gem's worth). Attuning is refused at the limit (the `MaxAttuned` stat, 3 by default). While
the character has attunement slots and carries anything that takes attunement, a strip under the title (like
the spellbook's slots) reads "Attuned" with a pip per slot, filled for each attuned
item. **Add Item** adds a defined item (asking "Pay X
Gold?" from its `price`; model.md "Equipment") or a custom item by name, with no
behavior.

Dropping a stateful or attuned item confirms first, since charges and attunement can't
be rebuilt; a stack drops without ceremony, one unit at a time.

**Containers.** An item with the `container` flag holds other items. Containment is the
contained item's Source (model.md "Card format"), so a container's contents are the
instances pointing at it, and nesting is free.

- Empty containers stack like any stateless item; putting something in one splits it
  off, and emptying it merges it back. A container has an **open / closed** flag. Its menu leads with
  **Open** / **Close**. While open, its contents list beneath it, indented. Its
  trailer is its direct content count ("2 items") or "Empty".
- **Put item in** (on a container's menu, when there is something to move) lists the
  top-level items other than the container and its ancestors; a contained item's menu
  offers **Take out**. Placement that would create a cycle is refused with an alert.
  A whole stack moves at once.
- **Dropping a container drops its contents** (the cascade); a non-empty container
  confirms first.
- A `contains:` manifest (card authoring.md §C.5) seeds a container's contents when it
  is added. On a non-container (an equipment pack) it is a **bundle**: adding the pack
  adds its contents in its place, and the pack itself leaves no row.

**Spellbook page.** A **slots header** sits above the list: for each slot level the
character has, an "L1"-style label beside that level's charges strip, wrapping to more
rows as levels accumulate, with a 1px rule beneath. It redraws with the list, so a cast
shows the spent slot at once.

The list shows every known spell plus every always-prepared spell from features
(`spells.prepared`), sorted by level, so everything the character can cast is on the
page. Ready spells (prepared, always-prepared, and cantrips) carry a dot in the left
gutter; what cards list with them (`spells.show`) has a hollow one. The page's
Start-menu extras are Learn Spell and **Filter Prepared** (the
title becomes "Prepared Spells"; the entry then reads **Show All**); [B] toggles it
too.

[A] on a spell opens its **actions menu**:

- **Cast:** the cast pipeline (model.md "Spellcasting");
- **Prepare / Unprepare:** disabled for cantrips and always-prepared spells. Preparing
  past the maximum (the `PreparedSpells` stat) offers a swap: choose a prepared spell
  to unprepare in its place;
- **Forget**, behind a confirm;
- **Edit**, if the spell declares `onedit`.

**Stats page.** See "The stats page" above.

### The Start menu

The menu tree and its entries are model.md "The Start menu". The menu is stacked with a
leaf / branch split:

- a **group** submenu runs with its parent still on the run stack, so [B] walks back one
  level at a time;
- choosing a **leaf** closes the whole menu chain first and runs over the page, so
  finishing or backing out of the action lands on the page, never back in the menus.

Each page registers its own extras (Add Feature, Add Effect, Add Item, Learn Spell),
appended below the groups.

### Dialogs and menus

A **dialog** is a popup in a window over a page. The D-pad moves between its controls,
[A] activates one, and [B] dismisses the dialog.

A **menu** is a dialog with a vertical list of options. [Up] / [Down] move, [A]
selects, [B] dismisses; a scrolling menu pages with [Left] / [Right].

A **confirm** is a two-button dialog: a message over yes and no, with no rightmost and
pre-selected, so a reflexive [A] never takes the risky path; [B] declines. Confirms
guard only what is surprising or destructive without a correction: a Long Rest (it
applies at once and saves), dropping a stateful item or a non-empty container,
forgetting a spell, deleting a save, and the gates cards and flows raise through
`^Confirm`. Everything reversible stays one press. A question whose [B] isn't one of its
answers ("Start turn?") has the same dialog with more buttons, wrapping to more rows.

A **checklist** walks a set of steps: level-up and creation (model.md "The checklist is
a tree"), rests, and the combat turn. Rows are offers with slots (model.md "Offers",
card authoring.md §E.3).

- [A] runs the selected row; when it finishes, the row draws checked (its slots are
  set) with its value in the dimmed column, and the cursor moves to the next unchecked
  row in tree order.
- Info rows (a granted card with no choices, the level's Stats node) count as done:
  the cursor skips them, but [Select] still reads them.
- Rows are editors, not one-shot steps: a checked row can be run again, pre-filled with
  its remembered value.
- [B] leaves. A checklist can carry a title for its occasion ("Level 8").

A **multi-select list** is a checklist in toggle mode: [A] flips a row's check (the
change handler may refuse, e.g. when the pick list is full) and a Done row commits.
The **Choose-N dialog** (`^Choose`, the prepare flow) is built on it: a title, a live
"Choose N" line counting down the remaining picks, a scrollbar when needed, and
[Select] opening an option's card. When no picks remain, the cursor jumps to Done.
**Only Done commits; [B] cancels** and returns the starting picks.

The **slot-recovery dialog** (`^PickSlots`, Arcane Recovery) restores expended slots
against a budget. Each row is a slot level drawn as its charges strip. [Up] / [Down]
select a row; [Left] / [Right] change its used count. Decreasing recovers a slot when
its cost fits the remaining budget; increasing undoes a recovery. Used never rises
above where it started. A footer shows the remaining budget. The dialog returns the
counts and a confirmed flag; the caller applies them.

The **keyboard** enters short text: a QWERTY grid (digits, three letter rows, a
specials row) under the text so far. The D-pad moves and [A] presses. SHIFT (or
[Select]) toggles case; entry starts uppercase, drops to lowercase after the first
character, and returns to uppercase when the text empties. DEL (or [B]) backspaces, and
[B] on empty text cancels. DONE (or [Start]) accepts at least one character. Its
customer is the character name (15 characters).

The **ability picker** assigns the standard array (15 14 13 12 10 8): six ability rows,
the unassigned pool in a header strip, and [A] on a row opening a menu of the values
(picking a value placed elsewhere swaps the two). The **Done** row is enabled only when
every value is placed. It opens on the committed assignment when there is one.

### The shared list kit

Menus, checklists, the creation rail and the pickers draw and navigate through one
list kit (ui.c): one cursor sprite (only one cursor is ever visible), one label
truncation, one scrollbar, one row renderer (check, label, dimmed right detail), one
checkmark. Views keep their own chrome and input contracts. Lists scroll by blitting
the surviving rows (`ScrollRect`) and repainting only the exposed strip.

### Controls

A **control** is a small view that takes over input in a standard way. It can be
selected (the cursor is on it) and activated (it has input). An active control draws a
box around itself and hints at its input, such as arrows.

The **number control** shows a number. Selected, it draws a box; activated, arrows
appear and the D-pad changes the value; [A] accepts and [B] cancels. It has "get
value" and "set value" callbacks and a "show sign" option. A stat edits as the total it
shows; what differs from the calculated value becomes its adjustment.

The **scroll view** draws its child at an offset along one axis, changed by the D-pad,
and clips the child to its bounds. It usually scrolls a line of text at a time. Its
scrollbar is a 3px white box with a 1px gray track and a 1px dark gray thumb sized and
placed by the scroll position.

The **text view** draws a block of text in its bounds, wrapping words greedily and
clipping to the rectangle.

### Sprites

Sprites use the GBA's object system and draw over everything else. A sprite is made
from a **sprite definition**: size, palette, animation speed, and a list of frames
(each a base tile). The input loop advances active sprites by their speed. A sprite's
tiles are loaded at runtime from a compressed tile resource (size, palette, frame
count, tilesheet pixels) and can be swapped later; the dice sprite loads the art for
the current die. The static sprite sheet loads only its used tiles, leaving the rest of
object VRAM for dynamic tiles.

### The roll dialog

One dialog serves every roll. Its behavior (phases, the Roll button and verdicts,
editing, offers) is model.md "The roll flow". The layout:

- **Title and info line.** The title says what is rolled ("CON Save"); the optional
  info line under it says who is asking and why ("Concentration: CON save DC 14 on
  damage"), which matters when a hook opens the dialog unprompted. Info is a display
  string; keep it to a line or two.
- **Two columns.** Left: the die sprite, with room below for a NAT 20 / NAT 1 badge on
  test rolls. Right: the dice groups as editable rows (on damage, each leads with
  its type, abbreviated), and the flag checkboxes (Advantage / Disadvantage on
  tests, Crit on damage). The rows' box fits them and grows leftward as they widen.
- **The results row:** each die with space between, the kept test die boxed, "..."
  when they don't all fit, and "= N" at the right. Test dice lead, so they are never
  truncated. Selecting the row opens the **results grid**, which lists every die with
  its group's source card; the grid doubles as the die picker (`^PickDie`).
- **The button row,** right-aligned: the primary buttons, then the offers. When the
  offers don't fit, they collapse into one "Use Feature" button that opens them as a
  menu; the primaries always stay direct.
- [Select] on a group or offer opens its source card, read-only; on a flag's checkbox
  it lists who set the flag ("Set by: Dodging").
- A known DC (Concentration's, a tool's) shows in the info line. The dialog fills
  the screen; the rows' box takes the height the buttons and results leave.

### The death-save screen

The dying state's hub (model.md "Death saves") is a full-screen view: dark red, the
skull and title art, and two three-cell tallies (failures fill from the right,
successes from the left), with the actions to roll a save, Stabilize, and Exit. Each
save opens the roll dialog over the screen. The screen is also the dead state. The
tallies are saved with the character, so loading a character saved while dying resumes
on this screen.

## Character creation

The boot flow is two full-screen root views: the **splash view** and the
**create-character view**. Each sits at the bottom of the run stack while its dialogs
run over it, so every dialog's hole repaints on close.

### The splash

The splash shows the title image and the **save slots** in a window over its lower
third: one row per character, by name (the one place the name appears), plus one **New
Game** row while a slot is free. There are three slots.

- [A] on a character loads it and launches the page list.
- [A] on New Game starts creation (refused with an alert when SRAM can't fit a new
  record).
- [Select] on a character offers **Delete**, behind a confirm. The records compact and
  the rows rebuild in place.

### The creation rail

The create-character view splits into a 50px left column (window gray) holding the
**rail**, a vertically centered list of the steps, and a right field where each step's
dialogs run. It mirrors the PHB's Creating a Character chapter.

| Step | What it does |
|---|---|
| **Name** | the keyboard |
| **Class** | confirms the class card (the Wizard is the only one); [Select] reads it |
| **Background** | a pick menu over the `category: Background` cards; the standing pick preselected |
| **Species** | the same, over `category: Species` |
| **Languages** | choose two from the standard languages (Common is preset) |
| **Ability Scores** | the ability picker, seeded with the class card's `abilities:` spread |
| **Features** | Level 1's checklist: every granted card's `setup` rows (model.md "Character building") |
| **Done** | requires a name, packs loose gear into the Backpack, sets HP to maximum, writes the record, launches the page list |

- **Navigation.** [Up] / [Down] move on the rail and [A] runs a step. Finishing a step
  through its own Done launches the next, so a straight run walks Name to Done without
  touching the rail. Finished steps draw checked.
- **[B] inside a step returns to the rail** without losing anything. Every step
  remembers its state, and a pick is only undone by choosing a different card (which
  removes everything the old pick brought).
- **[B] on the rail** returns to the splash behind an abandon confirm, discarding the
  half-built character.
- **Picks apply as they commit.** Each pick sets its stat (`Class`, `Background`,
  `Species`) and grants its card, whose `onadd` grants its features and lands its
  non-interactive effects (a background's skill proficiencies, a species' speed). Every choice is a `setup` row in Features, including the
  background's ability increases.
- **Starting equipment** is always the rules' option A, from both the class and the
  background (no choice of Gold instead): each card's `onadd` adds its items and Gold
  as it's picked, and a re-pick takes them back. At Done, loose gear goes into the
  first container carried (the Backpack), except what you'd wear or wield: weapons,
  armor, shields, and wearable or holdable items.
- **Nothing is saved until Done.** Alignment is skipped (nothing mechanical rides on
  it).

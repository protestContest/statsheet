# Batch 06 notes: containers, magic items, tools (48 cards)

## Per-card issues

### Containers (Flask, Glass Bottle, Iron Pot, Jug, Map or Scroll Case, Pouch, Quiver, Sack, Vial, Waterskin)
- **What `flags: container` does is undefined.** The guide lists the flag word and `contains:` (starting contents), but doesn't say what a container does (does it hold item instances? show nested rows?), or whether liquid vessels (Flask, Vial, Jug, Waterskin, Iron Pot) count as containers or as plain gear. I gave all ten `category: Containers` + `flags: container`, since the category name suggests it.
- **Sub-GP prices.** Flask/Jug (2 CP), Sack (1 CP), Pouch (5 SP), Waterskin (2 SP) all become `price: 1` under "round down, minimum 1". That makes a Sack cost 100x its real price. A Copper/Silver price unit (or prices in CP) would fix it.
- **Stackable?** Containers you buy in bulk (vials, flasks, sacks) are natural stacks, but a stack can't really "contain" separate contents. Left them non-stackable. The guide should say.
- **Waterskin** dehydration and **Quiver** arrows: prose (time and ammunition aren't modeled). Commented.

### Amulet of Health / Headband of Intellect
- "Your score **is** 19" is a set, not a delta. I used delta = max(0, 19 − score), applied while equipped **and** attuned, kept in state and reversed on unequip/unattune/remove.
- **Stale delta:** if the base score changes while the item is on (ASI, Boon, manual edit), the stored delta is wrong. I re-sync in `levelup.after, attuned:` and `onedit`, but:
  - there's no "stat changed" hook;
  - I don't know whether ASI picks (levelup.rows / setup) run before or after `levelup.after`, so the re-sync may run too early.
  A stat-level "override/floor" component (like `ACFloor`: an `INTFloor`/`CONFloor` stat, `score = max(base, Floor)`) would make this a two-line card and remove the bookkeeping. **Strongly suggested:** ability-score floors in the model.
- **Equipped vs attuned:** the guide says "scope by attunement with onattune/onunattune when the rules require attunement", but these items need *both* worn and attuned. I gate each window's hook on the other window's verb. It isn't stated whether `^Equipped` still reads 1 inside `onunequip` (or `^Attuned` inside `onunattune`), so the off paths force removal instead of recomputing. Also not stated: does unequipping end attunement, and does removing an equipped item run `onunequip` before `onremove`? I added `onremove` to be safe (it's idempotent).
- The same 3-line apply code is repeated in 4 attributes. **No way to share code inside a card** (a named quote/macro attribute such as `apply: [ … ]` callable as `"apply" ^Call`) would cut this a lot. This applies to every equipped+attuned item.

### Bracers of Defense
- The condition (no armor, no Shield) changes as other items are equipped. I used `equip.after` (assigned scope) to recompute, with an `on` flag in state. Assumes `WearingArmor`/`WieldingShield` are already updated when `equip.after` runs for the armor; the guide doesn't say.
- Does Mage Armor or a Shield *spell* count as "armor"/"Shield"? By the rules, no. The counters presumably agree, but it's worth stating.

### Cloak of Protection / Ring of Protection
- "+1 to saving throws": six `SaveXXX` deltas, so the sheet shows them. Death saving throws are saving throws but have their own `Kind` (`"DeathSave"`) and no stat, so I also add +1 in `roll.before`. **Unclear how to add a flat modifier to an open roll:** `^AddDice` takes `num die mod type`. I used `0 0 1 0 ^AddDice` (zero dice, +1). The guide should confirm this, or add `n ^AddMod`.
- Alternative design: do everything in `roll.before` (`Kind` Save or DeathSave). That would be simpler but invisible on the sheet. The guide doesn't say which is preferred for "+N to saves".
- Ring of Protection appears in the guide's pattern using `onadd`/`onremove`, then "use onattune when attunement is required". In 2024 it requires attunement *and* wearing it, so the pattern as written is wrong for this item.

### Cloak of Elvenkind
- The Disadvantage on others' Perception checks is someone else's roll: prose. Advantage on Stealth is in `roll.before, attuned:` and also gated on `^Equipped`. Fine.

### Potion of Healing / Potion of Greater Healing
- The guide's potion pattern worked as is.
- **Bonus Action:** potions are a Bonus Action in 2024, but an item's Use doesn't appear in `bonusaction.list`, and a list offer can't consume an item unit (no `^ConsumeSelf`/"use one" verb; `^RemoveSelf` on a stack is ambiguous). Left as prose. Suggestion: items can declare `time: Bonus Action` (as spells do) so their Use is listed automatically.
- Greater Healing price: uncommon consumable, which I took to be half the uncommon price (200). Not in the guide; a magic-item price convention would help.

### Shield +1
- `armor: shield 2` + `bonus: 1` covers it. The guide pairs `armor:` with `flags: wearable`, but a shield is held, and `holdable` exists. I followed the guide (wearable). Worth a sentence.

### Spell Scroll (hardest card)
- **Which spell?** A generic Spell Scroll needs per-instance data. I used a `setup` row (spell via `^PickSpell`, level via `^PickLevel`) plus `onedit` with the same code. Unknowns:
  - Does `setup` run for **items** (when one is added to inventory)? The guide only mentions features ("first-grant choices").
  - What does `^PickSpell` take as a filter (I passed 0), and what does it return on cancel (0 or −1)? I handled both.
  - Can `^PickLevel` offer levels above `MaxSpellLevel`? Scrolls can be.
- **`stored: spell` slot:** the type exists ("a spell id + level") but there's no documented way to set or read it (what does `^State` return, a list?). I used two plain slots instead.
- **On your spell list:** no verb tells whether a spell is on the Wizard list (`^SpellInfo` has level/school/flags/known/prepared). Asked with `^Confirm`.
- **Scroll DC / attack bonus:** the cast uses your `SpellSaveDC`/`SpellAttackMod`. There's no way to override them for one cast, so I `^Alert` the scroll's values (lookup list by level). Suggestion: `^CastAt` variant or context keys (`OverrideDC`, `OverrideAttack`) that `^SpellAttack`/the DC display honor.
- **Material components:** I assume `^CastAt` ("without choosing or paying") skips the costly-material gate. If not, scrolls of e.g. Revivify would wrongly demand diamonds.
- **Casting time:** `^CastAt` from an item Use. Does the engine know this takes an Action (or 1 min / ritual time)? Not modeled; prose.
- **Interruption** is mapped to "cast cancelled" (`-1`), which keeps the scroll.
- **Copying into a spellbook:** `^LearnSpell` makes the spell *owned by Self*, so it would vanish when the scroll crumbles. There's no verb for a permanent (unowned) learn, and no copy-cost helper (2 hr + 50 GP per level). Left as prose. This is presumably the Wizard feature's job, but the guide doesn't say so.
- **Price** depends on the level, and an item can't have a computed price. Omitted.

### Wand of Magic Missiles
- Pool `[7] long [6 ^Rand 1 +]` is straightforward.
- **How the wand casts:** `cast.methods` only runs once you've chosen the spell, so it can't offer Magic Missile if the wizard doesn't know/prepare it. I used the item **Use** with `^CastAt "Magic Missile" n`, plus an `action.list` offer for combat. The action.list offer has to **duplicate the entire onuse code** (no "run this card's Use" verb), wrapped as `[ [ … ] . _ ]` to turn `-- consumed` into `--`.
- **Spending n charges:** pools only have `^Spend` (one) and `^Restore`. I looped `^Spend` n times. A `n name ^SpendN` (or a negative `^Restore`) would be clearer.
- **Self-destruction:** `^RemoveSelf` on an item mid-Use. Not stated whether that's safe/allowed for items, or what happens to a stack.
- "While holding it": `^Equipped` + `holdable` flag. Not equipped asks for a confirmation rather than blocking (player judges).
- **Ordering:** charges are spent after the cast resolves (so a cancelled cast spends nothing). Fine, but the guide has no pattern for "pay after resolve".

### Tools (26 cards)
- **`tool:` syntax** is only `ABILITY {"Utilize use" DC} …`. Unclear whether ABILITY is `INT`, `"INT"`, or `Intelligence`; I used bare `INT`. Unclear whether the use label should be the full PHB text or a short label. I shortened long ones (e.g. Calligrapher's "Write forgery-proof flourishes").
- **Description parsing hazard:** Disguise Kit, Forgery Kit, Herbalism Kit, Navigator's Tools descriptions *begin with* `Ability: …`, which looks exactly like a `key: value` attribute line. If the parser decides where the description starts by "not a key: line", these will break. I kept the text unchanged (as required) after a blank line. The guide should say how the description boundary is found (blank line? first non-key line?).
- **flags** for tools: none specified in the guide (holdable? none?). Left none.
- **Craft** lists: prose (crafting is downtime + gold + raw materials). No model for it.
- **Cobbler's Tools**: "Advantage on the wearer's next DEX (Acrobatics) check" could be an effect (`roll.before` + `^RemoveSelf`), but the wearer is usually someone else, and the tool card can't create an =E card that isn't in the batch. Prose.
- Tool + skill proficiency synergy (2024 "Advantage if proficient in both") is a general rule. Presumably the engine handles it; not mentioned in the guide.
- Musical instruments / gaming sets are just tools here; no Bard focus etc. (non-Wizard). Fine.

## General

1. **Items needing two windows (worn + attuned)** are the main recurring pain: Amulet, Headband, Bracers, both Cloaks, Ring (6 of 12 magic items). Every one needs an `on`/`delta` state flag and 5–7 near-identical attributes. Suggestions:
   - a combined scope (`active` = equipped and, if `attunable`, attuned) with `onactivate`/`ondeactivate` lifecycle hooks;
   - or document that an attunable item's attuned window *implies* equipped (if that's the model's rule) so `onattune`/`onunattune` alone suffice;
   - and state what `^Equipped`/`^Attuned` read inside the un-hooks.
2. **No intra-card code sharing.** A per-card named quote (`apply: [ … ]`, called by name) would remove most of the duplication in this batch (equipped/attuned pairs, onedit = setup action, action.list = onuse).
3. **Ability-score "becomes N" items** need a floor/override stat component (as AC has `ACFloor`). Delta bookkeeping goes stale when the base changes.
4. **Flat roll modifiers:** no documented way to add +N (not dice) to an open roll. `0 0 N 0 ^AddDice` is my guess.
5. **Item actions in the turn economy:** items have no `time:` and their Use isn't in the action/bonus action lists. Potions (Bonus Action), Bag of Holding (Utilize), wands (Magic action) all want this. Also missing: a verb to run Self's `onuse` (or consume one unit) from an offer.
6. **Spell-carrying items:** `stored: spell` slot API, a "spell is on class list" query, a permanent `^LearnSpell`, override DC/attack for a cast, and whether `^CastAt` skips material components.
7. **Undocumented item basics:** what `container` does, which flags tools/shields take, sub-GP prices, magic-item price convention (I used 2024 DMG rarity prices: uncommon 400, rare 4000, consumables half), whether `setup` runs for items.
8. **Description boundary** with descriptions starting `Word: …` (four tool cards).
9. The guide was otherwise sufficient: stack contracts, guards-in-quotes, pool syntax, offers and the potion/armor patterns were clear enough to write every card without guessing at ops.

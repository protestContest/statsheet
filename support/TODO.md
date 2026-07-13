# TODO

The design for everything below is settled and written up; these are the
implementation tasks, with pointers to the design for details. Sources:

- app design → `support/design.md`
- card authoring, traps, card format → `../card-reader/card authoring.md`
- reader device & link protocol → `../card-reader/DESIGN.md`

## 1. State-shape refactor

The foundation the save file, Magic Initiate, and (partly) scanning build
on. Do this first.

- Features become a *defined + granted* set of instances, like items — no
  more def==instance. → design.md "Features".
- Uniform 4-byte `flags` per instance: version (features, effects),
  quantity + equipped/attuned bits (items), prepared bit (spells). →
  design.md "Data Cards", "Effects", "Inventory".
- Scoped hooks: each hook def carries a scope (`assigned` / `equipped` /
  `attuned` / `prepared`); the runtime registers and unregisters it over
  the window. → design.md "Hooks", "Cards"; authoring guide Part III.
  - Card format + compiler: accept scoped hook keys.
  - Re-author the ~20 attack spells and any worn-window items off the old
    `^Hook`-in-lifecycle idiom onto scope declarations.
- `^Version` trap: push the current instance's version. → design.md
  "Features"; authoring guide trap table.

## 2. Save file

Needs the `flags` + scoped-hook refactor first.

- Format and load sequence per design.md "Data Cards" and "System Limits":
  version byte, compressed non-ROM defs, sparse stat adjustments, per-kind
  active records (name hash, flags, state[]).
- Load restores adjustments, then rebuilds each instance (def via the map,
  flags + state, scoped hooks) with **no lifecycle re-run**. Keep the
  name→def map resident as the definition index.
- Wire up the save/restore path (`SaveStats` is currently stubbed with no
  callers) and the save-on-commit trigger.

## 3. Level Up

→ design.md "Leveling Up", "Hooks" ("levelup"), "UI Architecture" (checklist).

- Checklist view type (a menu whose run items check off and advance) —
  also used by rests.
- "Level Up" action and the "levelup" hook.
- Features gain `level` / `subclass` attributes; add the `Subclass` stat.
- Audit all cards for level-up actions (some are just an alert).
- Move short/long rests onto the checklist pattern too.

## 4. Magic Initiate consolidation

→ design.md "Features". Needs the state-shape refactor + `^Version`.

- One definition, two instances versioned by class-name hash.

## 5. Card scanning

→ design.md "Data Cards"; `../card-reader/DESIGN.md` §7.

- "Scan Card" action + scan dialog: reader-state display, the SCAN / poll
  STATUS / re-wake-on-timeout loop, CRC check + ACK, SLEEP on dismiss;
  then the scanned card in the detail view as a preview with footer
  buttons (define+assign by type / Keep Reference / [B] discards), and
  if-new dedup against the resident definition index.
- Firmware: implement the new `SLEEP` command (0x09) in the reader
  (card-reader repo).

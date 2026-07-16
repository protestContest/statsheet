# TODO

The design for everything below is settled and written up; these are the
implementation tasks, with pointers to the design for details. Sources:

- app design → `support/design.md`
- card binary format → `support/card format.md`
- card authoring, statlang, traps → `support/card authoring.md`
- reader device & link protocol → `../card-reader/DESIGN.md`

## 1. State-shape refactor — DONE

Defined + granted instances, uniform 4-byte `flags`, scoped hooks. Committed.

## 2. Save file — DONE

Version byte, sparse stat adjustments, per-kind active records (name hash,
flags, state), and the non-ROM card-def block — now persisted against the
resident card arena (`SaveCardDefs`/`LoadCardDefs`, `src/save.c`). Load
rebuilds each instance with no lifecycle re-run. Committed + arena wiring.
Audit residue → §8 Save (def block uncompressed, no SRAM marker string,
version-mismatch handling).

## 3. Level Up — mostly done

→ design.md "Leveling Up", "Hooks" ("levelup"), "UI Architecture" (checklist).

- ✓ Checklist view type (`src/views/checklist.c`), reused by rests.
- ✓ "Level Up" action and the "levelup" hook.
- ✓ Features gain `level` / `subclass`; `Subclass` stat added.
- ✓ Short/long rests on the checklist: the built-in Spend Hit Dice and Attune
    steps, and the long-rest recharge-vs-offer split (`action_menu.c`).
- Audit all cards for level-up actions (some are just an alert) — **card
  content** (authored in `res/`, not here).
- `Subclass` is never written yet: a level-up offer should set it (the
  Spellcasting "Change Prepared Spells" pattern) — **card content**.

## 4. Card definitions → resource blocks — DONE (emulator pass pending)

Move every ROM card off hard-coded C structs onto the card binary format, so
ROM and scanned cards share one representation and one loader — the "ROM defs
and scanned cards share one structure" of design.md "Cards" / "Data Cards".
→ card format.md, card authoring.md.

- ✓ Resident card arena + v0 loader + per-kind index + generic accessors
    (`src/card.c`, `inc/card.h`); the save persists non-ROM def blocks (§2).
- ✓ **General card packer** — `PackCards` (`tools/rmake/src/pack_cards.c`):
    reads `=S/=F/=I/=E` card files (comma-scope hook keys, `state:` lists,
    attrs/flags sugar) and emits framed card-format v0 payloads with
    embedded LZSS descriptions (see card format.md "ROM packing"). The
    old 60-byte spell record and `pack_spells.c` are deleted; res/Spells
    sources migrated to `name, scope:` hook syntax.
- ✓ **ROM card sets load through the card layer** — `InitCards` registers
    each kind's packed resource in place (no arena copy, not in the save's
    block list); per-kind ordered access (`NumCardsOfType`/`CardOfTypeAt`)
    and `CardDescription` (embedded-block decompress, covers scanned cards
    too).
- ✓ **Spells migrated** — `Spell`/`SpellHook` are gone; spells are 'S'
    cards read through accessors (`SpellLevel`/`SpellAttrs`/…), hooks
    register from `Card->hooks`, onuse/lifecycle from `CardCode`
    (`spells.c`, `spell_picker.c`, `spellbook_page.c`, `card_detail.c`,
    `effect.c`, `traps.c`).
- ✓ **Features/effects/items migrated** — `res/Features`, `res/Effects`,
    `res/Items` card files author the ROM set (with the §8 behavior fixes
    folded in); `FeatureDef`/`EffectDef`/`ItemDef` and `HookDef`/`StatDef`
    are deleted, instances hold `Card *def`, defs resolve through
    `FindCard`, scope windows register via the shared `RegisterCardHooks`,
    and `SCOPE_*` lives in card.h. Features gained their designed
    `onadd`/`onremove` lifecycle. Grant/inventory seeds are name lists;
    the save stores `def->id` directly.
- ✓ **Duplicate hook entries** — a card may repeat a hook name within one
    scope (a versatile weapon's two `listattacks` grips); the packer,
    format doc, and authoring doc all agree now.
- ✓ Interpreter treats `\n`/`\t`/`\r` as separators (`calc.c`) — authored
    continuation lines join with newlines; previously a latent Assert.

Verified end-to-end on host: the real `card.c` loader compiled against the
real packed archive produces a field-for-field match with the card sources
(286 cards across all four sets — attrs, hook scopes, code, state slots,
descriptions). Note: runtime *behavior* still needs an emulator pass — the
host check proves parsing, not play (Portent still rolls, Bless still
applies, a weapon's attack offers still fire, a save round-trips).

## 5. Magic Initiate consolidation

→ design.md "Features". Needs `^Version`.

- One definition, two instances versioned by class-name hash.

## 6. Card scanning — reader link + scan flow

→ design.md "Data Cards"; `../card-reader/DESIGN.md` §7. The resident-def
foundation (arena, loader, index, save persistence) is §4; this is the
live-scan path on top of it.

- **SIO link driver**: Normal mode 256 kHz, the command set (STATUS / LEN /
  NEXT / CRC / ACK / SCAN / SLEEP), VBlank STATUS poll, burst payload read,
  CRC16 verify, framing recovery (§9). Spec-only until reader hardware is on
  hand.
- **"Scan Card" action + scan dialog**: reader-state display, the SCAN / poll
  STATUS / re-wake-on-timeout loop, CRC + ACK, SLEEP on dismiss; then the
  scanned card in the detail view as a preview with footer buttons
  (define+assign by type / Keep Reference / [B] discards), dedup against the
  resident index via `FindCard`.
- **Firmware**: the `SLEEP` command (0x09) in the reader (card-reader repo).

## 7. Doc coherence fixes — DONE

The 2026-07-13 audit found nine spots of stale text (old `^PickSlots`
signature, pre-scoped-hooks registration prose, The Third Eye's old model,
DESFire capacity numbers, payload-compression wording, a missing "levelup" /
recharge-only "longrest" in card authoring.md Part IV, a spurious quote in
the Fire Bolt example, lifecycle-edge names used as scope names in card
format.md). All fixed in place; the large card is MIFARE Classic 4K ~3.4KB
per `../card-reader/DESIGN.md` (DESFire was rejected there).

## 8. Code ↔ design divergences  (audit 2026-07-13)

Design is the source of truth; each of these is implementation work. Verified
against the code at `refactor` head; everything not listed here checked out
(hook scoping/firing, all 61 traps, roll/attack flows, concentration linkage,
prepared-set union, save order/flags, card-format v0 loader, pages/widgets).

Missing cards — deferred: the current ROM set is scaffolding, and the final
set arrives in the big authoring pass after the §4 migration (author them as
card files then, not C structs now):

- **The Third Eye** (feature + its three effects; only `value_view.c:7`
  remembers it). → design.md "The Third Eye".
- **Spell Mastery.** → design.md "Spell Mastery".
- **Signature Spells.** → design.md "Signature Spells".
- **Nothing answers "levelup" yet** — the hook fires and collects
  (`action_menu.c:458`) but no card registers for it. Card content; folds
  into §3's audit item and the authoring pass.

Behavior fixes:

- ✓ **"Change Prepared Spells"** — Spellcasting's longrest now leaves the
  offer after clearing the nine counters (`res/Features/spellcasting.txt`).
- ✓ **Feature onadd/onremove** — grant runs onadd, revoke runs onremove
  (`feature.c`); restore still runs neither.
- ✓ **Expert Divination** — rows limited to levels with an expended slot
  below the cast's level (zero totals hide), and the dialog is silently
  skipped when nothing qualifies (`res/Features/expert-divination.txt`).
- ✓ **Scholar** — clears only its previous claim (the `ScholarSkill` slot,
  now read and seeded to the sheet's `InvestigationExp`), never another
  source's expertise (`res/Features/scholar.txt`).
- ~~**No result-state "Roll"**~~ — resolved in the code's favor (decision
  2026-07-16): typed rolls end at their verdict; reroll is offered only on
  player-initiated generic rolls, re-rolling in place with postroll only.
  Design amended ("The roll dialog").

Save (decision 2026-07-13: normal SRAM chip only, single save version — no
version migration; a mismatched version reading as "no save" is accepted):

- **Scanned card-def block is saved uncompressed** — `SaveCardDefs`
  (`save.c:215`) writes payload blocks verbatim; design ("Data Cards",
  "System Limits") specifies "compressed as a block" and budgets ~28KB /
  30-70 cards on that basis.
- **No SRAM marker string** — nothing in the repo declares `SRAM_V…`, which
  is how carts/emulators detect the normal-SRAM chip we've settled on; add
  the marker (one kept string in ROM).
- **Checkpoint autosave** (decision 2026-07-16) — save on completing a
  rest, completing a Level Up, and committing a scan, alongside the
  action menu's manual Save entry (now canonized in design.md "Data
  Cards" / "UI Architecture"). The rest/levelup checkpoints need the
  SaveStats calls wired in.

Smaller divergences — all resolved 2026-07-16 by amending the design to the
code's behavior:

- ~~Stats page curated 48-stat list~~ — canonized: the curated list is the
  player-facing correction surface; internals (flags, counters,
  intermediates) stay off-page, card-maintained (design "Stats").
- ~~Title bar drawn by each page via DrawPageShell~~ — canonized (design
  "UI Architecture").
- ~~Action menu "Save" entry~~ — canonized as the manual commit point,
  joined by checkpoint autosave (see Save list above).
- ~~"Add Effect" always adds version 0~~ — canonized: manual adds are
  singletons, one manual instance per name; coexistence is for
  card-sourced adds, and same-label offer collapse means nothing
  mechanical is lost (design "Effects").
- ~~`GetDescription` serves ROM resources only~~ — resolved: `CardDescription`
  (`card.c`) decompresses a card's embedded description block, ROM or
  scanned, under the same fetch-show-free contract.

## 9. Card-notes engine work  (design 2026-07-16)

Engine additions from the authored-card review (`support/Card Notes.md`),
now settled in the design; the per-card content fixes stay listed in Card
Notes.md for the authoring pass, and most become authorable once these
land.

- **Dependent effects** — `^AddDependent` (instance versioned by the
  adding instance's identity), recursive one-way removal cascade, re-add
  of an existing instance is a no-op (state survives — was replace),
  effects-page same-name collapse with a per-source menu (row widgets
  bind to the oldest live instance), optional effect `onuse` surfaced as
  a Use menu entry, and Add Effect opening the row menu when the chosen
  effect is already active.
  → design.md "Effects" / "Dependent effects".
- **Roll context variables** — the flows park `CurSkill` / `CurSave` /
  `CurDamageType` / `ConcSave`; riders read via `^Var`.
  → design.md "Roll context".
- **Group source stamping** — optional 4th group element; `^AddGroup`,
  `^DamageRoll`, `^SpellAttack` stamp the current entity; the results
  grid labels results by group source. → design.md "Rolling Dice".
- **`^PickSpell` filter** — `{minLevel maxLevel school attrs known}`,
  0 = unfiltered. → card authoring.md Part V.
- **Counter stats** — `SpeedZeroed` folded into Speed's formula,
  `CantSpeak` plus the V-attr cast reminder in the cast flow,
  `WornArmor`/`WieldingShield` (authored on armor/shield cards).
  → design.md "Effects", "The Spellbook".
- **"levelup" silent work** — collection tolerates empty returns like
  "longrest" (`action_menu.c`). → design.md "Hooks".

Rejected on purpose, recorded in design.md "Design Boundaries": stat
filter hooks, item versions / generic scrolls & wands, compound hook
scopes (worn+attuned = scope to one window, check the other predicate),
advantage attribution.

Deferred (2026-07-16): an `onreadd` lifecycle edge (re-add of an active
effect runs card code — "each time you receive it, you gain 1 Exhaustion
level") — no corpus card adds Exhaustion programmatically (the 2024
sources are DM-announced hazards), so re-add stays a plain no-op and
ranks adjust through the row's Use menu. Revisit if a cumulative card
ever needs the automatic path.

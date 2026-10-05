# TODO

- **Implement the unified instance model** (designed 2026-07-27;
  design.md "Cards" — "The instance model", "Features", "Effects",
  "Inventory" Quantity, "Magic Initiate", authoring `^SetVersion` /
  `^Choose` / item-flags rows). Every assigned card of every kind
  becomes one instance shape {Name, Version, Source, ID, view, state,
  flags}:
  - One monotonic per-character instance-ID counter shared by all four
    kinds (items' `nextEntryId` generalizes; 0 stays the sentinel),
    persisted with the save. Save format bump (v8), no-migration
    refusal as established.
  - Source = parent instance ID everywhere: features/effects/spells
    the grantor (0 = player/system), items the container (`containedIn`
    renames/rekeys to the shared field). The `def->id ^ version`
    source formula dies; `FeatureSourceId`/`CurrentSourceId` return
    the instance ID; `RemoveEffectsBySource`/`ForgetSpellsBySource`/
    `RevokeBySource` and effect version-stamp sites rekey to IDs.
  - One cascade rule: unassigning an instance unassigns everything
    whose Source points at it, recursively — replaces the per-kind
    cascade code; items participate (container drop) but gear keeps
    no grantor tag (unchanged ruling).
  - Spells become instances (unique by NAME — relearning is a no-op):
    id + source + state + prepared flag; SpellLearnedBy rekeys; the
    learned set/prepared union machinery keeps its semantics.
  - Effects: behavior wrt versions/sources unchanged (version stays
    provenance by convention, multi-instance per source), but gain
    ID + Source fields, and the NEW single-reactor rule: among a
    same-(name, version) group only the oldest live instance's hooks
    fire (matching the widget-binding rule); reaction transfers on
    removal. Lifecycle expressions stay per-instance.
  - Items: `quantity` field dies — `countable` joins the def flags
    vocabulary (packer word, bit 8) and a countable def's count is
    state slot 0; migrate the res countable cards (add the flag +
    ensure no other state) and item.c's stacking/decrement paths.
    Instance flags stay equipped/attuned/open.
  - `^SetVersion` (`version --`): re-version the current instance,
    alert + refuse on (name, version) collision. Registry + lint
    (1, {0}).
  - `^Choose` gains a `disabled` parallel-list arg (contract becomes
    `title info labels disabled current -- index`); migrate existing
    callers with a 0; lint (5, {1}).
  - Magic Initiate: new FIRST setup row "Spell List" (`^Choose` over
    the three lists, taken versions disabled via `^Granted`, action
    clears claim slots on change then `^SetVersion`); grantors stop
    supplying versions.
  - Versatile: the hardcoded 12-row menu collapses to
    `^ChooseFeat "Origin Feats"` + plain `^GrantFeature`; the granted
    feat's setup rows (MI's Spell List) append via the observer.
    Sage-style background grants may keep `^GrantFeatureVersion`
    (fixed by the book) — verify they collide correctly with a
    Versatile-taken MI of the same list (uniqueness refusal).
  - `^ChooseFeat`: repeatable-with-version-row feats list enabled
    while any version remains untaken (the version row's disabling
    is the real gate).

- **Implement the stubbed General Feats** (2026-07-24): the
  res/Features/General-Feats tree is largely prose-only stubs. Sweep
  all 43: every non-flavor rule reaches the player through code per the
  reminder rule (design.md "Cards") — implement (deltas, hooks, setup
  rows for choices like ASI's bumps or Resilient's save proficiency),
  remind (`^Alert` at the relevant hook), or gate (`^Confirm`), in that
  preference order. `featoffers:` prerequisites landed 2026-07-27;
  missing-flag approximations (armor training, Spellcasting) are
  commented in-card and need flag stats to enforce.

- **Feat engine gaps** (from the 2026-07-27 General-Feats
  implementation; each approximation is commented in-card):
  - Proficiency-flag namespace beyond skills/saves: armor
    (light/medium/heavy/shield), weapons (martial), tools (Cook's
    Utensils, Poisoner's Kit). Blocks the grants in lightly-armored,
    moderately-armored, martial-weapon-training, heavily-armored, chef,
    poisoner — and would let the `featoffers:` armor prereqs enforce.
  - Armor modeling: medium-armor Dex cap (AC is `10 + ModDEX` today —
    medium-armor-master has nothing to raise), armor weight category
    (speedy's "unless Heavy armor", heavy-armor-master's gate), a
    shield AC-bonus stat (shield-master's Interpose hardcodes +2).
  - Hit-die spend path for card code (durable's Speedy Recovery heals
    but can only alert "mark one Hit Die spent"): a HitDiceUsed
    counter + spend trap, or exposing the short-rest spend flow.
  - Damage-die floor trap (elemental-adept's "treat 1s as 2s").
  - Per-feat spellcasting-ability retargeting: shadow-touched /
    telepathic / telekinetic / spell-sniper / ritual-caster free casts
    and DCs fall back to the sheet's spell mod; "the ability increased
    by this feat" can't drive them.
  - Ritual-book abstraction (ritual-caster): a growing, off-list,
    non-prepared ritual list; the current fixed 2-slot claim through
    `preparedspells` also leaks slot-cast offers.

- **Magic Initiate same-spell offer collapse** (noted 2026-07-27,
  pre-existing edge): two MI instances whose lists both carry the same
  claimed level-1 spell (e.g. Detect Magic on Cleric and Wizard) emit
  same-label "Magic Initiate" castoffers on that spell, and the offer
  engine's same-label collapse hides the second free cast. Needs a
  per-instance label story (or a collapse exemption) — rare enough to
  defer.

- **Testing.md refresh**: the A0/D sections are stale against the new
  creation rail and checklist flow (implemented 2026-07-24), and now
  the 2026-07-27 engine redesigns (ambient roll, predamage marks, aux
  scratch, instance model when it lands).

- **Playtesting notes (2026-10-05)**:
  - **Spellbook filter:** a "Show Prepared" / "Show All" Start-menu extra on the
    spellbook page, toggling which spells `RebuildVisible` keeps
    (`src/views/spellbook_page.c`). The design already calls for it; it was never
    built.
  - **Idle sleep:** after 2 minutes with no input, force-blank the display, silence
    sound, and Stop (`SleepUntil` in `src/kit/input.c`, currently unused); any
    button wakes, and the screen redraws. The timer doesn't run while an info dialog
    (card detail, alert text) is open, since the player may be reading. Check on a
    real GBA SP whether the backlight goes dark in Stop.
  - Model-side notes (Forget a spell, Portent's single button, level-up info rows)
    are in support/model.md.

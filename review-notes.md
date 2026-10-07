# Review notes

Decisions made while you were away, for you to check. Newest last.

## Stage 8 (casting)

- **Stage 8 deletes only the casting traps.** The spell pickers (`^ChooseSpells`,
  `^PrepareSpell`, `^SwapSpell`, `^PreparedList`, `^PickSpell`, `^PickLevel`) stay until
  stage 9, because their replacement (the new `^Choose`) arrives there. The plan's
  stage 8 "Deleted" list still names them; I'll move them to stage 9.
- **`res/Cards.txt` packs every card the current engine runs,** not only the test
  subset: 672 of 728 files. It shrinks as stages break more cards. The plan says "the
  test subset"; this is the same rule, just generous.
- **A card's cast method fixes its level only when it pays,** so `cast.before` sees the
  spell's own level for card methods (Magic Initiate, a wand). Slot rows pass their
  real level.
- **Ritual casting:** the built-in Ritual row appears only for a prepared ritual spell;
  Ritual Adept's card offers rituals from the book that aren't prepared. The model's
  "Other spell flows" table said the built-in covers book rituals "prepared or not",
  which is the wizard's rule, not everyone's.
- **`material` and the M flag** (relayed by Statpack as your decision): `material` holds
  every material component's text, and the packer sets M from it. The gate confirms
  "Requires …" only when the text prices the component in GP; other components show
  only on the card. Our packer still accepts an `M` written in `flags` (harmless).

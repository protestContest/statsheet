# Card tests

Manual scenarios for the cards in `res/`, one per card with statlang code, each
exercising all of that card's code. They build on the engine scenarios and fixtures
in `../Testing.md` (Fresh Wizard, Level N Wizard, Learn Spell, Add Effect/Item/Feature).

- [metadata.md](metadata.md): the non-code keys the game acts on (spell flags and
  components, item flags and gear data, pools' refill periods, levels, policies…),
  each exercised through one card.
- [features-1.md](features-1.md), [features-2.md](features-2.md): class, subclasses,
  backgrounds, species, feats and boons.
- [effects-items.md](effects-items.md): shared effects and items.
- [spells-1.md](spells-1.md) to [spells-4.md](spells-4.md): spells, alphabetically.

Each file ends with the card issues found while writing it; those go to the card
owner (Statpack).

# TODO

Work on the model migration is tracked in `support/plan.md`, crashes in `BUGS.md`, open
model questions in `support/model.md` "Open items", and missing cards in
`support/missing cards.md`. This file holds what fits none of those.

- **Quit to menu.** Switching characters means rebooting; the splash flow runs once. An
  in-game "quit to menu" needs every live instance torn down.
- **Boot time.** Time the splash-to-menu init (cards, stats, card-def pool) on a real
  device before optimizing.
- **Splash art.** Re-export `wiz.gif` with a truly transparent background, so the
  bit-15 transparency skip gets exercised.
- **Write station.** The physical-card write station is open hardware work
  (`hardware/DESIGN.md`).
- **Small engine ideas, no card needs them yet:** a hook when a spell is learned; a
  random-table helper.

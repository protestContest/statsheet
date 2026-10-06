# Statlang

Statlang is the stack language for stat formulas, card code (lifecycle edges, verbs,
hooks, offer actions) and widget rows. This is the implementer's reference: the
language, and the interface between the interpreter (`src/calc.c`, `inc/calc.h`) and
the host.

- Author-facing reference, with the trap and hook catalogs: `support/card authoring.md`,
  Part II (§B the language, §F context keys, §G hooks, §H traps).
- Flows, contexts and Self: `support/model.md` ("Context", "Execution rules",
  "Verb index").

Source and bytecode are nearly the same encoding: ops are single characters, and the
interpreter parses numbers, names and strings directly, so a NUL-terminated C string
is an executable expression (NUL is the halt op).

## Values

Every value is an i32. There is no runtime typing: a value may be a number, a string
hash, a quote address, a list id, an instance id or a display-string address, and ops
trust the code to know which. String hashes use the full 32-bit range, so they can be
negative: test "is set" with `0 = 0 =`, not `0 >`.

## Elements

| Element | Pushes |
|---|---|
| `12` | a non-negative decimal literal. Digits accumulate unsigned, so a packed hash literal above 2³¹ wraps to its negative i32. Negatives are computed (`0 5 -`) |
| `Name` | a letter followed by letters and digits: the stat's value, through `CalcFetch` (see "The host interface") |
| `"text"` | the string's hash, interning the text (see "Strings") |
| `^Name` | nothing itself: calls the host trap named `Name`, which works on the stack |
| `'xx` | a **reference** to symbol-table entry xx: behaves exactly like the trap, stat or string it names (see "References") |
| `[ … ]` | the quote's address, without running it (see "Quotes") |
| `{ … }` | a new list's id (see "Lists") |

Lexical rules:
- Space, newline, tab and CR are separators. Card attributes join continuation lines
  with newlines.
- A string runs to the next `"`; there are no escapes.
- Bracket matching (`[`, `]`, `$`) scans raw bytes and does not skip strings, so a
  string inside a quote must not contain `[` or `]`.
- A reference is always `'` plus exactly two characters, so it needs no separator.

## References

The ROM's symbol table (`res/symbols.txt`; "card format.md", "The symbol table")
numbers every trap, stat and string known at build time. Packed code names them by index: `'` followed by two
characters from `A–Z a–z 0–9 + /` (index = 64 × first + second, up to 4,096). The
interpreter looks the entry up and does what the named token would:

| Entry | Same as |
|---|---|
| trap | `^Name`: calls the trap |
| stat | `Name`: pushes the stat's value |
| string | `"text"`: pushes the hash; the text comes from the table |

References exist to make packed cards small; source files never contain them. Packed
code stays printable, and a disassembler turns each reference back into its name. The
long forms always work too, for scanned homebrew, C-authored code and debugging.

## Ops

Stack effects use `--` between before and after; top of stack is on the right.

| Op | Effect | Description |
|---|---|---|
| `+` `-` `*` | `a b -- c` | add, subtract, multiply |
| `/` `%` | `a b -- c` | integer divide, remainder (C semantics; no zero check) |
| `&` `\|` | `a b -- c` | bitwise and, or |
| `~` | `a -- ~a` | bitwise not. There is no logical not: use `0 =` |
| `=` `<` `>` | `a b -- 0/1` | equal, less than, greater than (signed) |
| `:` | `a -- a a` | dup |
| `_` | `a --` | drop |
| `\` | `a b -- b a` | swap |
| `;` | `a b c -- b c a` | rotate the third value to the top |
| `(` | `a --` | move the top value to the aux stack |
| `)` | `-- a` | move the top aux value back |
| `[` | `-- quote` | push the quote's address and skip past the matching `]` |
| `]` | | end of a quote: return (see "Quotes") |
| `.` | `quote --` | call |
| `?` | `cond quote --` | guard: when cond is nonzero, jump into the quote (see "Guards") |
| `$` | | restart the enclosing quote (see "Recursion") |
| `{` | | open a list: record the stack depth |
| `}` | `… -- list` | close a list: collect everything above the recorded depth into a new list |
| `#` | `list -- n` | list length |
| `@` | `list i -- value` | fetch an element |
| `!` | `list i value --` | store into an existing element |
| `"` | `-- hash` | string literal (see "Elements") |
| `^` | | trap (see "Elements") |
| NUL | | halt |

Ops act only on the interpreter's own data (stacks, quotes, lists). Everything else,
including stat writes (`value "Name" ^SetStat`), is a trap.

## Quotes

A quote is an address into resident code. `[` pushes it; `.` calls it, pushing a
return frame; `]` returns to the top frame. A `]` with no frame left ends the
evaluation (it jumps to the halt).

A `.` immediately followed by `]` pushes no frame (a tail call): the callee's `]`
returns straight to the caller's caller, which is what the skipped `]` would have done.

Quotes don't capture anything. Code that needs more than its stack arguments reads
stats, Self and the context (see "Context").

Quote addresses stay valid while their code is resident (ROM, or a loaded card). They
can be handed to the host (an offer's action, a widget binding, a pool's `max`), but
never saved.

## Guards

`cond quote ?` pops both; when cond is nonzero it jumps into the quote **without
pushing a frame**. The quote's `]` therefore returns from the *current* call: inside a
called quote it returns to that quote's caller, and at the top level it ends the
evaluation. This is the abandon: a guard's body runs and the rest of the current call
is skipped.

- A guard nested in a guard's body abandons the same call.
- To abandon less than the whole attribute, wrap the guard in a quote and call it:
  `[ : 0 < [ _ 0 ] ? ] .` clamps at 0 and continues after the `.`.
- Each guard body is an exit of the call, so it must leave the call's outputs itself.

## Recursion

There is no loop op. `$` jumps to just after the `[` of the lexically enclosing quote,
found at run time by scanning back from the `$` and balancing brackets between. It is
a jump, not a call: the call stack is untouched, so a `$` loop runs in constant depth,
and a guard in the loop body abandons to the quote's original caller. Inside a guard's
body, the enclosing quote is the guard's quote.

A `$` must sit inside a quote; at the top level there is no `[` to find (the linter
rejects it). Most loops should use the loop traps instead (see "Loops").

## The aux stack

A second value stack, per evaluation, for values that must survive a computation
without sitting on top of the data stack: `(` parks the top value, `)` brings it back.
It is LIFO, so one aux stack composes across nested calls as long as each quote pops
only what it pushed. The evaluation sites assert the aux stack is empty when `Eval`
returns, so every path, guard exits included, must leave it as it found it.

## Lists

`{` records the current stack depth; `}` collects every value above that depth into a
new list and pushes its id. A list holds whatever the code between the braces pushes,
whatever ops or calls did the pushing:

- `{ [ Level 4 < [ "INT" ] ? ] . "WIS" }` adds `"INT"` only when Level < 4.
- `( { ) … }` puts a value parked before the `{` into the list.
- Code between the braces must not pop below the recorded depth.

Lists nest (an element can be another list's id); at most 16 `{` can be open at once. `#` reads the
length, `@` an element, `!` stores into an existing element; `@` and `!` assert the id
and index are in range. `!` can't change a list's shape: growing or reshaping goes
through traps, which keep invariants between related lists (a roll's groups and dice).

Lists live in the evaluation's arena (see "Arenas"); an id is an index into its list
table. Id 0 is never a list: protocols read a 0 on the stack as "no list" (a dismissed
picker, a cancelled action). Never store a list id in a stat. `^SetState` copies a
list into the instance's plain slot.

## Strings

`"text"` pushes the 32-bit hash of the text. The text itself lives wherever its bytes
are resident (ROM resource, card data, a C literal), and a global interned-string map
resolves hash to text (`GetString`; an unknown hash displays as a `#XXXXXXXX`
placeholder and is logged). A string value is stable across ROM, cards and saves,
compares with `=`, and can be stored in a stat or state slot.

Strings are interned three ways: the packer collects stat-formula literals into the
ROM string pool; card loading interns every literal in card code; and `"` interns its
text when it executes (a known string costs nothing, a new one is copied).

**`^Format`** builds text at run time: `args… fmt ^Format -- string`. The format
string takes `%d` (number), `%+d` (signed number, "+3") and `%s` (string hash);
arguments fill placeholders in push order. The result is a **string hash** like any
other: the formatted text is registered under its hash in the evaluation's arena and
is resolvable as long as the arena lives. A format with no placeholders returns its
own hash.
`^Alert` and `^Confirm` share the formatter.

## Loops

`list quote ^Each`, `n quote ^Times` and `list quote ^Filter -- list'` are traps, not
ops (guide §H.12). Each iteration calls the quote on the caller's stacks (value, aux and
open list marks), so a body can push into a list opened outside the loop (guide §B.4).
The quote's `]`, or a guard abandon inside it, ends only that iteration.

## The host interface

The interpreter doesn't know what symbols or traps mean.

- **Symbols** resolve through the host's `CalcFetch(hash)`. The stat module implements
  it over the stat table (value plus adjustment). There are **no variables**: a bare
  symbol is always a stat, and an unknown one is a hard error. This keeps
  `ScanSymbols` exact: every name an expression mentions is a real stat dependency.
- **Traps** dispatch by name hash through the registry (`DoTrap` in `src/traps.c`);
  an unknown trap is an error. Each trap pops its arguments and pushes its results.
  The trap vocabulary is exactly what card code can do to the game.
- **Working memory** is the stack and the aux stack. Ambient facts come from the
  context; durable memory is instance state and stats, both through traps.

### Evaluation protocol

| Step | Call |
|---|---|
| Create a state attached to the open flow's arena, or a private one when no flow is open | `InitCalcState` |
| Create a state with a private arena regardless (stat formulas, widget bindings, row building) | `InitPrivateCalcState` |
| Hand in a list (ownership transfer: don't use the vec afterwards). Nested lists go children first, parents holding their ids | `AddList` |
| Push arguments, set `pc`, run | `Eval` |
| Read results off the stack. Where a contract allows several shapes, depth signals which | |
| Take a list back without copying | `ClaimList` |
| Read or replace a list (after a trap grows it) | `GetList`, `SetList` |
| Give the arena a string to free | `OwnString` |
| Detach; free the arena if private | `FreeContext` |

`EvalQuote` and `EvalQuote2` run a binding quote in a private arena and return its one
or two values. `CurrentEvalCode` returns the start of the innermost running `Eval`, for
crash diagnostics. `ScanSymbols` calls back for every symbol in an expression, inside
quotes too, skipping strings and trap names.

Fixed limits per state: value, aux and call stacks of 256 each, 16 open lists.

## Context

The context answers "where did this come from, and under what circumstances?"
(model.md "Context"). The interpreter itself has no context; it is host state reached
through traps.

- **Flows open contexts.** A context is a chain of frames, each holding a few
  **fixed keys** (Kind, Ability, Skill, DC, Spell, CastLevel, Source, …; guide §F.2).
  A cast opens a frame; a roll inside it opens a child; an attack's damage roll is a
  child of the attack.
- **`key ^Context -- value`** reads up the chain from the innermost frame; an unset
  key reads 0 (not an error, unlike a symbol).
- **Self frames.** When the engine runs code on behalf of an instance (a hook, an
  offer's action, a lifecycle edge, a Use, a turn event) it pushes a frame with Self =
  that instance. `^Self` reads it. The state, variant, pool and equip traps act on
  Self; grants and `^AddDependent` stamp Source = Self; a roll opened records Self as
  its Source.
- **Cards don't write arbitrary fields.** Flows set fields when they open. Cards write
  only:
  - **marks:** `key ^SetApplied` sets a set-only field on the innermost open roll or
    cast, and `key ^Applied -- 0/1` reads it; marks end with that frame and are never
    saved;
  - **shared-question answers** (`question ^Ask`, guide §G.3).
- **Capture and replay.** `^CaptureContext -- {key value …}` returns the **enclosing
  cast's** scalar fields (Spell, CastLevel, Source), never a roll's or an attack's, as
  a flat list a card stores in a plain slot. `list quote ^WithContext` pushes that
  frame onto the current chain and calls the quote on the same stacks; a roll the
  quote opens is innermost, so lookups find the roll, then the replayed frame, then
  the running flow. Captured frames hold scalars only, so they can be saved.

### Arenas

Each evaluation has an **arena**: its list table and its display-string store.

- **Private:** created with the evaluation and freed by `FreeContext`. Stat formulas
  and widget bindings always use one, as does any evaluation outside a flow.
- **Shared through the open flow:** while a flow is open, every evaluation inside it
  (hook callbacks, offer actions, continuations) attaches to the flow's arena. Nested
  flows join the arena in effect rather than opening another, so there is one arena
  per flow chain, freed when the outermost flow closes.

List ids and formatted strings are valid for the arena that issued them: the evaluation,
or the open flow. A hook fire hands the flow's lists to each callback once, and each
callback sees its predecessors' changes. Never keep an id or a display-string address
past its arena; store values (a list's contents through `^SetState`, a hash, a number).

## Contexts of use

| Code | Self | Flow context | Arena | Contract |
|---|---|---|---|---|
| Stat formulas (`res/Stats.txt`) | none | none | private | a pure function of stats: symbols and ops only. Leaves exactly one value. References become dependencies at pack time; missing and circular ones are rejected |
| Widget rows (`viewdef`) and their binding quotes | the row's instance | none | private | the row leaves its widgets on the stack; a binding returns the values its widget takes (guide §H.14), evaluated per draw |
| Lifecycle code (`onadd`, `onremove`, `onequip`, `onunequip`, `onattune`, `onunattune`) and verbs (`onuse`, `onedit`) | the instance | the flow that triggered it, if any | the flow's, else private | guide §C.2 |
| `prereq` | none: it checks a definition | not used | private | `-- 0/1` |
| Hooks | the hook's instance | the hook's flow | the flow's | per hook (guide §G). Callbacks run oldest instance first; an instance being removed gets none (model.md "Execution rules") |
| Offer actions | the offer's owner: the Self of the hook that answered | the flow where it's picked, if any | the flow's, else private | per list hook (guide §E.2, §G) |

## Packing

The resource packer (`tools/rmake`) builds the symbol table first, then packs stat
formulas and card code against it: code is minified, and every trap, stat and string
in the table becomes a reference ("card format.md", "Code"). Each formula's stat
references become its dependency list. Strings outside the table stay quoted and are
interned at load. C-authored expressions run as plain source.

## The stack linter

`tools/lintcards.py` runs on every build (non-fatal; `make lint` is strict). It
simulates each code attribute against a per-(card kind, key) contract of inputs and
allowed net effects, along every path: the fall-through and every guard body (each an
exit of the enclosing call). A `.` on a quote literal is inlined; quote addresses are
traced through `: \ ; ( )`. Aux depth must return to 0 at every exit; a `$` must sit
inside a quote and see the same depth as its loop head. Offer and option actions are
linted against their own contracts. It flags underflow, leaked or missing values,
inconsistent branch depths and growing loops. Code with an unknown trap, a dynamic
`.`, or `^Alert`/`^Format` without a literal format string is skipped, not guessed. The
trap arity table lives in the script; keep it current when adding traps.

## Implementation status

The current code still differs from the above:

- **Context.** `Context` in `inc/calc.h` is one flat object per flow chain: the
  arena, one mark set, and typed fields (`curSkill`, `curSave`, `curAttack`,
  `curDamageType`, `rollSource`) that C flows park (`ParkCur*`, `StampRollSource`)
  and `^CurSkill`, `^CurSave`, `^CurAttack`, `^CurDamageType`, `^RollSource` read.
  There are no frames, and no `^Context`, `^Self`, `^CaptureContext` or
  `^WithContext`.
- **Marks** live in that one set and last until the outermost flow closes, not the
  innermost roll or cast.
- **Self** is two globals: the current entity (state traps, `^AddDependent`, roll
  sources) and the hook owner (`curOwner` in `src/hooks.c`). State traps are still
  `^State` and `^Variant`.
- **Loops:** `^Each`, `^Times` and `^Filter` aren't implemented.
- **`^Format`** still pushes the text's address rather than a hash, so a formatted
  offer label doesn't work yet (`src/views/offers.c` reads labels as hashes).
- **Linter:** its contracts and arity table use today's hook and trap names.
- **Comments** in `inc/calc.h`, `src/calc.c`, `src/traps.c` and `tools/lintcards.py`
  still point to design.md and to this document's old "Flow contexts" section.

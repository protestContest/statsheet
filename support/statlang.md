# Statlang

Statlang is a stack-based expression language. It's used for stat calculations, feature views and activations, hook callbacks, and the code carried on data cards. Source text and bytecode are nearly the same encoding: ops are single characters, and the interpreter parses numbers, names, and strings directly, so a C string is an executable expression (its NUL terminator is the halt op).

Every value is an i32. There is no runtime typing — a value may be a number, a string hash, a quote address, or a list ID, and ops trust the code to know which is which.

## Elements

- **Numbers**: non-negative decimal literals, pushed as-is. Negative values are computed (`0 5 -`).
- **Symbols**: a letter followed by letters/digits. Pushes the symbol's value (for a stat, its calculated value plus adjustment), resolved by name hash through the host.
- **Strings**: `"..."` pushes the string's 32-bit hash. The string's text lives wherever its bytes are resident (a ROM resource, card data, a C literal); hosts resolve hash → text through a global interned-string map (see design.md "Strings"). A string value is stable across ROM and cards, can be compared with `=`, and can be stored in a stat.
- **Traps**: `^Name` calls a host-provided function, which operates on the stack. Traps are how expressions affect the host environment: updating stats, building views, showing dialogs, starting rolls.
- **Quotes**: `[ ... ]` pushes the address of the quoted code and skips past it. See "Quotes".
- **Lists**: `{ ... }` evaluates each item and collects the values into a new list, pushing its ID. See "Lists".

## Ops

Stack effects use `--` between before and after; top of stack is on the right.

| Op  | Effect | Description |
|-----|--------|-------------|
| `+` | a b -- a+b | add |
| `-` | a b -- a-b | subtract |
| `*` | a b -- a*b | multiply |
| `/` | a b -- a/b | integer divide |
| `%` | a b -- a%b | remainder |
| `&` | a b -- a&b | bitwise and |
| `\|` | a b -- a\|b | bitwise or |
| `~` | a -- ~a | bitwise not |
| `=` | a b -- a==b | 1 if equal, else 0 |
| `<` | a b -- a<b | 1 if a less than b, else 0 |
| `>` | a b -- a>b | 1 if a greater than b, else 0 |
| `:` | a -- a a | dup |
| `_` | a -- | drop |
| `\` | a b -- b a | swap |
| `;` | a b c -- b c a | rotate: third value to top |
| `(` | a -- | push a onto the auxiliary stack |
| `)` | -- a | pop the auxiliary stack onto the value stack |
| `?` | cond quote -- | guard: when cond is nonzero, execute the quote and abandon the rest of the current call |
| `[` | -- quote | begin a quote: push its address, skip to after the matching `]` |
| `]` | | end a quote: return to the caller, or to the end of the expression |
| `.` | quote -- | call a quote; control resumes here when it completes |
| `$` | -- | recurse: reset the PC to the start of the enclosing quote (found by scanning back for its `[`); a jump, not a call |
| `#` | list -- len | list length |
| `@` | list i -- val | fetch list element |
| `!` | list i val -- | set list element |
| `{` | | begin a list |
| `}` | ... -- list | end a list: collect the values evaluated since `{` into a new list, push its ID |
| space | | no-op (separator) |
| NUL | | halt |

`@` and `!` assert that the list ID and index are in range. `!` can only set an existing slot — it can't change a list's shape — so reshaping is only possible through traps, which can keep invariants between related lists (e.g. a roll spec and its results).

Note that `!` does not store stats. Stat writes go through a trap (`0 "Inspiration" ^Set`), keeping the split: ops act on the interpreter's own data (stack, quotes, lists), traps act on the host environment.

## Quotes

A quote is an address into the code. `[` pushes it; `.` calls it; `]` returns. A `]` with an empty call stack skips to the end of the expression — this is what gives the guard its abandon semantics: `cond [ ... ] ?` executes the quote when cond is nonzero, and the quote's `]` then abandons whatever followed the `?`.

Quotes don't capture their environment. Code that needs context beyond its stack arguments must reach it through the symbol namespace — a variable in the enclosing context (see "Variables"), or a stat.

Quote addresses are ordinary stack values and stay valid as long as their code is resident (ROM, or a loaded card). They can be handed to the host — a hook callback returns an action as a quote — but should not be persisted.

## Recursion and the auxiliary stack

There is no loop op; iteration is recursion. `$` resets the program counter to the start of the enclosing quote — at run time the interpreter scans back from the `$` for the matching `[`, balancing any nested brackets between. It is a jump, not a call: the call stack is untouched, so a `$` loop runs in constant call-stack depth, and a guard (`cond [ ... ] ?`) still abandons to the quote's *original* caller rather than to a `$` iteration. A `$` must sit inside a quote — one at the top level of an expression has no `[` to return to (the linter rejects it).

A quote's stack arguments and its own loop bookkeeping compete for the top of the value stack. The **auxiliary stack** is a second value stack that gives a place to park values off the data stack for the duration of a call: `(` moves the top of the value stack onto it, `)` moves it back. It is per-evaluation and LIFO — the same lifetime as the value stack, never persisted. Because nesting is LIFO, one aux stack composes across nested calls as long as each quote pops only what it pushed. Stashing bookkeeping there is what lets a quote body run with arbitrary stack arguments beneath it — so a control combinator like `times` (run a quote N times) can be defined in Statlang itself, with no variables.

## Lists

`{ ... }` evaluates its items and collects them into a vec. The vec's address is stored in the evaluation context's list table, and the list's ID — its index in that table — is pushed. Lists nest: an element can be another list's ID. Because access goes through the table, a list can grow (via a reshaping trap) without invalidating IDs already on the stack.

Lists are transient. IDs are meaningful only within the evaluation context that issued them: never store one in a stat.

## Evaluation contexts

Code runs in a calc state (value stack, auxiliary stack, call stack, program counter) paired with an evaluation context holding the list table. The host protocol for one evaluation:

1. Create the state and context.
2. Pass in any list arguments with `AddList`, children first, parents referencing their IDs. Adding is an ownership transfer: the host must not use those vec addresses afterwards.
3. Push the arguments and run `Eval`.
4. Read results off the stack. When callers accept results of different shapes, the shape is signaled by stack depth.
5. Take lists back with `ClaimList`, which removes a list from the table without copying; nested lists are claimed recursively, replacing child IDs with the claimed children's addresses.
6. Destroy the context (`FreeContext`), which frees every list still in the table — `{}` temporaries, and any node orphaned when code replaced it in a parent list — and every string in the context's strings arena (display strings built by `^Format`; see design.md "Strings").

When consecutive evaluations share data (a hook firing several callbacks), the host claims the lists after each run and re-adds them to the next context: a move, not a copy — only nested IDs are rewritten — so each callback sees its predecessors' mutations.

## Flow contexts and variables

The context is a real object — list table, strings arena, and a variable table — with two scopes:

- **Eval-private** (the default, as today): created per evaluation, freed with it. Stat calculations and widget bindings always use this scope.
- **Flow-shared**: a flow (the roll dialog's entries, C or trap) opens a context; every hook callback and action evaluation inside it attaches to that context. Nested flows *inherit* rather than nest — a continuation, or a roll started inside a larger flow, joins the context in effect — so there is one table per flow chain, freed when the outermost flow closes. List IDs are valid for the enclosing flow (never store one past it), and callbacks see their predecessors' mutations through the shared lists: a hook fire copies the roll in once and claims it back once, not per callback.

**Variables** are named values in the current context: `value "Name" ^Let` creates or updates one, and a bare symbol reference resolves variables first, then stats. An unknown symbol stays a hard error (it catches typos), so a read that must tolerate an unset variable uses the defaulting form `default "Name" ^Var` — how a gate like BlessApplied reads before anything set it. They are working memory — no adjustments, no observers, no dependencies, never saved; they die with their context. A flow parks shared state in them (the attack flow's `CurAttack` holding the attack's name hash, for riders to gate on) and single evaluations park structurally-unreachable values (Expert Divination's cap).

Shadowing a stat with a variable is legal and lasts for the context's lifetime. It can never corrupt the sheet because **stat recalculation always evaluates formulas in a bare, stats-only context** — formulas are pure functions of stats. Reads layer; writes don't: `^Set` always writes the stat, `^Let` always the variable.

## The host environment

The interpreter is independent of what symbols mean. Symbol references resolve through a host-provided `CalcFetch(hash)`; the stat module implements it over the stat table. Traps dispatch by name hash through a registry (`DoTrap`). Everything else the language can touch — stats, views, dialogs, rolls — is behind traps, so the trap vocabulary defines exactly what an expression (and therefore a data card) can do. See design.md for the widget traps, roll traps, and hook signatures.

## Contexts of use

- **Stat calculations** (`res/Stats.txt`): must leave exactly one value, the stat's calculated value. Symbol references are recorded as dependencies at pack time; circular references are rejected. Stat mutation (`^Set`) is not allowed in calculations.
- **Feature views**: run once to build a row; widget traps consume arguments and push views, and the views left on the stack become the row (see design.md "Feature Views").
- **Lifecycle expressions**: run at a card's transitions (onadd, onprepare, onequip, ...) with the card as the current entity; may bracket hook registrations with `^Hook`/`^Unhook` (see design.md "Cards").
- **Hook callbacks and actions**: run per-fire in a fresh state and context, with signatures per hook (see design.md "Hooks").

## Packing

The resource packer compiles expressions nearly verbatim: numbers and names pass through (names' hashes are computed at runtime), string literals are collected into the deduped string pool and compiled to their hash, and each stat's references become its dependency list. The interpreter can also execute plain source directly — `"` hashes the inline text at runtime, producing the same value as packed code — which is how C-authored expressions work. Inline strings are interned automatically as they execute: a string already known to the map costs nothing, and a new one is copied and registered, so its hash is displayable from then on.


## The stack linter

`tools/lintcards.py` (run by every build, non-fatal; `make lint` is
strict) simulates the FALL-THROUGH path of each code attribute — `cond
[quote] ?` abandons when the quote runs, so the linear path is exactly
what a stack simulation models. Against a per-(kind, key) contract of
inputs and allowed net effects, it flags underflow (popping below the
hook's inputs) and leaked or missing values. Independently of the
contract it rejects a `$` outside every quote — it would have no
enclosing `[` to jump back to. Quote bodies run in other
contexts and aren't checked; expressions containing an unknown trap, an
undocumented operator, or a variadic (`^Alert`/`^Format`) without a
literal format string are skipped rather than guessed — no false
positives by construction. The trap arity table lives in the script;
keep it current when adding traps.

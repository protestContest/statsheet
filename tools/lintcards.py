#!/usr/bin/env python3
"""Stack-effect linter for card statlang (design.md "Statlang").

Simulates every EXIT of a code attribute against its contract. An exit is
either the fall-through (control reaching the end) or a guard abandon:
`cond [quote] ?` runs the quote and, because the guard JUMPS into the body
without a call frame (src/calc.c opGuard), the body's `]` returns to the
caller of the current call — i.e. it abandons the enclosing call. So the
checker follows the linear FALSE path and, at each guard, also simulates
the true path (the quote body inline) whose end/abandons are exits of the
current call. Every exit must land at an allowed net stack effect AND with
the auxiliary stack returned to entry (the runtime asserts aux balance at
each Eval site; an abandon with nonzero aux delta is a bug).

Control-flow the simulation models:
  - `?` guard: false path continues; the quote body runs inline and its
    exits abandon the current call (nested guards abandon the same call —
    a guard body is not a call frame).
  - `.` call: when the callee is a statically-known quote literal (tracked
    through dup/swap/rot/aux), it is INLINED as a new call frame; its
    fall-through and internal abandons all resume just after the `.`
    (calc.c opCall pushes the return frame), so they merge into the outer
    flow and must agree. A `.` on a non-literal quote can't be modeled —
    the whole expression is skipped and counted (dynamic-call fallback).
  - `$` recurse: an unconditional back-jump to the enclosing quote's `[`;
    the path has no fall-through, and the depth there must equal the loop
    head (a growing loop is a bug).
  - `( )` auxiliary stack: `(` is (1 main -> 1 aux), `)` is (1 aux -> 1
    main); aux depth is tracked and required to be 0 at every exit.
  - `[...]`/`{...}` push one value; a `[` body is descended only when it is
    reached as a guard/`.`/action quote, a `{` list body never (it is a
    value collector).

Contracts, per (card kind, key):
  - underflow: an exit path pops below the stack floor
  - net effect + aux balance: every exit's net is allowed and aux is 0

Rows under the row keys (`setup:`, `shortrest.rows:`, `longrest.rows:`, `levelup.rows:`),
`{label [action] detail enabled {slots}}`, are recognized in the built list
and their `[action]`/`[detail]` quotes linted as their own contracts (action
`-- done`: seed 0, net 1; detail `-- text`: seed 0, net 1). cast.methods offer actions (`spell -- level`:
seed 1, net 0) and roll.actions offer actions (`--`: seed 0, net 0) are
linted likewise.

Independently of any contract, `$` outside every `[ ]` quote is rejected —
it would have no enclosing `[` to jump back to. Expressions with an unknown
trap, an undocumented operator, a variadic (`^Alert`/`^Format`) without a
literal format string, or a dynamic `.` are skipped rather than guessed —
no false positives by construction. Run standalone for a report, or from
make (non-fatal warnings). The trap arity table lives in the script; keep
it current when adding traps.
"""
import re, sys, glob, os

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# trap name -> (inputs, outputs); variadics handled specially
TRAPS = {
    'GetState': (1, 1), 'Remaining': (1, 1), 'Spend': (2, 1), 'Restore': (2, 0),
    'Self': (0, 1), 'SetState': (2, 0), 'SetStat': (2, 0), 'GetStat': (1, 1),
    'Confirm': (3, 1), 'Menu': (2, 1),
    'Applied': (1, 1), 'SetApplied': (1, 0),
    'Context': (1, 1), 'Ask': (1, 1),
    'Choose': (4, 1), 'Granted': (2, 1), 'SetVariant': (1, 0),
    'RevokeGrants': (0, 0), 'GrantFeature': (2, 0),
    'AddItem': (3, 1), 'PutItemIn': (2, 0), 'HasItem': (1, 1),
    'RemoveItem': (3, 0), 'Pay': (1, 1), 'ItemInfo': (2, 1),
    'ChooseFeat': (3, 1), 'AskNumber': (3, 1),
    'AbilityBumps': (5, 1), 'ApplyStats': (1, 0), 'RevertStats': (1, 0),
    'LearnSpells': (2, 0), 'ForgetSpells': (1, 0),
    'Spells': (0, 1), 'SpellInfo': (2, 1), 'PrepareSpells': (1, 0),
    'UnprepareSpells': (1, 0),
    'Cast': (1, 1), 'CastAt': (2, 1), 'Prepay': (2, 1), 'Resolve': (2, 0),
    'ExpendSlot': (1, 1), 'SetContext': (2, 0), 'CaptureContext': (0, 1),
    'PickSlots': (3, 2),
    'PickDie': (1, 1),
    'Attack': (1, 1), 'SpellAttack': (6, 1), 'PickAttack': (1, 1),
    'Equipped': (0, 1), 'Attuned': (0, 1),
    'AddDice': (4, 0), 'SetDie': (2, 0), 'UnrollDie': (1, 0), 'SetFlag': (1, 0),
    'RollDice': (0, 0), 'EndRoll': (1, 0), 'RollNote': (1, 0), 'SaveNote': (2, 0), 'TargetSave': (2, 1), 'Dice': (0, 1), 'DieInfo': (2, 1),
    'TestDice': (0, 1), 'HasFlag': (1, 1), 'RollValue': (0, 1),
    'DamageRoll': (4, 1), 'DamageRolls': (1, 1), 'SaveRoll': (3, 1), 'CheckRoll': (3, 1),
    'HealRoll': (4, 1), 'RollPool': (2, 1),
    'Each': (2, 0), 'Times': (2, 0), 'Filter': (2, 1),
    'Damage': (3, 0), 'Heal': (1, 0), 'GainTempHP': (1, 0), 'Die': (0, 0),
    'Resist': (1, 0), 'Vulnerable': (1, 0), 'Immune': (1, 0),
    'AddDependent': (2, 0), 'RemoveDependent': (1, 0),
    'HasEffect': (1, 1), 'RemoveSelf': (0, 0),
    'RemoveEffect': (2, 0), 'EndSpell': (0, 0), 'UseSelf': (0, 1), 'SpendHitDie': (0, 1), 'Prevent': (0, 0),
    'AddEffect': (2, 0),
    'SpendTime': (1, 0), 'UseAttack': (0, 0), 'Rounds': (1, 1), 'SetTime': (1, 0), 'RollValues': (2, 1), 'WeaponAttack': (1, 1),
    'SlotsLeft': (1, 1), 'RestoreSlots': (2, 0), 'SpellQuery': (1, 1),
    'ItemQuery': (1, 1), 'Send': (3, 1), 'SetDuration': (1, 0), 'RevokeFeature': (2, 0), 'Prof': (2, 1), 'GainProf': (3, 0), 'LoseProf': (3, 0),
    'Variant': (0, 1), 'Rand': (1, 1), 'Min': (2, 1), 'Max': (2, 1), 'Contains': (2, 1),
    # widget traps (view expressions): each pops binding args, pushes a view
    'Label': (1, 1), 'Tile': (1, 1), 'Spacing': (0, 1), 'Value': (1, 1), 'Check': (1, 1),
    'Spent': (1, 1), 'Charges': (1, 1), 'Fraction': (1, 1), 'Options': (2, 1),
}
VARIADIC = {'Alert': 0, 'Remind': 0, 'Format': 1}  # extra outputs beyond consuming fmt+args

# single-char ops with a fixed (inputs, outputs); stack ops that also reorder
# or move descriptors (`: _ \ ; ( )`) and the control ops (`? . $`) are
# handled explicitly in walk(), not through this table
OPS = {
    ':': (1, 2), '_': (1, 0), '\\': (2, 2), ';': (3, 3),
    '@': (2, 1), '!': (3, 0), '#': (1, 1),
    '=': (2, 1), '<': (2, 1), '>': (2, 1), '&': (2, 1), '|': (2, 1),
    '+': (2, 1), '-': (2, 1), '*': (2, 1), '/': (2, 1), '%': (2, 1),
    '~': (1, 1),
    '(': (1, 0), ')': (0, 1),  # park onto / retrieve from the auxiliary stack
}

# (kind, key) -> (inputs, allowed NET effects: outputs - inputs);
# kind '*' = any
CONTRACTS = {
    ('*', 'onadd'): (0, {0}), ('*', 'onremove'): (0, {0}),
    ('*', 'onedit'): (0, {0}),
    ('*', 'levelup.before'): (0, {0}), ('*', 'levelup.after'): (0, {0}),
    ('*', 'shortrest.start'): (0, {0}), ('*', 'shortrest.end'): (0, {0}),
    ('*', 'longrest.start'): (0, {0}), ('*', 'longrest.end'): (0, {0}),
    # a feature's or effect's Use `-- done`; an item's `-- consumed`
    ('F', 'onuse'): (0, {1}), ('E', 'onuse'): (0, {1}), ('I', 'onuse'): (0, {1}),
    ('S', 'onuse'): (1, {-1}),
    ('*', 'turn.start'): (0, {0}), ('*', 'turn.end'): (0, {0}),
    ('*', 'combat.start'): (0, {0}), ('*', 'combat.end'): (0, {0}),
    ('*', 'turn.rows'): (0, {1}),
    # the lists: `-- offers`, each entry's action `-- done`
    ('*', 'action.list'): (0, {1}), ('*', 'bonusaction.list'): (0, {1}),
    ('*', 'reaction.list'): (0, {1}), ('*', 'defend.list'): (0, {1}),
    ('*', 'roll.verdict'): (1, {-1}),
    # every actions callback answers exactly one list of option records
    # ({} for none)
    ('*', 'setup'): (0, {1}),
    ('*', 'shortrest.rows'): (0, {1}),
    ('*', 'longrest.rows'): (0, {1}),
    ('*', 'levelup.rows'): (0, {1}),
    ('*', 'leveldown'): (1, {-1}),
    # `type -- action label | 0`: an exit leaves 0 (a declined offer, net 0)
    # or `action label` (net +1) — the latter now reached as a guard abandon
    ('*', 'roll.before'): (0, {0}), ('*', 'roll.after'): (0, {0}),
    ('*', 'roll.actions'): (0, {1}), ('*', 'save.actions'): (0, {1}),
    # (record, label, description), or the bare 0 no-offer answer
    ('*', 'attack.list'): (0, {1}),
    ('*', 'equip.before'): (2, {-2}), ('*', 'equip.after'): (2, {-2}),
    # cast.methods `spell -- offers`, each action `spell -- level`;
    # cast.before `spell level --`; cast.after `spell slotLevel --`
    ('*', 'cast.methods'): (1, {0}),
    ('*', 'cast.before'): (2, {-2}), ('*', 'cast.after'): (2, {-2}),
    ('*', 'spells.prepared'): (0, {1}),
    ('*', 'spells.show'): (0, {1}), ('*', 'spells.hide'): (0, {1}),
    # damage.before `amount type -- delta`, damage.absorb `amount --
    # absorbed`, damage.zero `leftover -- saved`, damage.after `taken --`,
    # heal.before `amount -- delta`, heal.after `healed --`
    ('*', 'damage.before'): (1, {0}), ('*', 'damage.absorb'): (1, {0}),
    ('*', 'damage.zero'): (1, {0}), ('*', 'damage.after'): (1, {-1}),
    ('*', 'heal.before'): (1, {0}), ('*', 'heal.after'): (1, {-1}),
    ('*', 'effect.before'): (2, {-2}), ('*', 'effect.after'): (2, {-2}),
    # a feat's qualification check over the definition: pushes 0/1
    ('*', 'prereq'): (0, {1}),
}

def tokenize(code):
    toks, i, n = [], 0, len(code)
    while i < n:
        c = code[i]
        if c.isspace():
            i += 1
        elif c == '"':
            j = code.find('"', i + 1)
            if j < 0:
                raise ValueError("unterminated string")
            toks.append(('str', code[i:j+1]))
            i = j + 1
        elif c in '[]{}':
            toks.append(('brk', c))
            i += 1
        else:
            j = i
            while j < n and not code[j].isspace() and code[j] not in '[]{}"':
                j += 1
            toks.append(('word', code[i:j]))
            i = j
    return toks

def match_brackets(toks):
    """index of each `[`/`{` -> index of its matching `]`/`}`; or None if
    the brackets don't balance (the pack sweep flags that separately)."""
    m, stack = {}, []
    for i, (kind, tok) in enumerate(toks):
        if kind != 'brk':
            continue
        if tok in '[{':
            stack.append(i)
        else:
            if not stack:
                return None
            open_i = stack.pop()
            pair = {'[': ']', '{': '}'}[toks[open_i][1]]
            if tok != pair:
                return None
            m[open_i] = i
    return None if stack else m

def recurse_outside_quote(toks):
    """True if a `$` (recurse) appears outside every `[ ]` quote.

    `$` resets the PC to the enclosing quote's opening `[`, so it must sit
    inside one. Only `[` depth counts — a `{ }` list is not a jump target.
    String contents are already their own token, so a `$` in text is safe.
    """
    qdepth = 0
    for kind, tok in toks:
        if kind == 'brk':
            if tok == '[': qdepth += 1
            elif tok == ']': qdepth -= 1
        elif kind == 'word' and '$' in tok and qdepth <= 0:
            return True
    return False

# a quote literal descriptor on the simulated stack; None = unknown value
def is_quote(d):
    return isinstance(d, tuple) and d and d[0] == 'q'

class Skip(Exception):
    """the expression can't be modeled — skip it, no verdict."""

class Fault:
    """a structural bug found mid-walk (loop/merge/aux), reported as-is."""
    def __init__(self, msg):
        self.msg = msg

class Ctx:
    def __init__(self, toks, match):
        self.toks = toks
        self.match = match
        self.dynamic_calls = 0  # `.` on a non-literal quote (skipped)
        self.fault = None       # first Fault raised in a walk

def walk(C, lo, hi, m, a, vs, av, lm, la, calls):
    """Simulate token range [lo, hi) as one lexical quote body / expression.

    m, a: main / aux depth at entry (absolute; the contract floor is 0).
    vs, av: descriptor stacks parallel to main / aux (len == depth).
    lm, la: this lexical body's entry depth, the `$` loop invariant.
    calls: (lo, hi) ranges active as `.` frames, for cycle detection.

    Returns (fall, exits, mind, low): fall is (m, a) at end or None (path
    loops / underflows / dead), exits is a list of (m, a) that abandon the
    enclosing call, mind is the min main depth seen, low is the lowest main
    index written (so a `.` caller can keep the descriptors beneath what the
    callee touched — a quote passed by value but left on the stack). Raises
    Skip when unmodelable; records a Fault on C for a structural bug.
    """
    mind = m
    low = m          # nothing below entry written yet
    exits = []
    i = lo
    while i < hi:
        if C.fault:
            return (None, exits, mind, low)
        kind, tok = C.toks[i]

        if kind == 'brk' and tok == '[':
            # a quote literal: push its address; the body runs elsewhere
            # (as a guard/`.`/action quote), never descended here
            j = C.match[i]
            low = min(low, m)
            vs.append(('q', i + 1, j)); m += 1
            i = j + 1
            continue
        if kind == 'brk' and tok == '{':
            # a list literal: its items ARE evaluated (a `)` inside really
            # pops the aux stack), so descend for aux/underflow, then
            # collapse mark..top to the one collected list id. `$` in a
            # list body still loops the enclosing quote, so lm/la pass thru.
            j = C.match[i]
            mark = m
            bf, be, bm, bl = walk(C, i + 1, j, m, a, list(vs), list(av),
                                  lm, la, calls)
            mind = min(mind, bm)
            low = min(low, bl)
            exits.extend(be)
            if bf is None:
                return (None, exits, mind, low)  # body loops/underflows
            a = bf[1]
            m = mark + 1
            vs = vs[:mark] + [None]
            av = [None] * a
            i = j + 1
            continue
        if kind == 'brk':
            raise Skip()  # a stray ]/} — brackets don't balance
        if kind == 'str':
            low = min(low, m); vs.append(None); m += 1; i += 1; continue

        if tok.startswith('^'):
            name = tok[1:]
            if name == 'Confirm':
                # args… text yes no: the text's placeholders count args
                if i - 3 < lo or C.toks[i-3][0] != 'str':
                    raise Skip()
                inn = 3 + C.toks[i-3][1].count('%')
                out = 1
            elif name in VARIADIC:
                # fmt must be the preceding string literal to count args
                if i == lo or C.toks[i-1][0] != 'str':
                    raise Skip()
                inn = 1 + C.toks[i-1][1].count('%')
                out = VARIADIC[name]
            elif name in TRAPS:
                inn, out = TRAPS[name]
            else:
                raise Skip()
            m -= inn
            for _ in range(inn):
                if vs: vs.pop()
            mind = min(mind, m)
            if m < 0:
                return (None, exits, mind, low)
            if out:
                low = min(low, m)
            for _ in range(out):
                vs.append(None)
            m += out
            i += 1
            continue

        if '$' in tok:  # recurse: back-jump to the lexical head; no fall-through
            if m != lm or a != la:
                C.fault = Fault("recurse ($) at depth %d main/%d aux but the "
                                "loop head is %d/%d (unbalanced loop)"
                                % (m, a, lm, la))
            return (None, exits, mind, low)

        if tok == '?':  # guard: pop quote, pop cond; fork
            q = vs.pop() if vs else None
            if vs: vs.pop()
            m -= 2
            mind = min(mind, m)
            if m < 0:
                return (None, exits, mind, low)
            if not is_quote(q):
                raise Skip()  # guard on a computed quote — unmodelable
            gf, ge, gm, gl = walk(C, q[1], q[2], m, a, list(vs), list(av),
                                  m, a, calls)
            mind = min(mind, gm)
            low = min(low, gl)  # the true path's writes may reach below
            exits.extend(ge)
            if gf is not None:
                exits.append(gf)   # the body's `]` abandons this call
            i += 1
            continue

        if tok == '.':  # call: inline a statically-known quote as a new frame
            q = vs.pop() if vs else None
            m -= 1
            mind = min(mind, m)
            if m < 0:
                return (None, exits, mind, low)
            if not is_quote(q):
                C.dynamic_calls += 1
                raise Skip()
            key = (q[1], q[2])
            if key in calls:
                raise Skip()  # self-recursive `.` — can't statically unroll
            cf, ce, cm, cl = walk(C, q[1], q[2], m, a, list(vs), list(av),
                                  m, a, calls | {key})
            mind = min(mind, cm)
            low = min(low, cl)
            conts = list(ce) + ([cf] if cf is not None else [])
            if not conts:
                return (None, exits, mind, low)  # callee never returns
            first = conts[0]
            for c in conts[1:]:
                if c != first:
                    # a quote that adds an element on some paths (a
                    # conditional list entry) is legal; unmodelable here
                    raise Skip()
            m, a = first
            # keep the descriptors below what the callee wrote; the callee's
            # return values (indices >= cl) are unknown
            keep = max(0, min(cl, m))
            vs = vs[:keep] + [None] * (m - keep)
            av = [None] * a
            i += 1
            continue

        if tok in OPS:
            oin, oout = OPS[tok]
            if tok == ':':                      # dup
                mind = min(mind, m - 1)
                if m - 1 < 0:
                    return (None, exits, m - 1, low)
                low = min(low, m)
                vs.append(vs[-1] if vs else None); m += 1
            elif tok == '_':                    # drop
                mind = min(mind, m - 1)
                if m - 1 < 0:
                    return (None, exits, m - 1, low)
                if vs: vs.pop()
                m -= 1
            elif tok == '\\':                   # swap
                mind = min(mind, m - 2)
                if m - 2 < 0:
                    return (None, exits, m - 2, low)
                low = min(low, m - 2)
                if len(vs) >= 2:
                    vs[-1], vs[-2] = vs[-2], vs[-1]
            elif tok == ';':                    # rot: a b c -- b c a
                mind = min(mind, m - 3)
                if m - 3 < 0:
                    return (None, exits, m - 3, low)
                low = min(low, m - 3)
                if len(vs) >= 3:
                    vs[-3], vs[-2], vs[-1] = vs[-2], vs[-1], vs[-3]
            elif tok == '(':                    # main -> aux
                mind = min(mind, m - 1)
                if m - 1 < 0:
                    return (None, exits, m - 1, low)
                av.append(vs.pop() if vs else None); m -= 1; a += 1
            elif tok == ')':                    # aux -> main
                if a - 1 < 0:
                    C.fault = Fault("`)` retrieves from an empty auxiliary "
                                    "stack")
                    return (None, exits, mind, low)
                low = min(low, m)
                vs.append(av.pop() if av else None); m += 1; a -= 1
            else:                               # arithmetic / list ops
                m -= oin
                for _ in range(oin):
                    if vs: vs.pop()
                mind = min(mind, m)
                if m < 0:
                    return (None, exits, mind, low)
                if oout:
                    low = min(low, m)
                for _ in range(oout):
                    vs.append(None)
                m += oout
            i += 1
            continue

        # a number or a bare symbol (stat/variable read): one value
        low = min(low, m); vs.append(None); m += 1; i += 1

    return ((m, a), exits, mind, low)

def run_contract(C, lo, hi, seed, allowed, where, problems):
    """Simulate [lo, hi) at `seed` inputs and check each exit against the
    net-effect `allowed` set and aux balance. Appends to `problems`."""
    C.fault = None
    try:
        fall, exits, mind, _low = walk(C, lo, hi, seed, 0, [None] * seed, [],
                                       seed, 0, frozenset())
    except Skip:
        return
    if C.fault:
        problems.append("%s: %s" % (where, C.fault.msg))
        return
    all_exits = list(exits) + ([fall] if fall is not None else [])
    if mind < 0:
        problems.append("%s: stack UNDERFLOW (dips %d below its %d input(s))"
                        % (where, mind - seed, seed))
        return
    for (mm, aa) in all_exits:
        if aa != 0:
            problems.append("%s: an exit leaves the auxiliary stack at %d "
                            "(must return to 0 — the runtime asserts it)"
                            % (where, aa))
            break
    nets = sorted(set(mm - seed for (mm, aa) in all_exits))
    bad = [n for n in nets if n not in allowed]
    if bad:
        problems.append("%s: an exit path leaves net %s, expected one of %s"
                        % (where, bad if len(bad) > 1 else bad[0],
                           sorted(allowed)))

# row keys whose built list holds `{label [action] detail enabled {slots}}`
ACTIONS_KEYS = {'setup', 'shortrest.rows', 'longrest.rows', 'levelup.rows'}

# the lists whose entries' actions return done
LIST_KEYS = ('attack.list', 'action.list', 'bonusaction.list', 'reaction.list', 'defend.list')

def sub_quotes(C, key):
    """Yield (lo, hi, seed, allowed, tag) for each action/value quote to
    lint under an actions/offers key, found structurally in the
    token stream (the outer contract skips `{ }` bodies, so these run here).
    """
    toks, match = C.toks, C.match
    if key in ACTIONS_KEYS:
        # a row's action quote is a `[` at bracket depth 0 (inside `{ }`
        # only, never another `[ ]`) right after the row's label string; a
        # `[detail]` may follow the action's `]`
        depth = 0
        for j, (kind, tok) in enumerate(toks):
            if kind == 'brk' and tok == '[':
                if depth == 0 and j > 1 and toks[j-1][0] == 'str' \
                   and toks[j-2] == ('brk', '{'):
                    yield (j + 1, match[j], 0, {1}, 'action')
                    k = match[j] + 1
                    if k < len(toks) and toks[k] == ('brk', '['):
                        yield (k + 1, match[k], 0, {1}, 'detail')
                depth += 1
            elif kind == 'brk' and tok == ']':
                depth -= 1
    elif key in ('roll.actions', 'cast.methods') + LIST_KEYS:
        # an offer is `{ "Label" [action] … }`: the action quote follows the
        # label string just inside the offer's `{`. A cast method's action
        # is `spell -- level`; a list entry's `-- done`; a roll offer's `--`
        seed = 1 if key == 'cast.methods' else 0
        net = {1} if key in LIST_KEYS else {0}
        for j, (kind, tok) in enumerate(toks):
            if kind == 'brk' and tok == '[' and j > 1 and toks[j-1][0] == 'str' \
               and toks[j-2] == ('brk', '{'):
                yield (j + 1, match[j], seed, net, 'offer action')

KEYLINE = re.compile(
    r'^(setup|shortrest\.rows|longrest\.rows|levelup\.before|levelup\.after'
    r'|shortrest\.start|shortrest\.end|longrest\.start|longrest\.end'
    r'|onadd|onremove|onuse|onedit|onequip'
    r'|onunequip|onattune|onunattune'
    r'|roll\.before|roll\.after|roll\.actions|roll\.verdict|attack\.list|action\.list|bonusaction\.list'
    r'|reaction\.list|defend\.list|turn\.start|turn\.end|turn\.rows|combat\.start|combat\.end|equip\.before|equip\.after|cast\.methods|cast\.before|cast\.after'
    r'|damage\.before|damage\.absorb|damage\.zero|damage\.after'
    r'|heal\.before|heal\.after|effect\.before|effect\.after|spells\.prepared|viewdef|prereq|state)'
    r'(,\s*\w+)?:')

_glyphs = None

def font_glyphs():
    """the bytes res/Geneva draws: its owTable entries that aren't -1 (an
    NFNT-style record, little-endian; src/kit/text.c reads it)"""
    global _glyphs
    if _glyphs is None:
        import struct
        d = open(os.path.join(REPO, 'res', 'Geneva'), 'rb').read()
        h = struct.unpack('<13h', d[:26])
        first, last, owt = h[1], h[2], h[8]
        n = last - first + 2
        start = (8 + owt) * 2
        ow = struct.unpack('<%dh' % n, d[start:start + 2 * n])
        _glyphs = {first + i for i in range(n - 1) if ow[i] != -1}
    return _glyphs

def lint_file(path):
    problems = []
    text = open(path).read()
    blocks = re.split(r'^(?==\w )', text, flags=re.M)
    for block in blocks:
        m = re.match(r'=(\w) (.+)', block)
        if not m:
            continue
        cardkind, cardname = m.group(1), m.group(2).strip()
        # metadata section: up to the first blank line
        split = re.split(r'\n\s*\n', block, 1)
        meta = split[0]
        # a key line stranded past the first blank line packs as
        # DESCRIPTION TEXT — the hook silently vanishes (a stray blank
        # inside the metadata is the classic cause)
        if len(split) > 1:
            for line in split[1].split('\n'):
                if KEYLINE.match(line):
                    problems.append(
                        f"{os.path.relpath(path, REPO)}: {cardname}: "
                        f"key line in the DESCRIPTION (stray blank in "
                        f"metadata?): {line[:50]}")
        # every packable character needs a MacRoman byte (the ROM font's
        # encoding; the packer transcodes UTF-8 at build time and errors on
        # the rest) — comments are stripped by the packer and exempt
        packable = [l for l in meta.split('\n') if not l.lstrip().startswith('#')]
        if len(split) > 1:
            packable += split[1].split('\n')
        seen = set()
        for line in packable:
            for ch in line:
                if ord(ch) > 127 and ch not in seen:
                    seen.add(ch)
                    try:
                        byte = ch.encode('mac_roman')[0]
                    except UnicodeEncodeError:
                        problems.append(
                            f"{os.path.relpath(path, REPO)}: {cardname}: "
                            f"U+{ord(ch):04X} '{ch}' has no MacRoman form")
                        continue
                    if byte not in font_glyphs():
                        problems.append(
                            f"{os.path.relpath(path, REPO)}: {cardname}: "
                            f"U+{ord(ch):04X} '{ch}' isn't in the ROM font (res/Geneva): it draws as a box")

        lines = meta.split('\n')[1:]
        # join continuations; strip comments
        entries, cur = [], None
        for line in lines:
            if line.startswith('#'):
                continue
            km = re.match(r'([a-z]+)(?:, *\w+)?: (.*)', line)
            if km and not line.startswith(' '):
                if cur: entries.append(cur)
                cur = [km.group(1), km.group(2)]
            elif cur and (line.startswith(' ') or line.startswith('\t')):
                cur[1] += ' ' + line.strip()
            else:
                if cur: entries.append(cur)
                cur = None
        if cur: entries.append(cur)

        for key, code in entries:
            where = f"{os.path.relpath(path, REPO)}: {cardname}.{key}"
            # code keys: those with a stack contract, and the lifecycle keys
            is_code = (key.startswith('on') or key.startswith('msg.')
                       or any(k == key for (_, k) in CONTRACTS))
            try:
                toks = tokenize(code)
            except ValueError as e:
                if is_code:
                    problems.append(f"{where}: {e}")
                continue
            if recurse_outside_quote(toks):
                problems.append(f"{where}: '$' (recurse) outside any [ ] quote")
                continue
            match = match_brackets(toks)
            if match is None:
                if is_code:
                    problems.append(f"{where}: unbalanced [ ] or {{ }}")
                continue
            C = Ctx(toks, match)
            contract = (CONTRACTS.get((cardkind, key))
                        or CONTRACTS.get(('*', key))
                        # a message: `args -- result` (model.md "Messages")
                        or ((1, {1}) if key.startswith('msg.') else None))
            if contract:
                seed, allowed = contract
                run_contract(C, 0, len(toks), seed, allowed, where, problems)
            for lo, hi, seed, allowed, tag in sub_quotes(C, key):
                run_contract(C, lo, hi, seed, allowed,
                             f"{where} [{tag}]", problems)
    return problems

def main():
    problems = []
    dynamic = 0
    for path in sorted(glob.glob(os.path.join(REPO, 'res/**/*.txt'), recursive=True)):
        if os.path.basename(path) in ('Manifest.txt', 'Stats.txt', 'symbols.txt'):
            continue
        problems += lint_file(path)
    for p in problems:
        print("lint:", p, file=sys.stderr)
    if problems:
        print(f"lint: {len(problems)} stack-effect problem(s)", file=sys.stderr)
        return 1
    return 0

if __name__ == '__main__':
    sys.exit(main())

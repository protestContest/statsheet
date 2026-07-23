#!/usr/bin/env python3
"""Stack-effect linter for card statlang (design.md "Statlang").

Simulates the FALL-THROUGH path of every code attribute: `cond [quote] ?`
abandons the expression when the quote runs, so the linear path (condition
popped, quote value popped, execution continues) is exactly what a stack
simulation models. Quote and list literals push one value; their bodies run
in other contexts and are not checked here.

Checks (every code attribute):
  - recurse: a `$` (recurse) outside any `[ ]` quote — it resets the PC to
    the enclosing quote, so with none it has no target (design.md "Statlang")

Checks, per (card kind, key) with a known contract:
  - underflow: the expression pops below its declared inputs
  - net effect: the fall-through leaves an allowed number of values

Expressions are skipped (silently) when they contain an unknown trap, an
unknown operator, or a variadic trap (^Alert/^Format) whose format string
isn't a literal — no false positives by construction. Run standalone for a
report, or from make (non-fatal warnings).
"""
import re, sys, glob, os

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# trap name -> (inputs, outputs); variadics handled specially
TRAPS = {
    'State': (1, 1), 'SetState': (2, 0), 'Set': (2, 0), 'Get': (1, 1),
    'Let': (2, 0), 'Var': (2, 1), 'Confirm': (3, 1), 'Menu': (1, 1),
    'Choose': (4, 1), 'Granted': (2, 1), 'Learned': (2, 1),
    'RevokeGrants': (0, 0), 'GrantFeature': (1, 0),
    'GrantClassFeatures': (1, 0), 'AddItem': (2, 0), 'ChooseProfs': (5, 0),
    'GrantFeatureVersion': (2, 0), 'RevokeFeatureVersion': (2, 0),
    'RevertBumps': (2, 0), 'AbilityBumps': (4, 1),
    'ChooseSpells': (8, 1), 'LearnPicks': (7, 1), 'LearnSpells': (7, 0),
    'SpellLevel': (1, 1), 'SpellPrepared': (1, 1),
    'LearnSpell': (1, 0), 'PrepareSpell': (0, 0), 'SwapSpell': (0, 0),
    'PreparedList': (0, 1),
    'ExpendCast': (2, 0), 'Cast': (1, 1), 'CastCancelled': (0, 1),
    'PickSpell': (2, 1), 'PickLevel': (2, 1),
    'Castable': (1, 1), 'SpellAttrs': (1, 1), 'SpellSchool': (1, 1),
    'SpellKnown': (1, 1), 'SpellDuration': (0, 1), 'PickSlots': (3, 2),
    'Roll': (5, 1), 'Reroll': (0, 0), 'Reopen': (0, 0), 'PickDie': (1, 1),
    'Attack': (1, 0), 'SpellAttack': (5, 0), 'PickAttack': (1, 1),
    'Equipped': (0, 1), 'Attuned': (0, 1),
    'SetAdv': (0, 0), 'SetDisadv': (0, 0), 'SetCrit': (0, 0),
    'AddGroup': (3, 0), 'RollTotal': (0, 1), 'DamageRoll': (4, 1),
    'RollIs': (1, 1), 'Damage': (1, 0), 'Heal': (1, 0),
    'Resist': (3, 0), 'Vulnerable': (3, 0), 'Immune': (3, 0),
    'AddDependent': (1, 0), 'RemoveDependent': (1, 0),
    'RemoveEffect': (1, 0), 'AddSpellEffect': (1, 0), 'Prevent': (0, 0),
    'Version': (0, 1), 'Rand': (1, 1), 'DismissModal': (0, 0),
    'ToggleFlags': (1, 0),
}
VARIADIC = {'Alert': 0, 'Format': 1}  # extra outputs beyond consuming fmt+args

OPS = {
    ':': (1, 2), '_': (1, 0), '\\': (2, 2), '@': (2, 1), '!': (3, 0),
    '?': (2, 0), '=': (2, 1), '<': (2, 1), '>': (2, 1), '&': (2, 1),
    '|': (2, 1), '+': (2, 1), '-': (2, 1), '*': (2, 1), '/': (2, 1),
    ';': (3, 3),  # rot: (a b c -- b c a)
}
NET_UNKNOWN_OPS = {'.'}  # a called quote: net unknown

# (kind, key) -> (inputs, allowed NET effects: outputs - inputs);
# kind '*' = any
CONTRACTS = {
    ('*', 'onadd'): (0, {0}), ('*', 'onremove'): (0, {0}),
    ('*', 'onedit'): (0, {0}), ('*', 'contents'): (0, {0}),
    ('F', 'onuse'): (0, {0}), ('E', 'onuse'): (0, {0}),
    ('S', 'onuse'): (1, {-1}),
    ('*', 'setup'): (0, {0, 1, 2, 3}),
    ('*', 'editoffers'): (0, {0, 1, 2, 3}),
    ('*', 'levelup'): (0, {0, 1, 2, 3}),
    ('*', 'shortrest'): (0, {0, 1, 2, 3}),
    ('*', 'longrest'): (0, {0, 1, 2, 3}),
    ('*', 'preroll'): (2, {-1}), ('*', 'postroll'): (2, {-1}),
    # (record, label, description), or the bare 0 no-offer answer
    ('*', 'listattacks'): (0, {1, 3}),
    ('*', 'castoffers'): (1, {0}),
    ('*', 'preparedspells'): (0, {1}),
    ('*', 'spellcast'): (2, {-2}),
    ('*', 'damage'): (1, {-1}),
    ('*', 'predamage'): (2, {-2}),
    ('*', 'preadd'): (1, {-1}),
}

def tokenize(code):
    toks, i, n = [], 0, len(code)
    while i < n:
        c = code[i]
        if c.isspace():
            i += 1
        elif c == '"':
            j = code.index('"', i + 1)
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

class Skip(Exception):
    pass

def simulate(toks, seed):
    """Returns (min_depth, net) relative to seed inputs, or raises Skip."""
    depth = seed
    mind = seed
    net_known = True
    i = 0
    while i < len(toks):
        kind, tok = toks[i]
        if kind == 'brk' and tok in '[{':
            # a quote or list literal: one value; skip its body
            level, j = 1, i + 1
            while j < len(toks) and level:
                if toks[j][0] == 'brk' and toks[j][1] in '[{': level += 1
                if toks[j][0] == 'brk' and toks[j][1] in ']}': level -= 1
                j += 1
            depth += 1
            i = j
            continue
        if kind == 'brk':
            raise Skip()  # unbalanced (the pack sweep flags it)
        if kind == 'str':
            depth += 1
            i += 1
            continue
        if tok.startswith('^'):
            name = tok[1:]
            if name in VARIADIC:
                # fmt must be the preceding string literal to count args
                if i == 0 or toks[i-1][0] != 'str':
                    raise Skip()
                args = 1 + toks[i-1][1].count('%')
                if depth - args < 0:
                    return (depth - args, 0)
                depth -= args
                depth += VARIADIC[name]
            elif name in TRAPS:
                tin, tout = TRAPS[name]
                depth -= tin
                mind = min(mind, depth)
                if depth < 0:
                    return (mind, 0)
                depth += tout
            else:
                raise Skip()
        elif tok in NET_UNKNOWN_OPS:
            if tok == '.':
                depth -= 1
                mind = min(mind, depth)
            net_known = False
        elif tok in OPS:
            oin, oout = OPS[tok]
            depth -= oin
            mind = min(mind, depth)
            if depth < 0:
                return (mind, 0)
            depth += oout
        else:
            # a number or a bare symbol (stat/variable read): one value
            depth += 1
        mind = min(mind, depth)
        i += 1
    if not net_known:
        raise Skip()
    return (mind, depth - seed)

KEYLINE = re.compile(
    r'^(setup|editoffers|levelup|onadd|onremove|onuse|onedit|onequip|onunequip'
    r'|onattune|onunattune|onprepare|onunprepare|onunconcentrate'
    r'|preroll|postroll|listattacks|castoffers|spellcast|shortrest|contents'
    r'|longrest|damage|predamage|preadd|preparedspells|viewdef|state)'
    r'(,\s*\w+)?:')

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
                        ch.encode('mac_roman')
                    except UnicodeEncodeError:
                        problems.append(
                            f"{os.path.relpath(path, REPO)}: {cardname}: "
                            f"U+{ord(ch):04X} '{ch}' has no MacRoman form")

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
            try:
                toks = tokenize(code)
            except ValueError:
                continue
            where = f"{os.path.relpath(path, REPO)}: {cardname}.{key}"
            if recurse_outside_quote(toks):
                problems.append(f"{where}: '$' (recurse) outside any [ ] quote")
                continue
            contract = CONTRACTS.get((cardkind, key)) or CONTRACTS.get(('*', key))
            if not contract:
                continue
            seed, allowed = contract
            try:
                mind, net = simulate(toks, seed)
            except Skip:
                continue
            if mind < 0:
                problems.append(f"{where}: stack UNDERFLOW "
                                f"(dips {mind - seed} below its {seed} input(s))")
            elif net not in allowed:
                problems.append(f"{where}: fall-through leaves {net} value(s), "
                                f"expected one of {sorted(allowed)}")
    return problems

def main():
    problems = []
    for path in sorted(glob.glob(os.path.join(REPO, 'res/**/*.txt'), recursive=True)):
        if os.path.basename(path) in ('Manifest.txt', 'Stats.txt'):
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

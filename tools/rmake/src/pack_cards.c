#include "pack_cards.h"
#include "../../../inc/kit.h"  // HashMap, Align, the compression-type enum
#include "../../../inc/cardkeys.h"
#include "lzss.h"
#include "strings.h"
#include "symbols.h"
#include "pack_stats.h"
#include "util.h"
#include "vec.h"            // last: its host-allocator FreeVec wins
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/*
The card packer: card files in, card-format v1 payloads out ("support/card
format.md").

A card file (see "support/card authoring.md" §A) holds one physical card's
definitions: a title line `=<kind> <name>` (kind S/F/I/E), a metadata block of
`key: value` entries (`key, scope: value` for a scoped hook; values continue
across indented lines; full-line `#` comments), then a blank line and the
description. The first definition is the payload's primary; the rest are its
companions.

Keys and hook names come from the closed lists in inc/cardkeys.h and pack as
their one-byte numbers; `state` becomes the slot table; an unknown key is an
error. Code is minified, and every trap, stat and string it names becomes a
reference into the symbol table (symbols.c). Each file becomes one payload;
a folder's payloads are sorted by the primary's (level, name) and framed into
the resource as: u32 payloadCount, then per payload a u32 byte length and the
payload, zero-padded to 4-byte alignment.
*/

// the key and hook vocabularies (inc/cardkeys.h)
enum { CODE, STRING, INT, FLAGS, POLICY, LIST, TEXT, SHAPE, INTS };
typedef struct { u32 number; const char *name; u32 type; } KeyDef;
#define ATTR_DEF(n, name, type) {n, name, type},
#define HOOK_DEF(n, name) {n, name, 0},
static const KeyDef ATTR_KEYS[] = { CARD_ATTRS(ATTR_DEF) };
static const KeyDef HOOK_KEYS[] = { CARD_HOOKS(HOOK_DEF) };

static const KeyDef *FindKey(const KeyDef *defs, u32 count, const char *name)
{
  for (u32 i = 0; i < count; i++) {
    if (strcmp(defs[i].name, name) == 0) return &defs[i];
  }
  return NULL;
}

#define AttrKey(k)  FindKey(ATTR_KEYS, sizeof(ATTR_KEYS)/sizeof(*ATTR_KEYS), k)
#define HookKey(k)  FindKey(HOOK_KEYS, sizeof(HOOK_KEYS)/sizeof(*HOOK_KEYS), k)
#define IsHookKey(k) (HookKey(k) != NULL)
#define IsMsgKey(k)  (strncmp((k), "msg.", 4) == 0)
#define MSG_HOOK     38  // inc/cardkeys.h: every msg.<name>

// index is the SCOPE_* value (matches inc/feature.h); "assigned" the default
static const char *SCOPE_WORDS[] = {"assigned", "equipped", "attuned", "prepared"};
#define SCOPE_PREPARED_WORD 3  // a spell's hooks default to "prepared"

typedef struct {
  char *key;     // entry name, as written (lowercase)
  char *scope;   // scope word, or NULL (normalized to "assigned" for hooks)
  char *value;
} Field;

typedef struct {
  char kind;      // 'S' 'F' 'I' 'E'
  char *name;
  Field *fields;  // vec, in authored order
  char *desc;     // vec of chars
} CardSrc;

typedef struct {
  char *path;     // source file, for errors
  CardSrc *cards; // vec: primary first, then companions
  int level;      // primary's level, 0 when absent (sort key)
  u8 *bytes;      // emitted payload
  u32 len;
} PayloadSrc;

static bool InWords(const char *key, const char **words, u32 count)
{
  for (u32 i = 0; i < count; i++) {
    if (strcmp(key, words[i]) == 0) return true;
  }
  return false;
}

#define IsScopeWord(k) InWords(k, SCOPE_WORDS, sizeof(SCOPE_WORDS)/sizeof(*SCOPE_WORDS))

static char *DupRange(char *start, char *end)
{
  char *s = malloc(end - start + 1);
  memcpy(s, start, end - start);
  s[end - start] = 0;
  return s;
}

static char *TrimDup(char *start, char *end)
{
  while (start < end && (*start == ' ' || *start == '\t')) start++;
  while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) end--;
  return DupRange(start, end);
}

static bool IsInteger(char *s)
{
  if (*s == '-') s++;
  if (!*s) return false;
  for (; *s; s++) {
    if (*s < '0' || *s > '9') return false;
  }
  return true;
}

static u32 ParseAttrs(char *s, char *file, char *card)
{
  u32 attrs = 0;
  for (; *s; s++) {
    switch (*s) {
    case 'V': attrs |= 1; break;
    case 'S': attrs |= 2; break;
    case 'C': attrs |= 4; break;
    case 'R': attrs |= 8; break;
    case 'E': attrs |= 16; break;  // leaves the generic Spell row on cast
    case 'M':
      fprintf(stderr, "%s: \"%s\": M isn't written in flags; `material` sets it\n", file, card);
      exit(99);
    default:
      fprintf(stderr, "%s: unknown attr '%c' in \"%s\"\n", file, *s, card);
      exit(99);
    }
  }
  return attrs;
}

/*
Times (guide §C.3), for `time` and `duration` alike: a keyword (Action, Bonus,
React, Inst, Inf), or an integer and a unit — `7 min`, `3 hr`, `6 rnd`,
`10 day`, `30 sec`.
*/
static bool IsDurationText(char *s)
{
  static const char *units[] = {"sec", "min", "hr", "day", "rnd"};
  char *p = s;
  if (*p < '1' || *p > '9') return false;
  u32 n = 0;
  while (*p >= '0' && *p <= '9') n = n*10 + (u32)(*p++ - '0');
  if (*p++ != ' ') return false;
  // rounds only below a minute: 10 rnd and longer are minutes
  if (strcmp(p, "rnd") == 0) return n < 10;
  for (u32 i = 0; i < sizeof units / sizeof *units; i++) {
    if (strcmp(p, units[i]) == 0) return true;
  }
  return false;
}

static void CheckTime(char *value, char *what, char *file, char *card)
{
  static const char *words[] = {"Action", "Bonus", "React", "Inst", "Inf", NULL};
  for (const char **w = words; *w; w++) {
    if (strcmp(value, *w) == 0) return;
  }
  if (IsDurationText(value)) return;
  fprintf(stderr, "%s: \"%s\": %s \"%s\" isn't Action, Bonus, React, Inst, Inf, or an "
      "integer and a unit (sec, min, hr, day; rnd below 10)\n", file, card, what, value);
  exit(99);
}

static char *FieldValue(CardSrc *card, const char *key);

static void CheckTimes(CardSrc *card, char *file)
{
  char *time = FieldValue(card, "time");
  char *duration = FieldValue(card, "duration");
  if (time) CheckTime(time, "time", file, card->name);
  if (duration) CheckTime(duration, "duration", file, card->name);

  // a range (guide §C.3): a keyword (Self, Touch, Sight, Inf), or an integer
  // and a unit (in, ft, mi): `60 ft`, `1 mi`
  char *range = FieldValue(card, "range");
  if (!range) return;
  static const char *words[] = {"Self", "Touch", "Sight", "Inf", NULL};
  for (const char **w = words; *w; w++) {
    if (strcmp(range, *w) == 0) return;
  }
  static const char *units[] = {"in", "ft", "mi"};
  char *p = range;
  if (*p >= '1' && *p <= '9') {
    while (*p >= '0' && *p <= '9') p++;
    if (*p++ == ' ') {
      for (u32 i = 0; i < sizeof units / sizeof *units; i++) {
        if (strcmp(p, units[i]) == 0) return;
      }
    }
  }
  fprintf(stderr, "%s: \"%s\": range \"%s\" isn't Self, Touch, Sight, Inf, or an "
      "integer and a unit (in, ft, mi)\n", file, card->name, range);
  exit(99);
}

// `flags` accepts a bare integer or space-separated words
static u32 ParseFlags(char *s, char *file, char *card)
{
  if (IsInteger(s)) return atoi(s);
  u32 flags = 0;
  char *tok = strtok(s, " \t");
  while (tok) {
    if (strcmp(tok, "wearable") == 0) flags |= 1;
    else if (strcmp(tok, "attunable") == 0) flags |= 2;
    else if (strcmp(tok, "container") == 0) flags |= 4;
    else if (strcmp(tok, "holdable") == 0) flags |= 16;
    else if (strcmp(tok, "countable") == 0) {
      fprintf(stderr, "%s: the flag \"countable\" in \"%s\" is gone: use policy: many\n", file, card);
      exit(99);
    } else {
      fprintf(stderr, "%s: unknown flag \"%s\" in \"%s\"\n", file, tok, card);
      exit(99);
    }
    tok = strtok(NULL, " \t");
  }
  return flags;
}

// find a card's field by key (any scope), NULL when absent
static char *FieldValue(CardSrc *card, const char *key)
{
  for (u32 i = 0; i < VecCount(card->fields); i++) {
    if (strcmp(card->fields[i].key, key) == 0) return card->fields[i].value;
  }
  return NULL;
}

static void AddField(CardSrc *card, char *key, char *scope, char *value,
                     char *file)
{
  // a message (model.md "Messages"): the card's `msg.<name>` entries pack as
  // one msg hook (38), its pool a run of name/code pairs (EmitCard);
  // messages take no scope
  if (strcmp(key, "msg") == 0) {
    fprintf(stderr, "%s: \"msg\" in \"%s\" takes a name: msg.<name>: code\n", file,
            card->name);
    exit(99);
  }
  if (IsMsgKey(key)) {
    if (!key[4] || scope) {
      fprintf(stderr, "%s: bad message \"%s\" in \"%s\": msg.<name>: code\n", file,
              key, card->name);
      exit(99);
    }
    scope = strdup(SCOPE_WORDS[0]);
    Field field = {key, scope, value};
    VecPush(card->fields, field);
    return;
  }
  // hook entries may repeat freely — under different scopes or the same
  // one; each is an independent callback (a versatile weapon's two
  // listattacks offers). Every other key appears once per card.
  if (IsHookKey(key)) {
    if (!scope) scope = strdup(SCOPE_WORDS[card->kind == 'S' ? SCOPE_PREPARED_WORD : 0]);
  } else if (strcmp(key, "state") != 0 && !AttrKey(key)) {
    // a key from before the format froze: name what replaced it
    static const char *legacy[][2] = {
      {"viewpriority", "the Features page derives its order"},
      {"editactions", "pools and choices put themselves in the Edit menu"},
      {"repeatable", "policy: many"}, {"universal", "a level and no class"},
      {"repeatlevels", "level takes a list"},
      {"onunconcentrate", "Concentration is its effects' Source"},
      {"onrefresh", "nothing"}, {"type", "category"},
      {"gold", "price; an origin card's gold is \"Gold\" n in contains"},
      {"featoffers", "prereq"}, {"attrs", "flags"},
      {"bonus", "a weapon's or armor's variant +N"},
      {"onlevelup", "levelup.before / levelup.after"},
      {"onshortrest", "shortrest.start / shortrest.end"},
      {"onlongrest", "longrest.start / longrest.end"},
      {"preroll", "roll.before"}, {"postroll", "roll.after"},
      {"listattacks", "attack.list"}, {"castoffers", "cast.methods"},
      {"spellcast", "cast.after"}, {"damage", "damage.after"},
      {"predamage", "damage.before"}, {"preadd", "effect.before"},
      {"preparedspells", "spells.prepared"}, {"levelupactions", "a level-list feature's setup"},
      {"shortrestactions", "shortrest.rows"}, {"longrestactions", "longrest.rows"},
      {"background", "the background card grants its own features"},
      {"species", "the species card grants its own features"},
      {"class", "the class card grants its features (levels)"},
      {"subclass", "the subclass card grants its features (levels)"},
    };
    for (u32 i = 0; i < sizeof legacy / sizeof *legacy; i++) {
      if (strcmp(key, legacy[i][0]) == 0) {
        fprintf(stderr, "%s: \"%s\" in \"%s\" is gone: use %s\n", file, key,
                card->name, legacy[i][1]);
        exit(99);
      }
    }
    fprintf(stderr, "%s: unknown key \"%s\" in \"%s\" (inc/cardkeys.h)\n",
            file, key, card->name);
    exit(99);
  } else if (card->kind == 'F' && strcmp(key, "level") == 0) {
    fprintf(stderr, "%s: \"level\" in \"%s\" is gone: a feature's is levels\n",
            file, card->name);
    exit(99);
  } else if (scope) {
    fprintf(stderr, "%s: scope on non-hook key \"%s\" in \"%s\"\n",
            file, key, card->name);
    exit(99);
  } else {
    for (u32 i = 0; i < VecCount(card->fields); i++) {
      if (strcmp(card->fields[i].key, key) == 0) {
        fprintf(stderr, "%s: duplicate field \"%s\" in \"%s\"\n",
                file, key, card->name);
        exit(99);
      }
    }
  }
  Field field = {key, scope, value};
  VecPush(card->fields, field);
}

static CardSrc *ParseCardFile(char *path)
{
  u32 size = FileSize(path);
  FILE *f = fopen(path, "rb");
  char *data = malloc(size + 1);
  fread(data, size, 1, f);
  fclose(f);
  data[size] = 0;
  // the ROM font is MacRoman: transcode the whole UTF-8 source before any
  // parsing, so names, code text (stored verbatim and evaluated at
  // runtime), field values, and descriptions all hash and store the same
  // bytes. One site — downstream stages must never transcode again
  // (MacRoman bytes aren't valid UTF-8).
  size = MacRomanize(data, data, size);
  data[size] = 0;

  CardSrc *cards = 0;
  CardSrc cur = {0};
  bool inCard = false, inDesc = false;
  char **lastSlot = 0;  // continuation target: the previous field's value

  char *line = data;
  while (line && *line) {
    char *nl = strchr(line, '\n');
    char *end = nl ? nl : line + strlen(line);

    if (line[0] == '=') {
      // "=<kind> <name>": the kind letter in column two
      char kind = line[1];
      if (kind != 'S' && kind != 'F' && kind != 'I' && kind != 'E') {
        fprintf(stderr, "%s: unknown card kind \"=%c\"\n", path, kind);
        exit(99);
      }
      if (inCard) VecPush(cards, cur);
      memset(&cur, 0, sizeof(cur));
      cur.kind = kind;
      cur.name = TrimDup(line + 2, end);
      if (!cur.name[0]) {
        fprintf(stderr, "%s: card with no name\n", path);
        exit(99);
      }
      inCard = true;
      inDesc = false;
      lastSlot = 0;
    } else if (inCard && !inDesc && line[0] == '#') {
      // comment: stripped at compile, zero payload bytes
    } else if (inCard && !inDesc && line == end) {
      inDesc = true;  // blank line ends the metadata block
      lastSlot = 0;
    } else if (inCard && !inDesc && (line[0] == ' ' || line[0] == '\t')) {
      // indented continuation of the previous field's value
      if (!lastSlot || !*lastSlot) {
        fprintf(stderr, "%s: continuation line with no field in \"%s\"\n",
                path, cur.name);
        exit(99);
      }
      char *add = TrimDup(line, end);
      char *joined = malloc(strlen(*lastSlot) + 1 + strlen(add) + 1);
      sprintf(joined, "%s\n%s", *lastSlot, add);
      free(*lastSlot);
      free(add);
      *lastSlot = joined;
    } else if (inCard && !inDesc) {
      char *colon = memchr(line, ':', end - line);
      if (!colon) {
        fprintf(stderr, "%s: bad field line in \"%s\"\n", path, cur.name);
        exit(99);
      }
      char *key = TrimDup(line, colon);
      char *value = TrimDup(colon + 1, end);
      char *scope = NULL;
      char *comma = strchr(key, ',');
      if (comma) {           // "key, scope"
        char *scopeStart = comma + 1;
        while (*scopeStart == ' ' || *scopeStart == '\t') scopeStart++;
        scope = strdup(scopeStart);
        char *keyEnd = comma;
        while (keyEnd > key && (keyEnd[-1] == ' ' || keyEnd[-1] == '\t')) keyEnd--;
        *keyEnd = 0;
        if (!IsScopeWord(scope)) {
          fprintf(stderr, "%s: unknown scope \"%s\" on \"%s\" in \"%s\"\n",
                  path, scope, key, cur.name);
          exit(99);
        }
      }
      AddField(&cur, key, scope, value, path);
      lastSlot = &cur.fields[VecCount(cur.fields) - 1].value;
    } else if (inDesc) {
      for (char *c = line; c < end; c++) {
        if (*c != '\r') VecPush(cur.desc, *c);
      }
      VecPush(cur.desc, '\n');
    }

    line = nl ? nl + 1 : 0;
  }
  if (inCard) VecPush(cards, cur);
  if (!cards) {
    fprintf(stderr, "%s: no card definitions\n", path);
    exit(99);
  }
  free(data);
  return cards;
}

// emit helpers over a u8 vec ------------------------------------------------

static void W8(u8 **out, u8 v)   { VecPush(*out, v); }
static void W32(u8 **out, u32 v)
{
  VecPush(*out, v & 0xFF);
  VecPush(*out, (v >> 8) & 0xFF);
  VecPush(*out, (v >> 16) & 0xFF);
  VecPush(*out, (v >> 24) & 0xFF);
}
static void W16(u8 **out, u32 v)
{
  VecPush(*out, v & 0xFF);
  VecPush(*out, (v >> 8) & 0xFF);
}
static void WStr(u8 **out, char *s)
{
  do { VecPush(*out, *s); } while (*s++);
}

/*
The state entry: `{ slot: value, … }` (guide §D.1). A value is an integer, a
quoted string (stored as its hash, its text unless the symbol table holds
it), a list `{ … }` of constants, or a pool `pool [max] reset [regain]`
(the quotes packed as code). Parsed into slot records.
*/
typedef struct { i32 *elems; char **texts; } ListOut;
static ListOut ParseList(char *s, char *file, char *card);
static char *PackCode(char *src, char *file, char *card);
static bool IsAlnum(char c);

typedef struct {
  u32 name;
  u32 value;
  u8 type;       // VALUE_INT, _STRING, _LIST or _POOL
  u8 reset;      // a pool's: 0 turn, 1 short, 2 long, 3 never
  char *text;    // a string's text, or nil
  ListOut list;  // a list's elements
  char *max;     // a pool's quotes, packed
  char *regain;
} SlotPair;

static char *SkipSpace(char *s)
{
  while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') s++;
  return s;
}

// the end of a top-level item: the next comma outside brackets and strings
static char *ItemEnd(char *s)
{
  i32 depth = 0;
  for (; *s; s++) {
    if (*s == '"') {
      for (s++; *s && *s != '"'; s++) {}
      if (!*s) return s;
    } else if (*s == '[' || *s == '{') depth++;
    else if (*s == ']' || *s == '}') depth--;
    else if (*s == ',' && depth == 0) return s;
  }
  return s;
}

// a bracketed quote's body, NUL-terminated in place; *s moves past it
static char *TakeQuote(char **s, char *file, char *card, char *name)
{
  char *p = SkipSpace(*s);
  if (*p != '[') goto bad;
  char *body = ++p;
  for (i32 depth = 1; *p; p++) {
    if (*p == '"') { for (p++; *p && *p != '"'; p++) {} if (!*p) break; }
    else if (*p == '[') depth++;
    else if (*p == ']' && --depth == 0) { *p = 0; *s = p + 1; return body; }
  }
bad:
  fprintf(stderr, "%s: pool \"%s\" needs a quote in \"%s\"\n", file, name, card);
  exit(99);
}

static SlotPair ParsePool(char *s, char *file, char *card, char *name)
{
  SlotPair pair = {0};
  pair.type = VALUE_POOL;
  pair.max = PackCode(TakeQuote(&s, file, card, name), file, card);
  s = SkipSpace(s);
  static const char *resets[] = {"turn", "short", "long", "never"};
  u32 r = 0;
  for (; r < 4; r++) {
    u32 n = strlen(resets[r]);
    if (strncmp(s, resets[r], n) == 0 && !IsAlnum(s[n])) { s += n; break; }
  }
  if (r == 4) {
    fprintf(stderr, "%s: pool \"%s\" needs a reset (turn, short, long, never) "
            "in \"%s\"\n", file, name, card);
    exit(99);
  }
  pair.reset = (u8)r;
  s = SkipSpace(s);
  if (*s == '[') pair.regain = PackCode(TakeQuote(&s, file, card, name), file, card);
  if (*SkipSpace(s)) {
    fprintf(stderr, "%s: pool \"%s\" has extra text in \"%s\"\n", file, name, card);
    exit(99);
  }
  return pair;
}

static SlotPair *ParseState(char *value, char *file, char *card)  // vec
{
  char *s = SkipSpace(value);
  char *close = strrchr(s, '}');
  if (*s != '{' || !close) {
    fprintf(stderr, "%s: state must be { slot: value, ... } in \"%s\"\n",
            file, card);
    exit(99);
  }
  *close = 0;
  s++;

  SlotPair *pairs = 0;
  for (char *item = SkipSpace(s); *item; ) {
    char *end = ItemEnd(item);
    bool last = *end == 0;
    *end = 0;
    char *colon = strchr(item, ':');
    char *name = colon ? TrimDup(item, colon) : NULL;
    if (!name || !name[0]) {
      fprintf(stderr, "%s: bad state slot in \"%s\"\n", file, card);
      exit(99);
    }
    char *val = TrimDup(colon + 1, end);
    SlotPair pair = {0};
    if (IsInteger(val)) {
      pair.type = VALUE_INT;
      pair.value = (u32)atoi(val);
    } else if (val[0] == '"' && strlen(val) >= 2 && val[strlen(val)-1] == '"') {
      val[strlen(val)-1] = 0;
      pair.type = VALUE_STRING;
      pair.value = Hash(val + 1, strlen(val + 1));
      // a known string needs no text in the card
      if (SymbolIndex(SYMBOL_STRING, val + 1, strlen(val + 1)) < 0) {
        pair.text = strdup(val + 1);
      }
    } else if (val[0] == '{') {
      pair.type = VALUE_LIST;
      pair.list = ParseList(val, file, card);
      pair.value = VecCount(pair.list.elems);
    } else if (strncmp(val, "pool", 4) == 0 && !IsAlnum(val[4])) {
      pair = ParsePool(val + 4, file, card, name);
    } else {
      fprintf(stderr, "%s: state value for \"%s\" must be a number, a string, "
              "a list or a pool in \"%s\"\n", file, name, card);
      exit(99);
    }
    pair.name = Hash(name, strlen(name));
    VecPush(pairs, pair);
    free(name);
    free(val);
    if (last) break;
    item = SkipSpace(end + 1);
  }

  if (VecCount(pairs) > 255) {
    fprintf(stderr, "%s: too many state slots in \"%s\"\n", file, card);
    exit(99);
  }
  return pairs;
}

// the description, trimmed, as an embedded resource data block — LZSS when
// that's smaller, else uncompressed. Returns false (emitting nothing)
// when empty: no description is a descOffset of 0.
static bool EmitDescription(u8 **out, CardSrc *card)
{
  // trim surrounding blank lines and terminate
  u32 lead = 0;
  while (lead < VecCount(card->desc) && card->desc[lead] == '\n') lead++;
  if (lead) {
    memmove(card->desc, card->desc + lead, VecCount(card->desc) - lead);
    RawVecCount(card->desc) -= lead;
  }
  while (VecCount(card->desc) > 0 && card->desc[VecCount(card->desc)-1] == '\n') {
    RawVecCount(card->desc)--;
  }

  if (VecCount(card->desc) == 0) return false;
  VecPush(card->desc, 0);  // GetDescription serves a C string
  u32 rawLen = VecCount(card->desc);

  u8 *packed;
  u32 packedSize = CompressLZSS(card->desc, rawLen, &packed);
  if (packedSize < sizeof(u32) + rawLen) {
    for (u32 i = 0; i < packedSize; i++) VecPush(*out, packed[i]);
  } else {
    W32(out, ResHeader(rawLen, Uncompressed, 0));
    for (u32 i = 0; i < rawLen; i++) VecPush(*out, (u8)card->desc[i]);
  }
  free(packed);
  return true;
}

// backpatch a u16 at an absolute vec position
static void P16(u8 *out, u32 at, u32 v)
{
  out[at] = v & 0xFF;
  out[at+1] = (v >> 8) & 0xFF;
}

// a pool offset, checked against the record's u16 reach
static u32 PoolOffset(u8 **out, u32 cardAt, char *file, char *card)
{
  u32 off = VecCount(*out) - cardAt;
  if (off > 0xFFFF) {
    fprintf(stderr, "%s: card \"%s\" too large (64KB offsets)\n", file, card);
    exit(99);
  }
  return off;
}

/*
Packed code ("card format.md", "Code"): minified, with every trap, stat and
string in the symbol table written as a reference ('xx). A token that would
merge with the next one (a name or number before a letter or digit) keeps
one space.
*/
static const char REFS[] = REF_ALPHABET;

static void PutRef(char **out, i32 n)
{
  VecPush(*out, '\'');
  VecPush(*out, REFS[n / 64]);
  VecPush(*out, REFS[n % 64]);
}

static bool IsAlnum(char c)
{
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

static bool IsLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

enum { TOK_NONE, TOK_NUMBER, TOK_NAME, TOK_OTHER };

// a separator between tokens that would otherwise read as one
static void Separate(char **out, u32 prev, char next)
{
  if ((prev == TOK_NUMBER && next >= '0' && next <= '9')
      || (prev == TOK_NAME && IsAlnum(next))) {
    VecPush(*out, ' ');
  }
}

static bool frozenBuild = false;  // packing one card against a fixed table

static char *PackCode(char *src, char *file, char *card)
{
  char *out = 0;
  u32 prev = TOK_NONE;
  char *s = src;
  while (*s) {
    char c = *s;
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
      s++;
      continue;
    }
    if (c == '\'') {
      fprintf(stderr, "%s: \"'\" in the code of \"%s\" (references are packed, "
              "never written)\n", file, card);
      exit(99);
    }
    if (c == '"') {
      char *start = s + 1;
      char *end = strchr(start, '"');
      if (!end) {
        fprintf(stderr, "%s: unterminated string in \"%s\"\n", file, card);
        exit(99);
      }
      i32 n = SymbolIndex(SYMBOL_STRING, start, end - start);
      if (n >= 0) {
        PutRef(&out, n);
      } else {
        for (char *k = s; k <= end; k++) VecPush(out, *k);
      }
      prev = TOK_OTHER;
      s = end + 1;
      continue;
    }
    if (c == '^') {
      char *start = s + 1, *end = start;
      while (IsAlnum(*end)) end++;
      i32 n = SymbolIndex(SYMBOL_TRAP, start, end - start);
      if (n >= 0) {
        PutRef(&out, n);
        prev = TOK_OTHER;
      } else {
        for (char *k = s; k < end; k++) VecPush(out, *k);
        prev = TOK_NAME;
      }
      s = end;
      continue;
    }
    if (c >= '0' && c <= '9') {
      Separate(&out, prev, c);
      while (*s >= '0' && *s <= '9') VecPush(out, *s++);
      prev = TOK_NUMBER;
      continue;
    }
    if (IsLetter(c)) {
      char *start = s, *end = s;
      while (IsAlnum(*end)) end++;
      // a bare name is always a stat
      if (!frozenBuild && !KnownStat(start, end - start)) {
        fprintf(stderr, "%s: unknown stat \"%.*s\" in \"%s\"\n", file,
                (int)(end - start), start, card);
        exit(99);
      }
      i32 n = SymbolIndex(SYMBOL_STAT, start, end - start);
      if (n >= 0) {
        PutRef(&out, n);
        prev = TOK_OTHER;
      } else {
        Separate(&out, prev, c);
        for (char *k = start; k < end; k++) VecPush(out, *k);
        prev = TOK_NAME;
      }
      s = end;
      continue;
    }
    VecPush(out, c);  // an op
    prev = TOK_OTHER;
    s++;
  }
  VecPush(out, 0);
  return out;
}

// a string attribute or slot's text: none when the symbol table knows it
static char *StringText(char *s)
{
  return SymbolIndex(SYMBOL_STRING, s, strlen(s)) >= 0 ? NULL : s;
}

/*
A list value: `{ "a" "b" 3 }`, constants only — integers, and strings as
their hashes. In the pool it's a 4-aligned array of the elements, then the
texts of the strings the symbol table doesn't hold.
*/
static ListOut ParseList(char *s, char *file, char *card)
{
  ListOut list = {0, 0};
  while (*s == ' ' || *s == '\t') s++;
  if (*s++ != '{') goto bad;
  for (;;) {
    while (*s == ' ' || *s == '\t' || *s == '\n') s++;
    if (*s == '}') break;
    if (*s == '"') {
      char *start = ++s;
      while (*s && *s != '"') s++;
      if (!*s) goto bad;
      u32 len = s - start;
      VecPush(list.elems, (i32)Hash(start, len));
      if (SymbolIndex(SYMBOL_STRING, start, len) < 0) VecPush(list.texts, DupRange(start, s));
      s++;
    } else if (*s == '-' || (*s >= '0' && *s <= '9')) {
      VecPush(list.elems, (i32)strtol(s, &s, 10));
    } else {
      goto bad;
    }
  }
  return list;
bad:
  fprintf(stderr, "%s: a list must be { constants } in \"%s\"\n", file, card);
  exit(99);
}

typedef struct {
  const KeyDef *key;
  Field *field;
  u32 type;    // VALUE_*
  u32 value;
  char *pool;  // text written to the pool, or NULL
  ListOut list;  // a list's elements and texts
} AttrOut;

static void EmitCard(u8 **out, CardSrc *card, bool companion, char *file)
{
  u32 cardAt = VecCount(*out);  // all offsets measure from here

  // classify the fields: hooks and state to their tables, the rest attrs
  AttrOut *attrs = 0;  // vec
  Field **hookFields = 0;
  SlotPair *slots = 0;
  for (u32 i = 0; i < VecCount(card->fields); i++) {
    Field *f = &card->fields[i];
    if (strcmp(f->key, "state") == 0) {
      slots = ParseState(f->value, file, card->name);
      continue;
    }
    if (IsMsgKey(f->key)) {  // the first stands for all of them (one hook)
      bool first = true;
      for (u32 k = 0; k < i; k++) first = first && !IsMsgKey(card->fields[k].key);
      if (first) VecPush(hookFields, f);
      continue;
    }
    if (IsHookKey(f->key)) {
      VecPush(hookFields, f);
      continue;
    }
    AttrOut a = {AttrKey(f->key), f, 0, 0, NULL, {0, 0}};
    u32 kt = a.key->type;
    if (kt == SHAPE) kt = IsInteger(f->value) ? INT : STRING;
    // `level`, `price`: one integer, or a list (`4 8 12 16`)
    char wrapped[256];
    if (kt == INTS) {
      kt = IsInteger(f->value) ? INT : LIST;
      if (kt == LIST && f->value[0] != '{') {
        snprintf(wrapped, sizeof wrapped, "{%s}", f->value);
        f->value = strdup(wrapped);
      }
    }
    switch (kt) {
    case CODE:
      a.type = VALUE_CODE;
      a.pool = PackCode(f->value, file, card->name);
      break;
    case TEXT:
      a.type = VALUE_TEXT;
      a.pool = f->value;
      break;
    case STRING:
      a.type = VALUE_STRING;
      a.value = Hash(f->value, strlen(f->value));
      a.pool = StringText(f->value);
      break;
    case INT:
      if (!IsInteger(f->value)) {
        fprintf(stderr, "%s: \"%s\" must be a number in \"%s\"\n", file,
                f->key, card->name);
        exit(99);
      }
      a.type = VALUE_INT;
      a.value = (u32)atoi(f->value);
      break;
    case LIST:
      a.type = VALUE_LIST;
      if (f->value[0] != '{') {  // bare words (`classes: Sorcerer Wizard`)
        char *out = malloc(strlen(f->value) * 3 + 3), *o = out;
        *o++ = '{';
        for (char *w = strtok(f->value, " \t"); w; w = strtok(NULL, " \t")) {
          bool num = IsInteger(w);
          o += sprintf(o, num ? "%s " : "\"%s\" ", w);
        }
        *o++ = '}';
        *o = 0;
        f->value = out;
      }
      a.list = ParseList(f->value, file, card->name);
      a.value = VecCount(a.list.elems);
      break;
    case POLICY:
      a.type = VALUE_INT;
      if (strcmp(f->value, "unique") == 0) a.value = 0;
      else if (strcmp(f->value, "many") == 0) a.value = 1;
      else {
        fprintf(stderr, "%s: policy must be unique or many in \"%s\"\n",
                file, card->name);
        exit(99);
      }
      break;
    case FLAGS:
      a.type = VALUE_INT;
      a.value = card->kind == 'S' ? ParseAttrs(f->value, file, card->name)
                                  : ParseFlags(f->value, file, card->name);
      break;
    }
    VecPush(attrs, a);
  }
  CheckTimes(card, file);
  // a spell's M flag comes from its material component, never from `flags`
  if (card->kind == 'S' && FieldValue(card, "material")) {
    bool found = false;
    for (u32 i = 0; i < VecCount(attrs); i++) {
      if (attrs[i].key == AttrKey("flags")) { attrs[i].value |= 32; found = true; }
    }
    if (!found) {
      static Field mField = {"flags", NULL, "M"};
      AttrOut a = {AttrKey("flags"), &mField, VALUE_INT, 32, NULL, {0, 0}};
      VecPush(attrs, a);
    }
  }
  u32 numAttrs = VecCount(attrs);
  u32 numHooks = VecCount(hookFields);
  u32 numSlots = VecCount(slots);
  if (numAttrs > 255 || numHooks > 255) {
    fprintf(stderr, "%s: too many attributes in \"%s\"\n", file, card->name);
    exit(99);
  }

  // items stack by their state (model.md "Items stack"), so they take no policy
  if (card->kind == 'I' && FieldValue(card, "policy")) {
    fprintf(stderr, "%s: \"%s\" is an item: items stack by their state, not policy\n",
            file, card->name);
    exit(99);
  }

  // the 16-byte header; length and descOffset backpatched
  W32(out, 0);
  W32(out, Hash(card->name, strlen(card->name)));
  W8(out, (u8)card->kind);
  W8(out, companion ? 1 : 0);  // flags: CARD_COMPANION
  W8(out, (u8)numAttrs);
  W8(out, (u8)numHooks);
  W8(out, (u8)numSlots);
  W8(out, 0);
  u32 descOffAt = VecCount(*out);
  W16(out, 0);

  // the tables; pool offsets backpatched as the pool is written
  u32 attrsAt = VecCount(*out);
  for (u32 i = 0; i < numAttrs; i++) {
    W8(out, (u8)attrs[i].key->number);
    W8(out, (u8)attrs[i].type);
    W16(out, 0);  // pool offset
    W32(out, attrs[i].value);
  }
  u32 hooksAt = VecCount(*out);
  for (u32 i = 0; i < numHooks; i++) {
    Field *f = hookFields[i];
    u32 scope = 0;
    for (u32 s = 0; s < sizeof(SCOPE_WORDS)/sizeof(*SCOPE_WORDS); s++) {
      if (strcmp(f->scope, SCOPE_WORDS[s]) == 0) scope = s;
    }
    W8(out, (u8)(IsMsgKey(f->key) ? MSG_HOOK : HookKey(f->key)->number));
    W8(out, (u8)scope);
    W16(out, 0);  // code offset
  }
  u32 slotsAt = VecCount(*out);
  for (u32 i = 0; i < numSlots; i++) {
    W32(out, slots[i].name);
    W32(out, slots[i].value);
    W16(out, 0);  // pool offset
    W8(out, slots[i].type);
    W8(out, slots[i].reset);
  }

  // the pool: the title first (the loader's CardTitle), then each attr's
  // text or code, each hook's code, each slot's text
  WStr(out, card->name);
  for (u32 i = 0; i < numAttrs; i++) {
    if (attrs[i].type == VALUE_LIST && attrs[i].value) {
      while ((VecCount(*out) - cardAt) % 4) W8(out, 0);
      P16(*out, attrsAt + i*8 + 2, PoolOffset(out, cardAt, file, card->name));
      for (u32 e = 0; e < VecCount(attrs[i].list.elems); e++) W32(out, (u32)attrs[i].list.elems[e]);
      for (u32 e = 0; e < VecCount(attrs[i].list.texts); e++) WStr(out, attrs[i].list.texts[e]);
    }
    if (!attrs[i].pool) continue;
    P16(*out, attrsAt + i*8 + 2, PoolOffset(out, cardAt, file, card->name));
    WStr(out, attrs[i].pool);
  }
  for (u32 i = 0; i < numHooks; i++) {
    P16(*out, hooksAt + i*4 + 2, PoolOffset(out, cardAt, file, card->name));
    if (IsMsgKey(hookFields[i]->key)) {
      // the msg hook: name, code, for each message in order; an empty name ends
      for (u32 k = 0; k < VecCount(card->fields); k++) {
        Field *m = &card->fields[k];
        if (!IsMsgKey(m->key)) continue;
        WStr(out, m->key + 4);
        char *code = PackCode(m->value, file, card->name);
        WStr(out, code);
        FreeVec(code);
      }
      W8(out, 0);
      continue;
    }
    char *code = PackCode(hookFields[i]->value, file, card->name);
    WStr(out, code);
    FreeVec(code);
  }
  for (u32 i = 0; i < numSlots; i++) {
    SlotPair *sl = &slots[i];
    if (sl->type == VALUE_LIST && sl->value) {
      while ((VecCount(*out) - cardAt) % 4) W8(out, 0);
      P16(*out, slotsAt + i*12 + 8, PoolOffset(out, cardAt, file, card->name));
      for (u32 e = 0; e < VecCount(sl->list.elems); e++) W32(out, (u32)sl->list.elems[e]);
      for (u32 e = 0; e < VecCount(sl->list.texts); e++) WStr(out, sl->list.texts[e]);
    } else if (sl->type == VALUE_POOL) {
      // offset: the max quote; value: the regain quote's offset, 0 = all
      P16(*out, slotsAt + i*12 + 8, PoolOffset(out, cardAt, file, card->name));
      WStr(out, sl->max);
      if (sl->regain) {
        u32 at = PoolOffset(out, cardAt, file, card->name);
        P16(*out, slotsAt + i*12 + 4, at);
        WStr(out, sl->regain);
      }
    } else if (sl->text) {
      P16(*out, slotsAt + i*12 + 8, PoolOffset(out, cardAt, file, card->name));
      WStr(out, sl->text);
    }
  }

  // pad so the description's header is 4-aligned (the card start is)
  while ((VecCount(*out) - cardAt) % 4) W8(out, 0);
  u32 descOff = PoolOffset(out, cardAt, file, card->name);
  if (EmitDescription(out, card)) P16(*out, descOffAt, descOff);
  while ((VecCount(*out) - cardAt) % 4) W8(out, 0);

  u32 len = VecCount(*out) - cardAt;
  P16(*out, cardAt, len & 0xFFFF);
  P16(*out, cardAt + 2, len >> 16);

  for (u32 i = 0; i < numAttrs; i++) {
    if (attrs[i].type == VALUE_CODE) FreeVec(attrs[i].pool);
  }
  FreeVec(attrs);
  FreeVec(hookFields);
  FreeVec(slots);
}

#define PAYLOAD_VERSION 1

static u8 *EmitPayload(PayloadSrc *p)
{
  u8 *out = 0;
  u32 count = VecCount(p->cards);
  if (count > 255) {
    fprintf(stderr, "%s: too many cards in one payload\n", p->path);
    exit(99);
  }
  W8(&out, PAYLOAD_VERSION);
  W8(&out, (u8)count);  // card 0 is the primary
  W8(&out, 0);          // pad: card 0 starts 4-aligned
  W8(&out, 0);
  for (u32 i = 0; i < count; i++) {
    EmitCard(&out, &p->cards[i], i > 0, p->path);
  }
  return out;
}

typedef struct { char *name; u32 len; } SizeRow;
static SizeRow *sizes = 0;  // vec: every payload packed this build

u8 *PackCardFile(char *path, u32 *len)
{
  frozenBuild = true;
  PayloadSrc p = {0};
  p.path = path;
  p.cards = ParseCardFile(path);
  u8 *bytes = EmitPayload(&p);
  *len = VecCount(bytes);
  u8 *copy = malloc(*len);
  memcpy(copy, bytes, *len);
  FreeVec(bytes);
  return copy;
}

static int CompareSizes(const void *a, const void *b)
{
  return (int)((const SizeRow*)b)->len - (int)((const SizeRow*)a)->len;
}

void WriteCardSizes(char *path)
{
  FILE *f = fopen(path, "w");
  if (!f) return;
  qsort(sizes, VecCount(sizes), sizeof(SizeRow), CompareSizes);
  u32 total = 0;
  for (u32 i = 0; i < VecCount(sizes); i++) total += sizes[i].len;
  fprintf(f, "%u payloads, %u bytes, %u on average\n", VecCount(sizes), total,
          VecCount(sizes) ? total / VecCount(sizes) : 0);
  for (u32 i = 0; i < VecCount(sizes); i++) {
    fprintf(f, "%6u  %s\n", sizes[i].len, sizes[i].name);
  }
  fclose(f);
  fprintf(stderr, "  CARDS   %u payloads, %u bytes, largest %u (%s)\n", VecCount(sizes),
          total, VecCount(sizes) ? sizes[0].len : 0, VecCount(sizes) ? sizes[0].name : "");
}

static int ComparePayloads(const void *a, const void *b)
{
  const PayloadSrc *pa = a, *pb = b;
  if (pa->level != pb->level) return pa->level - pb->level;
  return strcmp(pa->cards[0].name, pb->cards[0].name);
}


// collect every card file under dirPath, recursing into category subfolders
// (res/Items/Weapons, res/Spells/3, …) — the folder tree is source-side
// organization only; the packed order is the (level, name) sort below, so it
// is independent of how the files are foldered
static void CollectCards(const char *dirPath, PayloadSrc **payloads)
{
  DIR *dir = opendir(dirPath);
  if (!dir) {
    fprintf(stderr, "PackCards: can't open folder %s\n", dirPath);
    exit(99);
  }
  struct dirent *ent;
  while ((ent = readdir(dir))) {
    if (ent->d_name[0] == '.') continue;
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", dirPath, ent->d_name);
    struct stat st;
    if (stat(path, &st) != 0) continue;
    if (S_ISDIR(st.st_mode)) {
      CollectCards(path, payloads);
      continue;
    }
    PayloadSrc p = {0};
    p.path = strdup(path);
    p.cards = ParseCardFile(path);
    char *level = FieldValue(&p.cards[0], "level");  // a spell's
    if (!level) level = FieldValue(&p.cards[0], "levels");  // a feature's first
    // a list level ("4 8 12 16") sorts by its first element
    while (level && (*level == '{' || *level == ' ')) level++;
    p.level = level ? atoi(level) : 0;
    VecPush(*payloads, p);
  }
  closedir(dir);
}

void PackCards(ResInfo *info)
{
  PayloadSrc *payloads = 0;
  CollectCards(info->path, &payloads);

  // database order: the primary's (level, name) — what listing pages show
  qsort(payloads, VecCount(payloads), sizeof(PayloadSrc), ComparePayloads);

  // names are interned (the title's the display name) and unique per kind
  // across the whole ROM (every PackCards call shares `seen`) — a spell and
  // its companion effect share a name by design, two effects don't
  static HashMap seen[4] = {EmptyHashMap, EmptyHashMap, EmptyHashMap, EmptyHashMap};
  for (u32 i = 0; i < VecCount(payloads); i++) {
    for (u32 c = 0; c < VecCount(payloads[i].cards); c++) {
      CardSrc *card = &payloads[i].cards[c];
      u32 kindSlot = card->kind == 'F' ? 0 : card->kind == 'E' ? 1
                   : card->kind == 'S' ? 2 : 3;
      u32 id = Hash(card->name, strlen(card->name));
      if (HashMapContains(&seen[kindSlot], id)) {
        fprintf(stderr, "%s: duplicate card \"%s\" (names are unique per "
                "kind across the ROM)\n", payloads[i].path, card->name);
        exit(99);
      }
      HashMapSet(&seen[kindSlot], id, 1);
    }
  }

  u32 contentSize = sizeof(u32);  // payload count
  for (u32 i = 0; i < VecCount(payloads); i++) {
    payloads[i].bytes = EmitPayload(&payloads[i]);
    payloads[i].len = VecCount(payloads[i].bytes);
    SizeRow row = {payloads[i].cards[0].name, payloads[i].len};
    VecPush(sizes, row);
    contentSize += sizeof(u32) + Align(payloads[i].len, 4);
  }

  info->size = sizeof(u32) + contentSize;
  info->data = calloc(1, info->size);
  WriteHeader(info->data, ResHeader(contentSize, Uncompressed, 0));

  u8 *out = info->data + sizeof(u32);
  u32 count = VecCount(payloads);
  memcpy(out, &count, sizeof(u32));
  out += sizeof(u32);
  for (u32 i = 0; i < count; i++) {
    memcpy(out, &payloads[i].len, sizeof(u32));
    out += sizeof(u32);
    memcpy(out, payloads[i].bytes, payloads[i].len);
    out += Align(payloads[i].len, 4);  // calloc'd: padding is already zero
  }
}

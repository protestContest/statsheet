#include "kit.h"

void ClearStr(char *str)
{
  while (*str != 0) *str++ = 0;
}

u32 StrLen(char *s)
{
  u32 len = 0;
  while (*s) {
    len++;
    s++;
  }
  return len;
}

u32 NumDigits(i32 num, i32 base)
{
  u32 digits = 0;
  if (num == 0) return 1;
  if (num < 0) {
    digits = 1;
    num = -num;
  }
  while (num > 0) {
    num /= base;
    digits++;
  }
  return digits;
}

// writes n's digits in base, most significant first; returns the end
static char *UnsignedToString(u32 n, u32 base, char *str)
{
  u32 numDigits = 1;
  for (u32 m = n / base; m > 0; m /= base) numDigits++;
  for (u32 i = 0; i < numDigits; i++) {
    u32 digit = n % base;
    str[numDigits-i-1] = (char)((digit < 10) ? digit + '0' : digit - 10 + 'A');
    n /= base;
  }
  return str + numDigits;
}

char *NumToString(i32 num, char *str)
{
  // the magnitude as unsigned, so INT_MIN has one
  u32 n = (u32)num;
  if (num < 0) {
    *str++ = '-';
    n = 0u - n;
  }
  return UnsignedToString(n, 10, str);
}

char *HexToString(i32 num, char *str)
{
  if (num == 0) {
    *str = '0';
    *(str+1) = '0';
    return str+2;
  }
  return UnsignedToString((u32)num, 16, str);
}

char *FormatStr(char *buf, char *str, u32 max)
{
  u32 len = StrLen(str);
  while (max > 0) {
    if (*buf == '^') {
      if (max < len) return 0;
      Copy(buf + 1, buf + len, max - len);
      Copy(str, buf, len);
      return buf + len;
    }
    buf++;
    max--;
  }
  return buf;
}

char *FormatInt(char *buf, i32 num, u32 strLen)
{
  u32 numDigits = NumDigits(num, 10);
  while (strLen > 0) {
    if (*buf == '^') {
      if (strLen < numDigits) return 0;
      Copy(buf + 1, buf + numDigits, strLen - numDigits);
      return NumToString(num, buf);
    }
    buf++;
    strLen--;
  }
  return buf;
}

// appends s at cur without passing end (the buffer's last byte, kept for
// the NUL); always terminates; returns the new end of the text
char *StrAppend(char *cur, char *end, char *s)
{
  while (*s && cur < end) *cur++ = *s++;
  *cur = 0;
  return cur;
}

char *StrCat(char *a, char *b)
{
  u32 alen = StrLen(a);
  u32 blen = StrLen(b);
  Copy(b, a+alen, blen);
  return a + alen + blen;
}

u32 ParseInt(char **s)
{
  u32 n = 0;
  while (IsDigit(**s)) {
    n = n*10 + **s - '0';
    (*s)++;
  }
  return n;
}

bool StrEq(char *s1, char *s2)
{
  while (*s1 && *s2 && *s1 == *s2) {
    s1++;
    s2++;
  }
  return *s1 == *s2;
}

i32 CompareStr(char *s1, char *s2)
{
  while (*s1 && *s2 && *s1 == *s2) {
    s1++;
    s2++;
  }
  return *s1 - *s2;
}

/*
Interned strings: a string's hash to its address, wherever the bytes live.
The Strings resource — the ROM's strings, NUL-terminated back to back — is
walked in on first use; card strings and C literals register through
RegisterString. Once boot has registered its strings (the ROM's, the cards',
the saved pool's), FreezeStrings packs them into an array sorted by hash,
exactly sized and binary-searched, and the map holds only what play adds: a
map keeps a quarter of its buckets empty and doubles to grow, so the boot
strings in it cost three times as much.
*/
typedef struct { u32 hash; char *str; } FrozenString;
static FrozenString *frozen;  // sorted by hash; nil before FreezeStrings
static u32 numFrozen;
static HashMap strMap = EmptyHashMap;
static bool strsLoaded = false;

static char *FindFrozen(u32 hash)
{
  u32 lo = 0, hi = numFrozen;
  while (lo < hi) {
    u32 mid = (lo + hi)/2;
    if (frozen[mid].hash == hash) return frozen[mid].str;
    if (frozen[mid].hash < hash) lo = mid + 1; else hi = mid;
  }
  return nil;
}

// the text for a hash: play's strings, then boot's
static char *Find(u32 hash)
{
  u32 addr;
  if (HashMapFetch(&strMap, hash, &addr)) return (char*)addr;
  return FindFrozen(hash);
}

// maps a resident string's hash to it (no copy); a string already known
// keeps its first text. True when it was new.
bool RegisterString(char *str)
{
  u32 hash = Hash(str, StrLen(str));
  if (Find(hash)) return false;
  HashMapSet(&strMap, hash, (u32)str);
  return true;
}

// forgets a registered string whose text is going away (a discarded scan's:
// registered during play, so never a boot string)
void UnregisterString(u32 hash)
{
  HashMapDelete(&strMap, hash);
}

static void EnsureStrings(void)
{
  if (strsLoaded) return;
  strsLoaded = true;
  if (HasResource("Strings")) {
    char *cur = GetResource("Strings");
    char *end = cur + ResourceSize("Strings");
    while (cur < end) {
      RegisterString(cur);
      cur += StrLen(cur) + 1;
    }
  }
}

// Interns a string that may not be NUL-terminated (e.g. an inline string in
// an expression): already-known strings cost nothing, new ones are copied.
// Returns the string's hash.
u32 InternString(char *str, u32 len)
{
  EnsureStrings();
  u32 hash = Hash(str, len);
  if (!Find(hash)) {
    char *copy = Alloc(len + 1);
    Copy(str, copy, len);
    copy[len] = 0;
    HashMapSet(&strMap, hash, (u32)copy);
  }
  return hash;
}

char *GetString(u32 hash)
{
  EnsureStrings();
  char *found = Find(hash);
  u32 addr;
  if (!found) {
    // an unregistered hash must never crash the table over a display
    // string (this was an Assert — every GetString site was a potential
    // crash). Register a hex placeholder UNDER the hash: a stable
    // pointer callers may hold, idempotent on repeats, visibly wrong on
    // screen; the log still names it for the authoring loop.
    // Placeholders live in their own map, so they never count as live
    // strings (the save's string scan asks LookupString).
    static HashMap placeholders = EmptyHashMap;
    if (HashMapFetch(&placeholders, hash, &addr)) return (char*)addr;
    Log("GetString: unregistered hash follows");
    LogNum((i32)hash);
    char *ph = Alloc(10);
    ph[0] = '#';
    for (u32 i = 0; i < 8; i++) {
      u32 nib = (hash >> (28 - 4*i)) & 0xF;
      ph[1 + i] = nib < 10 ? (char)('0' + nib) : (char)('A' + nib - 10);
    }
    ph[9] = 0;
    HashMapSet(&placeholders, hash, (u32)ph);
    return ph;
  }
  return found;
}

/*
Packs the strings registered so far (boot's) into the sorted array, and
leaves the map empty with room for `extra` more: called once boot has
registered everything, while the heap is unfragmented. Strings frozen here
are never unregistered (only a discarded scan's are, which play adds).
*/
void FreezeStrings(u32 extra)
{
  EnsureStrings();
  Assert(!frozen);
  numFrozen = strMap.count;
  frozen = Alloc((numFrozen ? numFrozen : 1) * sizeof(FrozenString));
  u32 cursor = 0, key, value, n = 0;
  while (HashMapNext(&strMap, &cursor, &key, &value)) {
    frozen[n++] = (FrozenString){key, (char*)value};
  }
  // a shell sort: a few thousand entries, once
  static const u32 gaps[] = {701, 301, 132, 57, 23, 10, 4, 1};
  for (u32 g = 0; g < ArrayCount(gaps); g++) {
    for (u32 i = gaps[g]; i < numFrozen; i++) {
      FrozenString e = frozen[i];
      u32 j = i;
      for (; j >= gaps[g] && frozen[j - gaps[g]].hash > e.hash; j -= gaps[g]) frozen[j] = frozen[j - gaps[g]];
      frozen[j] = e;
    }
  }
  DestroyHashMap(&strMap);
  HashMapReserve(&strMap, extra);
}

// GetString's non-asserting sibling: the text for a hash, or nil when
// unknown — the save layer asks "is this stored value a live string?"
char *LookupString(u32 hash)
{
  EnsureStrings();
  return Find(hash);
}

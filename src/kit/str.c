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
Interned strings: one map from a string's hash to its address, wherever the
bytes live. The Strings resource — the ROM's strings, NUL-terminated back to
back — is walked into the map on first use; card strings and C literals
register through RegisterString.
*/
static HashMap strMap = EmptyHashMap;
static bool strsLoaded = false;

// maps a resident string's hash to it (no copy); a string already known
// keeps its first text. True when it was new.
bool RegisterString(char *str)
{
  u32 hash = Hash(str, StrLen(str));
  if (HashMapContains(&strMap, hash)) return false;
  HashMapSet(&strMap, hash, (u32)str);
  return true;
}

// forgets a registered string whose text is going away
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
  if (!HashMapContains(&strMap, hash)) {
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
  u32 addr;
  if (!HashMapFetch(&strMap, hash, &addr)) {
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
  return (char*)addr;
}

// Grows the string table once, to fit `extra` more strings than it holds:
// called after boot registration, while the heap is unfragmented, so play
// rarely needs the doubled table as one new block while the old is live.
void ReserveStrings(u32 extra)
{
  EnsureStrings();
  HashMapReserve(&strMap, strMap.count + extra);
}

// GetString's non-asserting sibling: the text for a hash, or nil when
// unknown — the save layer asks "is this stored value a live string?"
char *LookupString(u32 hash)
{
  EnsureStrings();
  u32 addr;
  return HashMapFetch(&strMap, hash, &addr) ? (char*)addr : nil;
}

#pragma once

// UTF-8 -> MacRoman, dst may alias src (output never longer); returns the
// new length. The ROM font indexes MacRoman bytes, so every displayable
// character must transcode to one — a codepoint with no MacRoman form (or
// invalid UTF-8) is a build error naming the offending text.
u32 MacRomanize(char *dst, char *src, u32 len);

u32 AddString(char *str, u32 len);
u32 GetStrings(char **strings);
u32 NumDigits(i32 num, i32 base);
char *NumToString(i32 num, char *str);

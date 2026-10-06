#include "harness.h"
#include <string.h>

TEST(num_to_string)
{
  char buf[16] = {0};
  *NumToString((i32)0x80000000, buf) = 0;
  CHECK(strcmp(buf, "-2147483648") == 0);
  *NumToString(-42, buf) = 0;
  CHECK(strcmp(buf, "-42") == 0);
  *NumToString(7, buf) = 0;
  CHECK(strcmp(buf, "7") == 0);
}

TEST(hex_to_string)
{
  char buf[16] = {0};
  *HexToString((i32)0xDEADBEEF, buf) = 0;
  CHECK(strcmp(buf, "DEADBEEF") == 0);
  *HexToString(0x1F, buf) = 0;
  CHECK(strcmp(buf, "1F") == 0);
}

// deleting from a run of colliding keys keeps every other key findable and
// the count right
TEST(hashmap_delete)
{
  HashMap map = EmptyHashMap;
  InitHashMap(&map);
  for (u32 i = 1; i <= 40; i++) HashMapSet(&map, i * 64, i);
  for (u32 i = 1; i <= 40; i += 3) HashMapDelete(&map, i * 64);
  for (u32 i = 1; i <= 40; i++) {
    bool deleted = (i - 1) % 3 == 0;
    CHECK_EQ(HashMapContains(&map, i * 64), !deleted);
    if (!deleted) CHECK_EQ(HashMapGet(&map, i * 64), i);
  }
  CHECK_EQ(map.count, 40 - 14);
  for (u32 i = 1; i <= 40; i++) HashMapDelete(&map, i * 64);
  CHECK_EQ(map.count, 0);
  CHECK(!HashMapContains(&map, 12345));  // terminates on an empty table
}

TEST(unsigned_divide)
{
  u32 r;
  CHECK_EQ(UDivMod(0xFFFFFFFF, 10, &r), 429496729);
  CHECK_EQ(r, 5);
  CHECK_EQ(UDivMod(0x80000000, 3, &r), 715827882);
  CHECK_EQ(r, 2);
  CHECK_EQ(UDivMod(7, 0, &r), 0);
  CHECK_EQ(r, 0);
}

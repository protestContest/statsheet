#include "harness.h"

TEST(boots)
{
  CHECK(StatOf("PB") > 0);
}

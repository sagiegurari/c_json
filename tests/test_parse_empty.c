#include "test.h"


void test_impl(void)
{
  struct JsonValue *value;

  value = json_parse("");
  assert_true(value == NULL);

  value = json_parse("    ");
  assert_true(value == NULL);
}


int main(void)
{
  test_run(test_impl);
}


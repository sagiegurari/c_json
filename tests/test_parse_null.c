#include "test.h"


void test_impl(void)
{
  struct JsonValue *value = json_parse(NULL);

  assert_true(value == NULL);
}


int main(void)
{
  test_run(test_impl);
}


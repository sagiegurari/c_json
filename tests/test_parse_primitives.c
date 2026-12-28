#include "test.h"


void test_impl(void)
{
  struct JsonValue *value;

  value = json_parse("null");
  assert_true_with_description(value != NULL, "null not detected");
  assert_true_with_description(value->type == JSON_TYPE_NULL, "null type not set");
  json_release(value);

  value = json_parse("true");
  assert_true_with_description(value != NULL, "true not detected");
  assert_true_with_description(value->type == JSON_TYPE_BOOLEAN, "boolean type for true not set");
  assert_true_with_description(value->value->boolean, "boolean value not true");
  json_release(value);

  value = json_parse("false");
  assert_true_with_description(value != NULL, "false not detected");
  assert_true_with_description(value->type == JSON_TYPE_BOOLEAN, "boolean type for false not set");
  assert_true_with_description(!value->value->boolean, "boolean value not false");
  json_release(value);

  value = json_parse("0");
  assert_true_with_description(value != NULL, "number 0 not detected");
  assert_true_with_description(value->type == JSON_TYPE_NUMBER, "number type for 0 not set");
  assert_num_equal(value->value->number, 0);
  json_release(value);

  value = json_parse("12345");
  assert_true_with_description(value != NULL, "number 12345 not detected");
  assert_true_with_description(value->type == JSON_TYPE_NUMBER, "number type for 12345 not set");
  assert_num_equal(value->value->number, 12345);
  json_release(value);

  value = json_parse("123.45");
  assert_true_with_description(value != NULL, "number 123.45 not detected");
  assert_true_with_description(value->type == JSON_TYPE_NUMBER, "number type for 123.45 not set");
  assert_num_equal(value->value->number, 123.45L);
  json_release(value);

  value = json_parse("-12345");
  assert_true_with_description(value != NULL, "number -12345 not detected");
  assert_true_with_description(value->type == JSON_TYPE_NUMBER, "number type for -12345 not set");
  assert_num_equal(value->value->number, -12345);
  json_release(value);

  value = json_parse("\"first line\\n\\n"
                     "second line\\tafter tab\"");
  assert_true_with_description(value != NULL, "string not detected");
  assert_true_with_description(value->type == JSON_TYPE_STRING, "string type not set");
  assert_string_equal(value->value->string, "first line\n\n"
                      "second line\tafter tab");
  json_release(value);

  value = json_parse("null2");
  assert_true_with_description(value == NULL, "bad null value");

  value = json_parse("true2");
  assert_true_with_description(value == NULL, "bad true value");

  value = json_parse("false2");
  assert_true_with_description(value == NULL, "bad false value");

  value = json_parse("12345a");
  assert_true_with_description(value == NULL, "bad number value");

  value = json_parse("123.4.5");
  assert_true_with_description(value == NULL, "bad flat value");

  value = json_parse("--12345");
  assert_true_with_description(value == NULL, "bad negative number value");

  value = json_parse("\"abc");
  assert_true_with_description(value == NULL, "bad string value");

  value = json_parse("\"abc\\q\"");
  assert_true_with_description(value == NULL, "bad string value");

  value = json_parse(" 123 ");
  assert_true_with_description(value != NULL, "number with surrounding whitespaces not detected");
  assert_num_equal(value->value->number, 123);
  json_release(value);

  value = json_parse("1e3");
  assert_true_with_description(value != NULL, "exponent number not detected");
  assert_num_equal(value->value->number, 1000);
  json_release(value);

  value = json_parse("-2.5E-2");
  assert_true_with_description(value != NULL, "negative exponent number not detected");
  assert_num_equal(value->value->number, -0.025L);
  json_release(value);

  value = json_parse("\"a\\/b\"");
  assert_true_with_description(value != NULL, "escaped slash string not detected");
  assert_string_equal(value->value->string, "a/b");
  json_release(value);

  value = json_parse("-");
  assert_true_with_description(value == NULL, "bad lone minus value");

  value = json_parse("1.");
  assert_true_with_description(value == NULL, "bad trailing decimal point value");

  value = json_parse("01");
  assert_true_with_description(value == NULL, "bad leading zero value");

  value = json_parse("1e");
  assert_true_with_description(value == NULL, "bad empty exponent value");

  value = json_parse("1e+");
  assert_true_with_description(value == NULL, "bad signed empty exponent value");

  value = json_parse("-.5");
  assert_true_with_description(value == NULL, "bad missing integer part value");

  value = json_parse("\"\\u12G4\"");
  assert_true_with_description(value == NULL, "bad unicode escape value");
} /* test_impl */


int main(void)
{
  test_run(test_impl);
}


#include "json.h"
#include "stringbuffer.h"
#include "stringfn.h"
#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// private functions
static void _json_free(void *);
static void _json_release_json_array(struct Vector *);
static struct JsonValue *_json_create_null_value(void);
static struct JsonValue *_json_parse(char *, size_t /* length */, size_t * /* offset */);
static struct JsonValue *_json_parse_object(char *, size_t /* length */, size_t * /* offset */);
static struct JsonValue *_json_parse_array(char *, size_t /* length */, size_t * /* offset */);
static struct JsonValue *_json_parse_string(char *, size_t /* length */, size_t * /* offset */);
static struct JsonValue *_json_parse_number(char *, size_t /* length */, size_t * /* offset */);
static struct JsonValue *_json_parse_boolean(char *, size_t /* length */, size_t * /* offset */);
static struct JsonValue *_json_parse_null(char *, size_t /* length */, size_t * /* offset */);
static bool _json_skip_whitespaces(char *, size_t /* length */, size_t * /* offset */);
static bool _json_parse_object_key(struct HashTable *, char *, size_t /* length */, size_t * /* offset */);
static void _json_release_hashtable_key_value(char *, void *);
static bool _json_stringify(struct JsonValue *, struct StringBuffer *, bool /* multi line */, size_t /* indentation */, size_t /* current indentation */, bool /* skip indent */, struct StringBuffer * /* temporary work buffer */);
static bool _json_stringify_object(struct HashTable *, struct StringBuffer *, bool /* multi line */, size_t /* indentation */, size_t /* current indentation */, bool /* skip indent */, struct StringBuffer * /* work buffer */);
static bool _json_stringify_array(struct Vector *, struct StringBuffer *, bool /* multi line */, size_t /* indentation */, size_t /* current indentation */, bool /* skip indent */, struct StringBuffer * /* work buffer */);
static bool _json_stringify_string(char *, struct StringBuffer *);
static bool _json_stringify_number(long double, struct StringBuffer * /* output buffer */, struct StringBuffer * /* work buffer */);
static void _json_add_indentation(struct StringBuffer *, size_t /* indentation */);

struct JsonValue *json_parse(char *text)
{
  if (text == NULL)
  {
    return(NULL);
  }

  size_t length = strlen(text);
  if (!length)
  {
    return(NULL);
  }

  size_t           offset = 0;
  struct JsonValue *value = _json_parse(text, length, &offset);

  if (value == NULL)
  {
    return(NULL);
  }

  if (offset < length)
  {
    // skip trailing whitespaces
    _json_skip_whitespaces(text, length, &offset);
  }

  if (offset < length)
  {
    // we have some leftovers that we can't parse
    json_release(value);
    return(NULL);
  }

  return(value);
}


char *json_stringify(struct JsonValue *value)
{
  return(json_stringify_with_options(value, false /* multi line */, 0 /* indentation */));
}


char *json_stringify_with_options(struct JsonValue *value, bool multi_line, size_t indentation)
{
  if (value == NULL)
  {
    return(NULL);
  }

  struct StringBuffer *buffer      = stringbuffer_new();
  struct StringBuffer *work_buffer = stringbuffer_new_with_options(100, true);

  if (buffer == NULL || work_buffer == NULL)
  {
    if (buffer != NULL)
    {
      stringbuffer_release(buffer);
    }
    if (work_buffer != NULL)
    {
      stringbuffer_release(work_buffer);
    }
    return(NULL);
  }

  bool done = _json_stringify(value, buffer, multi_line, indentation, 0, false, work_buffer);
  stringbuffer_release(work_buffer);
  if (!done)
  {
    stringbuffer_release(buffer);
    return(NULL);
  }

  char *json_string = stringbuffer_to_string(buffer);
  stringbuffer_release(buffer);

  return(json_string);
}


char *json_prettify(char *value, bool multi_line, size_t indentation)
{
  struct JsonValue *parsed = json_parse(value);

  if (parsed == NULL)
  {
    return(NULL);
  }

  char *formatted = json_stringify_with_options(parsed, multi_line, indentation);

  json_release(parsed);

  return(formatted);
}


void json_release(struct JsonValue *value)
{
  if (value == NULL)
  {
    return;
  }

  if (value->value == NULL)
  {
    _json_free(value);
    return;
  }

  switch (value->type)
  {
  case JSON_TYPE_OBJECT:
    hashtable_release(value->value->object);
    break;

  case JSON_TYPE_ARRAY:
    _json_release_json_array(value->value->array);
    break;

  case JSON_TYPE_STRING:
    _json_free(value->value->string);
    break;

  default:
    // no need to release
    break;
  }

  _json_free(value->value);
  _json_free(value);
}


static void _json_free(void *value)
{
  if (value == NULL)
  {
    return;
  }

  free(value);
}


static void _json_release_json_array(struct Vector *array)
{
  if (array == NULL)
  {
    return;
  }

  size_t count = vector_size(array);
  for (size_t index = 0; index < count; index++)
  {
    struct JsonValue *value = vector_get(array, index);
    json_release(value);
  }
  vector_release(array);
}

static struct JsonValue *_json_create_null_value(void)
{
  struct JsonValue *value = malloc(sizeof(struct JsonValue));

  if (value == NULL)
  {
    return(NULL);
  }

  value->type  = JSON_TYPE_NULL;
  value->value = malloc(sizeof(union JsonValueUnion));

  if (value->value == NULL)
  {
    free(value);
    return(NULL);
  }

  return(value);
}

static struct JsonValue *_json_parse(char *text, size_t length, size_t *offset)
{
  if (text == NULL || !length || *offset >= length)
  {
    return(NULL);
  }

  // skip whitespaces
  if (!_json_skip_whitespaces(text, length, offset))
  {
    return(NULL);
  }

  // detect next value type
  if (text[*offset] == '{')
  {
    return(_json_parse_object(text, length, offset));
  }

  if (text[*offset] == '[')
  {
    return(_json_parse_array(text, length, offset));
  }

  if (text[*offset] == '-' || isdigit((unsigned char)text[*offset]))
  {
    return(_json_parse_number(text, length, offset));
  }

  if (text[*offset] == '"')
  {
    return(_json_parse_string(text, length, offset));
  }

  if (text[*offset] == 't' || text[*offset] == 'f')
  {
    return(_json_parse_boolean(text, length, offset));
  }

  if (text[*offset] == 'n')
  {
    return(_json_parse_null(text, length, offset));
  }

  return(NULL);
} /* _json_parse */

static struct JsonValue *_json_parse_object(char *text, size_t length, size_t *offset)
{
  if (text == NULL || (*offset + 2 > length) || text[*offset] != '{')
  {
    return(NULL);
  }

  *offset = *offset + 1;

  struct HashTable *object = hashtable_new();
  if (object == NULL)
  {
    return(NULL);
  }

  struct JsonValue *value = _json_create_null_value();
  if (value == NULL)
  {
    hashtable_release(object);
    return(NULL);
  }
  value->type          = JSON_TYPE_OBJECT;
  value->value->object = object;

  bool found_separator      = false;
  bool can_start_next_entry = true;
  bool found_end            = false;
  for ( ; *offset < length; *offset = *offset + 1)
  {
    // skip whitespaces
    if (!_json_skip_whitespaces(text, length, offset))
    {
      json_release(value);
      return(NULL);
    }

    size_t index = *offset;

    if (found_separator)
    {
      if (text[index] == '"')
      {
        if (!_json_parse_object_key(object, text, length, offset))
        {
          json_release(value);
          return(NULL);
        }

        // we are in next char now, but for loop will advance it one more, so go back 1
        *offset = *offset - 1;

        found_separator      = false;
        can_start_next_entry = false;
      }
      else
      {
        json_release(value);
        return(NULL);
      }
    }
    else if (text[index] == '}')
    {
      *offset   = *offset + 1;
      found_end = true;
      break;
    }
    else if (can_start_next_entry && text[index] == '"')
    {
      if (!_json_parse_object_key(object, text, length, offset))
      {
        json_release(value);
        return(NULL);
      }

      // we are in next char now, but for loop will advance it one more, so go back 1
      *offset = *offset - 1;

      can_start_next_entry = false;
      found_separator      = false;
    }
    else if (!can_start_next_entry && text[index] == ',')
    {
      found_separator      = true;
      can_start_next_entry = true;
    }
    else
    {
      json_release(value);
      return(NULL);
    }
  }

  if (!found_end)
  {
    json_release(value);
    return(NULL);
  }

  return(value);
} /* _json_parse_object */

static struct JsonValue *_json_parse_array(char *text, size_t length, size_t *offset)
{
  if (text == NULL || (*offset + 2 > length) || text[*offset] != '[')
  {
    return(NULL);
  }

  *offset = *offset + 1;

  struct Vector *array = vector_new_with_options(100 /* initial size */, true /* allow resize */);
  if (array == NULL)
  {
    return(NULL);
  }

  struct JsonValue *value = _json_create_null_value();
  if (value == NULL)
  {
    vector_release(array);
    return(NULL);
  }
  value->type         = JSON_TYPE_ARRAY;
  value->value->array = array;

  bool found_seperator = true;
  bool found_end       = false;
  for ( ; *offset < length; *offset = *offset + 1)
  {
    // skip whitespaces
    if (!_json_skip_whitespaces(text, length, offset))
    {
      json_release(value);
      return(NULL);
    }

    size_t index = *offset;

    if (text[index] == ']')
    {
      if (found_seperator && vector_size(array) > 0)
      {
        // trailing separator
        json_release(value);
        return(NULL);
      }
      *offset   = *offset + 1;
      found_end = true;
      break;
    }
    else if (text[index] == ',')
    {
      if (found_seperator)
      {
        json_release(value);
        return(NULL);
      }
      else
      {
        found_seperator = true;
      }
    }
    else if (found_seperator)
    {
      found_seperator = false;

      struct JsonValue *array_item = _json_parse(text, length, offset);
      if (array_item == NULL)
      {
        json_release(value);
        return(NULL);
      }

      if (!vector_push(array, array_item))
      {
        json_release(array_item);
        json_release(value);
        return(NULL);
      }

      // we are in next char now, but for loop will advance it one more, so go back 1
      *offset = *offset - 1;
    }
    else
    {
      json_release(value);
      return(NULL);
    }
  }

  if (!found_end)
  {
    json_release(value);
    return(NULL);
  }

  return(value);
} /* _json_parse_array */

static struct JsonValue *_json_parse_string(char *text, size_t length, size_t *offset)
{
  if (text == NULL || (*offset + 2 > length) || text[*offset] != '"')
  {
    return(NULL);
  }

  bool                in_escape = false;
  bool                found_end = false;
  size_t              end_index = 0;
  struct StringBuffer *buffer   = stringbuffer_new_with_options(100 /* initial size */, true /* allow resize */);
  if (buffer == NULL)
  {
    return(NULL);
  }

  for (size_t index = *offset + 1; index < length; index++)
  {
    char character = text[index];
    bool appended  = true;

    if (in_escape)
    {
      in_escape = false;

      if (character == 'b')
      {
        appended = stringbuffer_append(buffer, '\b');
      }
      else if (character == 'f')
      {
        appended = stringbuffer_append(buffer, '\f');
      }
      else if (character == 'n')
      {
        appended = stringbuffer_append(buffer, '\n');
      }
      else if (character == 'r')
      {
        appended = stringbuffer_append(buffer, '\r');
      }
      else if (character == 't')
      {
        appended = stringbuffer_append(buffer, '\t');
      }
      else if (character == '"')
      {
        appended = stringbuffer_append(buffer, '"');
      }
      else if (character == '\\')
      {
        appended = stringbuffer_append(buffer, '\\');
      }
      else if (character == '/')
      {
        appended = stringbuffer_append(buffer, '/');
      }
      else if (character == 'u')
      {
        // unicode escapes are kept as is, but must be followed by 4 hex digits
        if (index + 4 >= length ||
            !isxdigit((unsigned char)text[index + 1]) ||
            !isxdigit((unsigned char)text[index + 2]) ||
            !isxdigit((unsigned char)text[index + 3]) ||
            !isxdigit((unsigned char)text[index + 4]))
        {
          stringbuffer_release(buffer);
          return(NULL);
        }
        appended = stringbuffer_append_string(buffer, "\\u");
      }
      else
      {
        // invalid/unsupported escape
        stringbuffer_release(buffer);
        return(NULL);
      }
    }
    else if (character == '\\')
    {
      in_escape = true;
    }
    else if (character == '"')
    {
      found_end = true;
      end_index = index;
      break;
    }
    else
    {
      appended = stringbuffer_append(buffer, character);
    }

    if (!appended)
    {
      stringbuffer_release(buffer);
      return(NULL);
    }
  }

  if (!found_end)
  {
    stringbuffer_release(buffer);
    return(NULL);
  }

  struct JsonValue *value = _json_create_null_value();
  if (value == NULL)
  {
    stringbuffer_release(buffer);
    return(NULL);
  }

  value->type          = JSON_TYPE_STRING;
  value->value->string = stringbuffer_to_string(buffer);
  stringbuffer_release(buffer);

  if (value->value->string == NULL)
  {
    json_release(value);
    return(NULL);
  }

  *offset = end_index + 1;

  return(value);
} /* _json_parse_string */

static struct JsonValue *_json_parse_number(char *text, size_t length, size_t *offset)
{
  if (text == NULL || (*offset + 1 > length))
  {
    return(NULL);
  }

  size_t start = *offset;
  size_t index = start;

  if (index < length && text[index] == '-')
  {
    index = index + 1;
  }

  // integer part: 0 or [1-9][0-9]*
  if (index >= length || !isdigit((unsigned char)text[index]))
  {
    return(NULL);
  }
  if (text[index] == '0')
  {
    index = index + 1;
    if (index < length && isdigit((unsigned char)text[index]))
    {
      // leading zero
      return(NULL);
    }
  }
  else
  {
    while (index < length && isdigit((unsigned char)text[index]))
    {
      index = index + 1;
    }
  }

  // fraction part
  if (index < length && text[index] == '.')
  {
    index = index + 1;
    if (index >= length || !isdigit((unsigned char)text[index]))
    {
      return(NULL);
    }
    while (index < length && isdigit((unsigned char)text[index]))
    {
      index = index + 1;
    }
  }

  // exponent part
  if (index < length && (text[index] == 'e' || text[index] == 'E'))
  {
    index = index + 1;
    if (index < length && (text[index] == '+' || text[index] == '-'))
    {
      index = index + 1;
    }
    if (index >= length || !isdigit((unsigned char)text[index]))
    {
      return(NULL);
    }
    while (index < length && isdigit((unsigned char)text[index]))
    {
      index = index + 1;
    }
  }

  if (start > (size_t)INT_MAX)
  {
    return(NULL);
  }

  char *subtext = stringfn_substring(text, (int)start, index - start);
  if (subtext == NULL)
  {
    return(NULL);
  }

  struct JsonValue *value = _json_create_null_value();
  if (value == NULL)
  {
    _json_free(subtext);
    return(NULL);
  }

  value->type          = JSON_TYPE_NUMBER;
  value->value->number = strtold(subtext, NULL);
  _json_free(subtext);

  *offset = index;

  return(value);
} /* _json_parse_number */

static struct JsonValue *_json_parse_boolean(char *text, size_t length, size_t *offset)
{
  if (text == NULL || *offset > length)
  {
    return(NULL);
  }

  char *subtext = text + *offset;

  if ((*offset + 4 <= length) && stringfn_starts_with(subtext, "true"))
  {
    struct JsonValue *value = _json_create_null_value();
    if (value == NULL)
    {
      return(NULL);
    }
    value->type           = JSON_TYPE_BOOLEAN;
    value->value->boolean = true;
    *offset               = *offset + 4;

    return(value);
  }
  else if ((*offset + 5 <= length) && stringfn_starts_with(subtext, "false"))
  {
    struct JsonValue *value = _json_create_null_value();
    if (value == NULL)
    {
      return(NULL);
    }
    value->type           = JSON_TYPE_BOOLEAN;
    value->value->boolean = false;

    *offset = *offset + 5;

    return(value);
  }

  return(NULL);
}

static struct JsonValue *_json_parse_null(char *text, size_t length, size_t *offset)
{
  if (text == NULL || (*offset + 4 > length))
  {
    return(NULL);
  }

  char *subtext = text + *offset;

  if (stringfn_starts_with(subtext, "null"))
  {
    *offset = *offset + 4;
    return(_json_create_null_value());
  }

  return(NULL);
}


static bool _json_skip_whitespaces(char *text, size_t length, size_t *offset)
{
  if (text == NULL || *offset >= length)
  {
    return(false);
  }

  // skip whitespaces
  for ( ; *offset < length; *offset = *offset + 1)
  {
    if (!isspace((unsigned char)text[*offset]))
    {
      break;
    }
  }

  return(*offset < length);
}


static bool _json_parse_object_key(struct HashTable *object, char *text, size_t length, size_t *offset)
{
  if (object == NULL || text == NULL || (*offset + 4 > length) || text[*offset] != '"')
  {
    return(false);
  }

  // parse key
  struct JsonValue *json_value = _json_parse_string(text, length, offset);
  if (json_value == NULL)
  {
    return(false);
  }
  if (json_value->type != JSON_TYPE_STRING)
  {
    json_release(json_value);
    return(false);
  }

  if (json_value->value == NULL || json_value->value->string == NULL)
  {
    json_release(json_value);
    return(false);
  }

  char *key = json_value->value->string;
  _json_free(json_value->value);
  _json_free(json_value);

  // skip whitespaces
  if (!_json_skip_whitespaces(text, length, offset) || text[*offset] != ':')
  {
    _json_free(key);
    return(false);
  }
  *offset = *offset + 1;

  // parse value
  json_value = _json_parse(text, length, offset);
  if (json_value == NULL)
  {
    _json_free(key);
    return(false);
  }

  bool added = hashtable_insert(object, key, json_value, _json_release_hashtable_key_value);

  if (!added)
  {
    _json_free(key);
    json_release(json_value);
    return(false);
  }

  return(true);
} /* _json_parse_object_key */


static void _json_release_hashtable_key_value(char *key, void *value)
{
  _json_free(key);
  struct JsonValue *json_value = (struct JsonValue *)value;
  json_release(json_value);
}


static bool _json_stringify(struct JsonValue *value, struct StringBuffer *buffer, bool multi_line, size_t indentation, size_t current_indentation, bool skip_indent, struct StringBuffer *work_buffer)
{
  if (value == NULL || value->value == NULL || buffer == NULL || work_buffer == NULL)
  {
    return(false);
  }

  if (multi_line && !skip_indent)
  {
    if (!stringbuffer_is_empty(buffer))
    {
      stringbuffer_append(buffer, '\n');
    }

    if (value->type != JSON_TYPE_OBJECT && value->type != JSON_TYPE_ARRAY)
    {
      _json_add_indentation(buffer, current_indentation);
    }
  }

  switch (value->type)
  {
  case JSON_TYPE_OBJECT:
    if (!_json_stringify_object(value->value->object, buffer, multi_line, indentation, current_indentation, skip_indent, work_buffer))
    {
      return(false);
    }
    break;

  case JSON_TYPE_ARRAY:
    if (!_json_stringify_array(value->value->array, buffer, multi_line, indentation, current_indentation, skip_indent, work_buffer))
    {
      return(false);
    }
    break;

  case JSON_TYPE_STRING:
    if (!_json_stringify_string(value->value->string, buffer))
    {
      return(false);
    }
    break;

  case JSON_TYPE_NUMBER:
    if (!_json_stringify_number(value->value->number, buffer, work_buffer))
    {
      return(false);
    }
    break;

  case JSON_TYPE_BOOLEAN:
    stringbuffer_append_bool(buffer, value->value->boolean);
    break;

  case JSON_TYPE_NULL:
    stringbuffer_append_string(buffer, "null");
    break;

  default:
    return(false);
  }

  return(true);
} /* _json_stringify */


static bool _json_stringify_object(struct HashTable *object, struct StringBuffer *buffer, bool multi_line, size_t indentation, size_t current_indentation, bool skip_indent, struct StringBuffer *work_buffer)
{
  if (object == NULL || buffer == NULL || work_buffer == NULL)
  {
    return(false);
  }

  if (multi_line && !skip_indent)
  {
    _json_add_indentation(buffer, current_indentation);
  }
  stringbuffer_append(buffer, '{');

  if (indentation > SIZE_MAX - current_indentation)
  {
    return(false);
  }

  size_t size = hashtable_size(object);
  if (size)
  {
    struct HashTableEntries entries = hashtable_entries(object);

    if (entries.keys == NULL || entries.values == NULL)
    {
      _json_free(entries.keys);
      _json_free(entries.values);
      return(false);
    }

    bool                    added            = false;
    size_t                  next_indentation = indentation + current_indentation;
    for (size_t index = 0; index < size; index++)
    {
      char             *key   = entries.keys[index];
      struct JsonValue *value = (struct JsonValue *)entries.values[index];

      if (key != NULL && value != NULL)
      {
        if (!added)
        {
          added = true;
        }
        else
        {
          stringbuffer_append(buffer, ',');
        }

        if (multi_line)
        {
          stringbuffer_append(buffer, '\n');
          _json_add_indentation(buffer, next_indentation);
        }

        if (!_json_stringify_string(key, buffer))
        {
          _json_free(entries.keys);
          _json_free(entries.values);
          return(false);
        }
        stringbuffer_append(buffer, ':');
        if (multi_line)
        {
          stringbuffer_append(buffer, ' ');
        }

        if (!_json_stringify(value, buffer, multi_line, indentation, next_indentation, true, work_buffer))
        {
          _json_free(entries.keys);
          _json_free(entries.values);
          return(false);
        }
      }
    }

    _json_free(entries.keys);
    _json_free(entries.values);
  }

  if (multi_line)
  {
    stringbuffer_append(buffer, '\n');
    _json_add_indentation(buffer, current_indentation);
  }
  stringbuffer_append(buffer, '}');

  return(true);
} /* _json_stringify_object */


static bool _json_stringify_array(struct Vector *array, struct StringBuffer *buffer, bool multi_line, size_t indentation, size_t current_indentation, bool skip_indent, struct StringBuffer *work_buffer)
{
  if (array == NULL || buffer == NULL || work_buffer == NULL)
  {
    return(false);
  }

  if (multi_line && !skip_indent)
  {
    _json_add_indentation(buffer, current_indentation);
  }
  if (indentation > SIZE_MAX - current_indentation)
  {
    return(false);
  }

  stringbuffer_append(buffer, '[');

  size_t size             = vector_size(array);
  bool   added            = false;
  size_t next_indentation = indentation + current_indentation;
  for (size_t index = 0; index < size; index++)
  {
    struct JsonValue *value = vector_get(array, index);

    if (value != NULL)
    {
      if (!added)
      {
        added = true;
      }
      else
      {
        stringbuffer_append(buffer, ',');
      }

      if (!_json_stringify(value, buffer, multi_line, indentation, next_indentation, false, work_buffer))
      {
        return(false);
      }
    }
  }

  if (multi_line)
  {
    stringbuffer_append(buffer, '\n');
    _json_add_indentation(buffer, current_indentation);
  }
  stringbuffer_append(buffer, ']');

  return(true);
} /* _json_stringify_array */


static bool _json_stringify_string(char *text, struct StringBuffer *buffer)
{
  if (text == NULL || buffer == NULL)
  {
    return(false);
  }

  size_t length = strlen(text);

  stringbuffer_append(buffer, '"');
  for (size_t index = 0; index < length; index++)
  {
    unsigned char character = (unsigned char)text[index];

    if (character == '\b')
    {
      stringbuffer_append_string(buffer, "\\b");
    }
    else if (character == '\f')
    {
      stringbuffer_append_string(buffer, "\\f");
    }
    else if (character == '\n')
    {
      stringbuffer_append_string(buffer, "\\n");
    }
    else if (character == '\r')
    {
      stringbuffer_append_string(buffer, "\\r");
    }
    else if (character == '\t')
    {
      stringbuffer_append_string(buffer, "\\t");
    }
    else if (character == '"')
    {
      stringbuffer_append_string(buffer, "\\\"");
    }
    else if (character == '\\')
    {
      stringbuffer_append_string(buffer, "\\\\");
    }
    else if (character < 0x20)
    {
      char          escaped[7];
      const char    *hex_digits = "0123456789abcdef";
      escaped[0] = '\\';
      escaped[1] = 'u';
      escaped[2] = '0';
      escaped[3] = '0';
      escaped[4] = hex_digits[(character >> 4) & 0x0F];
      escaped[5] = hex_digits[character & 0x0F];
      escaped[6] = '\0';
      stringbuffer_append_string(buffer, escaped);
    }
    else
    {
      stringbuffer_append(buffer, (char)character);
    }
  }
  stringbuffer_append(buffer, '"');

  return(true);
} /* _json_stringify_string */


static bool _json_stringify_number(long double value, struct StringBuffer *buffer, struct StringBuffer *work_buffer)
{
  if (buffer == NULL || work_buffer == NULL || !isfinite(value))
  {
    return(false);
  }

  stringbuffer_clear(work_buffer);
  if (!stringbuffer_append_long_double(work_buffer, value))
  {
    return(false);
  }
  char *number_string = stringbuffer_to_string(work_buffer);
  if (number_string == NULL)
  {
    return(false);
  }
  size_t length = strlen(number_string);
  if (!length)
  {
    free(number_string);
    return(false);
  }
  size_t length_to_remove = 0;
  bool   stop_removing    = false;
  for (size_t index = length - 1; index > 0; index--)
  {
    char character = number_string[index];
    if (character == '.')
    {
      if (length_to_remove > 0)
      {
        if (!stop_removing)
        {
          length_to_remove = length_to_remove + 1;
        }
        length = length - length_to_remove;
      }
      break;
    }
    else if (character == '0' && !stop_removing)
    {
      length_to_remove = length_to_remove + 1;
    }
    else
    {
      stop_removing = true;
    }
  }

  bool appended = stringbuffer_append_string_with_options(buffer, number_string, 0, length);
  free(number_string);

  return(appended);
} /* _json_stringify_number */


static void _json_add_indentation(struct StringBuffer *buffer, size_t indentation)
{
  if (buffer == NULL)
  {
    return;
  }

  for (size_t index = 0; index < indentation; index++)
  {
    stringbuffer_append(buffer, ' ');
  }
}

#include "json_utils.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// =============================================================================
// HELPER FUNCTIONS
// =============================================================================
static JsonNode *alloc_node(JsonType type) {
  JsonNode *node = calloc(1, sizeof(JsonNode));
  node->type = type;
  return node;
}

static char *strdup_safe(const char *s) {
  if (!s)
    return NULL;
  char *copy = malloc(strlen(s) + 1);
  strcpy(copy, s);
  return copy;
}

// =============================================================================
// PARSING
// =============================================================================
typedef struct {
  const char *ptr;
} ParserState;

static void skip_whitespace(ParserState *p) {
  while (*p->ptr && isspace((unsigned char)*p->ptr)) {
    p->ptr++;
  }
}

static JsonNode *parse_value(ParserState *p);

static char *parse_string_raw(ParserState *p) {
  if (*p->ptr != '"')
    return NULL;
  p->ptr++;

  // Calculate length (simplified, handles simple escapes)
  const char *start = p->ptr;
  while (*p->ptr && *p->ptr != '"') {
    if (*p->ptr == '\\' && *(p->ptr + 1))
      p->ptr++;
    p->ptr++;
  }

  int len = p->ptr - start;
  char *str = malloc(len + 1);

  // Copy and unescape
  const char *src = start;
  char *dst = str;
  while (src < p->ptr) {
    if (*src == '\\') {
      src++;
      switch (*src) {
      case 'n':
        *dst++ = '\n';
        break;
      case 't':
        *dst++ = '\t';
        break;
      case 'r':
        *dst++ = '\r';
        break;
      case '"':
        *dst++ = '"';
        break;
      case '\\':
        *dst++ = '\\';
        break;
      default:
        *dst++ = *src;
        break;
      }
    } else {
      *dst++ = *src;
    }
    src++;
  }
  *dst = 0;

  if (*p->ptr == '"')
    p->ptr++;
  return str;
}

static JsonNode *parse_object(ParserState *p) {
  JsonNode *node = alloc_node(JSON_OBJECT);
  p->ptr++; // Skip '{'
  skip_whitespace(p);

  if (*p->ptr == '}') {
    p->ptr++;
    return node;
  }

  while (*p->ptr) {
    skip_whitespace(p);
    char *key = parse_string_raw(p);
    if (!key)
      break;

    skip_whitespace(p);
    if (*p->ptr == ':')
      p->ptr++;

    JsonNode *val = parse_value(p);
    if (val) {
      val->key = key;
      if (node->object.count == node->object.capacity) {
        node->object.capacity =
            (node->object.capacity == 0) ? 4 : node->object.capacity * 2;
        node->object.items = realloc(
            node->object.items, node->object.capacity * sizeof(JsonNode *));
      }
      node->object.items[node->object.count++] = val;
    } else {
      free(key);
      break;
    }

    skip_whitespace(p);
    if (*p->ptr == '}') {
      p->ptr++;
      break;
    }
    if (*p->ptr == ',')
      p->ptr++;
  }
  return node;
}

static JsonNode *parse_array(ParserState *p) {
  JsonNode *node = alloc_node(JSON_ARRAY);
  p->ptr++; // Skip '['
  skip_whitespace(p);

  if (*p->ptr == ']') {
    p->ptr++;
    return node;
  }

  while (*p->ptr) {
    JsonNode *val = parse_value(p);
    if (val) {
      if (node->array.count == node->array.capacity) {
        node->array.capacity =
            (node->array.capacity == 0) ? 4 : node->array.capacity * 2;
        node->array.items = realloc(node->array.items,
                                    node->array.capacity * sizeof(JsonNode *));
      }
      node->array.items[node->array.count++] = val;
    }

    skip_whitespace(p);
    if (*p->ptr == ']') {
      p->ptr++;
      break;
    }
    if (*p->ptr == ',')
      p->ptr++;
  }
  return node;
}

static JsonNode *parse_value(ParserState *p) {
  skip_whitespace(p);
  char c = *p->ptr;

  if (c == '{')
    return parse_object(p);
  if (c == '[')
    return parse_array(p);
  if (c == '"') {
    JsonNode *node = alloc_node(JSON_STRING);
    node->string = parse_string_raw(p);
    return node;
  }
  if (c == 't' || c == 'f') { // true/false
    JsonNode *node = alloc_node(JSON_BOOL);
    node->boolean = (c == 't');
    while (isalpha((unsigned char)*p->ptr))
      p->ptr++;
    return node;
  }
  if (c == '-' || isdigit((unsigned char)c)) {
    JsonNode *node = alloc_node(JSON_NUMBER);
    node->number = strtod(p->ptr, (char **)&p->ptr);
    return node;
  }
  if (c == 'n') { // null
    JsonNode *node = alloc_node(JSON_NULL);
    while (isalpha((unsigned char)*p->ptr))
      p->ptr++;
    return node;
  }
  return NULL;
}

JsonNode *json_parse(const char *text) {
  if (!text)
    return NULL;
  ParserState p = {text};
  return parse_value(&p);
}

// =============================================================================
// DELETION
// =============================================================================
void json_delete(JsonNode *node) {
  if (!node)
    return;

  if (node->key)
    free(node->key);

  switch (node->type) {
  case JSON_STRING:
    if (node->string)
      free(node->string);
    break;
  case JSON_ARRAY:
    for (int i = 0; i < node->array.count; i++)
      json_delete(node->array.items[i]);
    free(node->array.items);
    break;
  case JSON_OBJECT:
    for (int i = 0; i < node->object.count; i++)
      json_delete(node->object.items[i]);
    free(node->object.items);
    break;
  default:
    break;
  }
  free(node);
}

// =============================================================================
// ACCESSORS
// =============================================================================
JsonNode *json_get_member(JsonNode *node, const char *key) {
  if (!node || node->type != JSON_OBJECT || !key)
    return NULL;
  for (int i = 0; i < node->object.count; i++) {
    if (strcmp(node->object.items[i]->key, key) == 0) {
      return node->object.items[i];
    }
  }
  return NULL;
}

double json_get_number(JsonNode *node, double default_val) {
  if (node && node->type == JSON_NUMBER)
    return node->number;
  return default_val;
}

const char *json_get_string(JsonNode *node, const char *default_val) {
  if (node && node->type == JSON_STRING)
    return node->string;
  return default_val;
}

bool json_get_bool(JsonNode *node, bool default_val) {
  if (node && node->type == JSON_BOOL)
    return node->boolean;
  return default_val;
}

// =============================================================================
// MODIFIERS (Simplified)
// =============================================================================
// =============================================================================
// MODIFIERS (Simplified)
// =============================================================================
JsonNode *json_create_object(void) { return alloc_node(JSON_OBJECT); }

JsonNode *json_create_array(void) { return alloc_node(JSON_ARRAY); }

JsonNode *json_create_string(const char *val) {
  JsonNode *node = alloc_node(JSON_STRING);
  node->string = strdup_safe(val);
  return node;
}

JsonNode *json_create_number(double val) {
  JsonNode *node = alloc_node(JSON_NUMBER);
  node->number = val;
  return node;
}

JsonNode *json_create_bool(bool val) {
  JsonNode *node = alloc_node(JSON_BOOL);
  node->boolean = val;
  return node;
}

void json_object_set_value(JsonNode *obj, const char *key, JsonNode *val) {
  if (!obj || obj->type != JSON_OBJECT || !val || !key)
    return;

  val->key = strdup_safe(key);

  // Check if exists (simple check, overwrite not fully implemented in this
  // simplified version, just append) Real implementation would replace. For our
  // editor, we rebuild from scratch so appending is fine.

  if (obj->object.count == obj->object.capacity) {
    obj->object.capacity =
        (obj->object.capacity == 0) ? 4 : obj->object.capacity * 2;
    obj->object.items =
        realloc(obj->object.items, obj->object.capacity * sizeof(JsonNode *));
  }
  obj->object.items[obj->object.count++] = val;
}

void json_object_set_number(JsonNode *obj, const char *key, double val) {
  JsonNode *node = alloc_node(JSON_NUMBER);
  node->number = val;
  json_object_set_value(obj, key, node);
}

void json_object_set_string(JsonNode *obj, const char *key, const char *val) {
  JsonNode *node = alloc_node(JSON_STRING);
  node->string = strdup_safe(val);
  json_object_set_value(obj, key, node);
}

void json_object_set_bool(JsonNode *obj, const char *key, bool val) {
  JsonNode *node = alloc_node(JSON_BOOL);
  node->boolean = val;
  json_object_set_value(obj, key, node);
}

void json_array_append(JsonNode *arr, JsonNode *val) {
  if (!arr || arr->type != JSON_ARRAY || !val)
    return;

  if (arr->array.count == arr->array.capacity) {
    arr->array.capacity =
        (arr->array.capacity == 0) ? 4 : arr->array.capacity * 2;
    arr->array.items =
        realloc(arr->array.items, arr->array.capacity * sizeof(JsonNode *));
  }
  arr->array.items[arr->array.count++] = val;
}

// =============================================================================
// SERIALIZATION (Simplified)
// =============================================================================
static void string_append(char **buf, int *len, int *cap, const char *str) {
  int l = strlen(str);
  if (*len + l + 1 >= *cap) {
    *cap = (*cap == 0) ? 1024 : *cap * 2;
    while (*len + l + 1 >= *cap)
      *cap *= 2;
    *buf = realloc(*buf, *cap);
  }
  strcpy(*buf + *len, str);
  *len += l;
}

static void json_stringify_internal(JsonNode *node, char **buf, int *len,
                                    int *cap, int indent, bool pretty) {
  if (!node)
    return;
  char tmp[128];

  switch (node->type) {
  case JSON_NULL:
    string_append(buf, len, cap, "null");
    break;
  case JSON_BOOL:
    string_append(buf, len, cap, node->boolean ? "true" : "false");
    break;
  case JSON_NUMBER:
    sprintf(tmp, "%.4g", node->number);
    string_append(buf, len, cap, tmp);
    break;
  case JSON_STRING:
    string_append(buf, len, cap, "\"");
    string_append(buf, len, cap, node->string);
    string_append(buf, len, cap, "\"");
    break;
  case JSON_OBJECT:
    string_append(buf, len, cap, "{");
    if (pretty)
      string_append(buf, len, cap, "\n");
    for (int i = 0; i < node->object.count; i++) {
      if (pretty) {
        for (int j = 0; j < indent + 2; j++)
          string_append(buf, len, cap, " ");
      }
      string_append(buf, len, cap, "\"");
      string_append(buf, len, cap, node->object.items[i]->key);
      string_append(buf, len, cap, "\": ");
      json_stringify_internal(node->object.items[i], buf, len, cap, indent + 2,
                              pretty);
      if (i < node->object.count - 1)
        string_append(buf, len, cap, ",");
      if (pretty)
        string_append(buf, len, cap, "\n");
    }
    if (pretty)
      for (int j = 0; j < indent; j++)
        string_append(buf, len, cap, " ");
    string_append(buf, len, cap, "}");
    break;
  case JSON_ARRAY:
    string_append(buf, len, cap, "[");
    for (int i = 0; i < node->array.count; i++) {
      json_stringify_internal(node->array.items[i], buf, len, cap, indent,
                              pretty);
      if (i < node->array.count - 1)
        string_append(buf, len, cap, ", ");
    }
    string_append(buf, len, cap, "]");
    break;
  }
}

char *json_stringify(JsonNode *node, bool pretty) {
  if (!node)
    return NULL;
  int cap = 1024, len = 0;
  char *buf = malloc(cap);
  *buf = 0;
  json_stringify_internal(node, &buf, &len, &cap, 0, pretty);
  return buf;
}

void json_free_string(char *str) {
  if (str)
    free(str);
}

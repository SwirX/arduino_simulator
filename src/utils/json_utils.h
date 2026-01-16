#ifndef JSON_UTILS_H
#define JSON_UTILS_H

#include <stdbool.h>

typedef enum {
  JSON_NULL,
  JSON_BOOL,
  JSON_NUMBER,
  JSON_STRING,
  JSON_ARRAY,
  JSON_OBJECT
} JsonType;

typedef struct JsonNode JsonNode;

struct JsonNode {
  JsonType type;
  char *key; // For object members

  // Union of values
  union {
    bool boolean;
    double number;
    char *string;
    struct {
      JsonNode **items;
      int count;
      int capacity;
    } array;
    struct {
      JsonNode **items; // Array of key-value nodes
      int count;
      int capacity;
    } object;
  };
};

// Parsing
JsonNode *json_parse(const char *text);
void json_delete(JsonNode *node);

// Accessors (safe, returning defaults if type mismatch)
JsonNode *json_get_member(JsonNode *node, const char *key);
JsonNode *json_get_element(JsonNode *node, int index);
const char *json_get_string(JsonNode *node, const char *default_val);
double json_get_number(JsonNode *node, double default_val);
bool json_get_bool(JsonNode *node, bool default_val);

// Modifiers
JsonNode *json_create_object(void);
JsonNode *json_create_array(void);
JsonNode *json_create_string(const char *val);
JsonNode *json_create_number(double val);
JsonNode *json_create_bool(bool val);

void json_object_set_value(JsonNode *obj, const char *key, JsonNode *val);
void json_object_set_number(JsonNode *obj, const char *key, double val);
void json_object_set_string(JsonNode *obj, const char *key, const char *val);
void json_object_set_bool(JsonNode *obj, const char *key, bool val);
void json_array_append(JsonNode *arr, JsonNode *val);

// Serialization
char *json_stringify(JsonNode *node, bool pretty);
void json_free_string(char *str); // Use free() typically, but good for wrapping

#endif // JSON_UTILS_H

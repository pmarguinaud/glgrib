#pragma once

#include <string>
#include <vector>

namespace glGrib
{

// Value of a JSON document

class json_t
{
public:
  typedef enum { NUL, BOOLEAN, NUMBER, STRING, ARRAY, OBJECT } type_t;
  type_t type = NUL;
  std::string text;           // Numbers and booleans as written, strings decoded
  std::vector<json_t> list;   // Array, or values of the object
  std::vector<std::string> keys;
  const json_t * get (const std::string & key) const
  {
    for (size_t i = 0; i < keys.size (); i++)
      if (keys[i] == key)
        return &list[i];
    return nullptr;
  }
  std::string getString (const std::string & key) const
  {
    const json_t * j = get (key);
    return (j != nullptr) && (j->type == STRING) ? j->text : "";
  }
};

// Reads a document ; path : name for the messages. Throws std::runtime_error with the line of the 
// first error
json_t parseJson (const std::string & text, const std::string & path);

}

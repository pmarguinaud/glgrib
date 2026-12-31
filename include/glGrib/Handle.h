#pragma once

#include <memory>
#include <string>
#include <eccodes.h>

namespace glGrib
{

class Handle
{
public:
  Handle () 
  {
  }
  explicit Handle (codes_handle * _h)
  {
    h = _h;
  }
  ~Handle () 
  {
    if (h != nullptr)
      codes_handle_delete (h);
  }
  codes_handle * getCodesHandle () 
  {
    return h;
  }
  // Metadata which a message made from another format cannot hold; they replace those of the message
  struct extra_t
  {
    bool on = false;
    std::string name, units, typeOfLevel;
    double level = 0.0;
    bool date = false;    // The dates of the message are true
  };
  void setExtra (const extra_t & _extra)
  {
    extra = _extra;
  }
  const extra_t & getExtra () const
  {
    return extra;
  }
private:
  extra_t extra;
  codes_handle * h = nullptr;
};

typedef std::shared_ptr<Handle> HandlePtr;



}

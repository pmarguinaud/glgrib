#ifndef _GLGRIB_MD5_H
#define _GLGRIB_MD5_H

#include <openssl/evp.h>
#include <string>
#include <stdexcept>

namespace glGrib
{

class MD5
{
public:
  MD5 ();
  ~MD5 ();
  void update (const void * data, unsigned long len)
  {
    if (digest != "")
      throw std::runtime_error ("MD5 : update after the digest was taken");
    EVP_DigestUpdate (mdctx, data, len);
  }
  // The digest is finished at the first call, then kept
  const std::string asString () const;
private:
  EVP_MD_CTX * mdctx = nullptr;
  mutable std::string digest;
};


};

#endif

#pragma once

#include "glGrib/Render.h"
#include "glGrib/Container.h"
#include "glGrib/WindowSet.h"

namespace glGrib
{

class WindowReviewSet : public WindowSet
{
public:
  explicit WindowReviewSet (const Options &);
  virtual ~WindowReviewSet () 
  {
  }
  int getNextRank () const;
  int getPrevRank () const;
  void updateWindows () override;
private:
  Container * cont = nullptr;
  int rank = 0;
};

}

#pragma once

#include "glGrib/Render.h"
#include "glGrib/Container.h"
#include "glGrib/WindowSet.h"

namespace glGrib
{

class WindowDiffSet : public WindowSet
{
public:
  explicit WindowDiffSet (const Options &);
  int getNextRank () const;
  int getPrevRank () const;
  void updateWindows () override;
private:
  Container * cont1 = nullptr;
  Container * cont2 = nullptr;
  int rank = -1;
};

}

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
  const std::string getNextExt () const;
  const std::string getPrevExt () const;
  void updateWindows () override;
  // The window that received the last input steers the other one
  void handleMasterWindow () override;
private:
  Container * cont1 = nullptr;
  Container * cont2 = nullptr;
  Render * gwindow1 = nullptr, * gwindow2 = nullptr; // Difference, field of file 2; nullptr once closed
  std::string ext = "";
};

}

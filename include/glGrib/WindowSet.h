#pragma once

#include "glGrib/Render.h"
#include "glGrib/Shell.h"
#include "glGrib/Options.h"

namespace glGrib
{

class WindowSet : public std::set<Render*> 
{
public:
  explicit WindowSet (const Options &, bool = true);
  WindowSet (const WindowSet &) = delete;
  WindowSet & operator= (const WindowSet &) = delete;
  virtual ~WindowSet ();
  virtual void run (Shell * = nullptr);
  virtual void updateWindows ();
  Render * getWindowById (int);
  // w if it is still in the set, else nullptr
  Render * getWindow (Render * w) 
  {
    return find (w) != end () ? w : nullptr;
  }
  Render * getFirstWindow () 
    { 
      WindowSet::iterator it = begin ();
      if (it != end ())
        return *it;
      else
        return nullptr;
    }
  void close ();
  virtual Render * createWindow (const Options &);

  void runShell (Shell * shell, bool render = true)
  {
    runShell (&shell, render);
  }
  void runShell (Shell **, bool = true);

  // Copy the view of the steering window to the others, once, when it changes
  virtual void handleMasterWindow ();
  static WindowSet * create (const glGrib::Options &);
  const Options & getOptions ()
  {
    return opts;
  }
  const Options & getOptions () const
  {
    return opts;
  }
protected:
  // Copy the view of w to the other windows of the set
  void copyView (Render * w);
  // The latest view version of the windows, after a copy
  unsigned long viewVersion = 0;
private:
  Options opts;
  const Render * master = nullptr; // The master window at the last pass
};


}

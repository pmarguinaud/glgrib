#pragma once

#include "glGrib/Shell.h"
#include "glGrib/Options.h"

#include <string>
#include <vector>
#include <map>
#include <list>
#include <functional>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <exception>


namespace glGrib
{

class ShellInterpreter : public Shell
{
public:
  void setup (const OptionsShell &) override;
  void start (class WindowSet *) override;
  void run () override;

  static ShellInterpreter & getInstance () 
  {
    if (shellinterp == nullptr)
      shellinterp = new ShellInterpreter ();
    return *shellinterp;
  }

  void runWset ();

  void stop (const std::vector<std::string> &);

  void start (int, const char * []);
  void start (const std::vector<std::string> &);
  // Commands of the bindings, start and stop included; throws std::runtime_error on error
  void execute (const std::vector<std::string> &) override;

  void lock () override;
  void unlock () override;
  void wait () override { if (thread.joinable ()) thread.join (); }
  bool isSynchronous () const override { return gopts.render.offscreen.on; }

  ShellInterpreter & operator= (const ShellInterpreter &) = delete;
  ShellInterpreter (const ShellInterpreter &) = delete;
private:
  ShellInterpreter ();
  ~ShellInterpreter () {}
  static ShellInterpreter * shellinterp;

  glGrib::Options gopts;
  // The render thread has created its windows, or failed (error)
  bool hasstarted = false;
  std::exception_ptr error;
  std::mutex startMutex;
  std::condition_variable startCond;
  std::thread thread;
  std::mutex mutex;
};

}

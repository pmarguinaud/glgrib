#pragma once

#include "glGrib/Options.h"

#include <string>
#include <vector>
#include <map>
#include <list>
#include <functional>
#include <stdexcept>

namespace glGrib
{

class Render;

// Exit status of glgrib : 1 after a failed command of a script or of the commands
// read from a pipe, or after a field that cannot be loaded; 0 otherwise
void setExitFailure ();
int getExitStatus ();

class Shell
{
public:
  virtual ~Shell () {}
  virtual void setup (const OptionsShell &)  = 0;
  virtual void start (class WindowSet *)  = 0;
  virtual void run ()  = 0;
  // Run a command; the result goes to getList (); throws std::runtime_error on error
  virtual void execute (const std::vector<std::string> &);
  bool closed () { return close; }
  void setClosed (bool c = true) { close = c; }

  virtual void lock ()  = 0;
  virtual void unlock ()  = 0;
  virtual void wait () = 0;
  // Nothing renders between two commands (EGL, bindings offscreen) : the shell does it
  virtual bool isSynchronous () const = 0;

  const OptionsShell & getOptions () const { return opts; }
  void setOptions (const OptionsShell & o) { opts = o; }
  bool started () { return wset != nullptr; }

  typedef void (Shell::*method_t) (const std::vector<std::string> &, glGrib::Render *);

  // The commands : name, number of arguments, syntax, description
  class command_t
  {
  public:
    std::string name;
    size_t minargs, maxargs;
    std::string syntax, desc;
    // Released lock and context during the command (sleep)
    bool wait;
    // Done by the main thread (clone, close, clear) : the shell waits for it
    bool deferred;
    method_t run, process;
  };
  static const std::vector<command_t> & getCommands ();
  // Help of the commands (help without argument), and for the man page
  static const std::string getCommandsHelp ();
  static const std::string getCommandsPOD ();

  // Run command and store result in listStr
  void do_help          (const std::vector<std::string> &, glGrib::Render *);
  void do_get           (const std::vector<std::string> &, glGrib::Render *);
  void do_json          (const std::vector<std::string> &, glGrib::Render *);
  void do_close         (const std::vector<std::string> &, glGrib::Render *);
  void do_snapshot      (const std::vector<std::string> &, glGrib::Render *);
  void do_sleep         (const std::vector<std::string> &, glGrib::Render *);
  void do_clone         (const std::vector<std::string> &, glGrib::Render *);
  void do_set           (const std::vector<std::string> &, glGrib::Render *);
  void do_window        (const std::vector<std::string> &, glGrib::Render *);
  void do_window_select (const std::vector<std::string> &, glGrib::Render *);
  void do_window_list   (const std::vector<std::string> &, glGrib::Render *);
  void do_clear         (const std::vector<std::string> &, glGrib::Render *);
  void do_list          (const std::vector<std::string> &, glGrib::Render *);
  void do_resolve       (const std::vector<std::string> &, glGrib::Render *);
  void do_goto          (const std::vector<std::string> &, glGrib::Render *);
  void do_pick          (const std::vector<std::string> &, glGrib::Render *);

  // Process command output
  virtual void process_help          (const std::vector<std::string> &, glGrib::Render *) {}
  virtual void process_get           (const std::vector<std::string> &, glGrib::Render *) {}
  virtual void process_json          (const std::vector<std::string> &, glGrib::Render *) {}
  virtual void process_window        (const std::vector<std::string> &, glGrib::Render *) {}
  virtual void process_list          (const std::vector<std::string> &, glGrib::Render *) {}
  virtual void process_resolve       (const std::vector<std::string> &, glGrib::Render *) {}
  virtual void process_pick          (const std::vector<std::string> &, glGrib::Render *) {}

  const std::vector<std::string> & getList ()
  {
    return listStr;
  }

  void clearList ()
  {
    listStr.clear ();
  }

  void setWindowSet (WindowSet *);

  WindowSet * getWindowSet ();

  void clearWindowSet ();

  int getWindowId () const
  {
    return windowid;
  }

  Render * getWindow ();

  Render * getFirstWindow ();

private:

  // Let the main thread (or the shell itself when synchronous) act on clone, close and clear
  void complete ();

  int close = 0;
  int windowid = 0;

  OptionsShell opts;
  WindowSet * wset = nullptr;

  std::vector<std::string> listStr;

};

}

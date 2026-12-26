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

namespace glGrib
{

class Render;

class ShellRegular : public Shell
{
public:
  void setup (const OptionsShell &) override;
  void start (class WindowSet *) override;
  void run () override;
  static ShellRegular & getInstance () 
  {
    if (shellregular == nullptr)
      shellregular = new ShellRegular ();
    return *shellregular;
  }

  void lock () override;
  void unlock () override;
  void wait () override 
  { 
    if (! thread.joinable ()) 
      return; 
    if (getWindowSet ()) 
      thread.join (); 
  }

  bool isSynchronous () const override
  {
    return synchronous;
  }

  // Completion : command names (first word), option names
  char * completionGenerator (const char *, int);
  void setCompletionList (bool commands, bool plus)
  {
    complist = commands ? &commandnames : plus ? &getoptions : &setoptions;
  }

  ShellRegular & operator= (const ShellRegular &) = delete;
  ShellRegular (const ShellRegular &) = delete;
private:

  ShellRegular ();
  ~ShellRegular () {}

  static ShellRegular * shellregular;

  std::vector<std::string> tokenize (const std::string &);
  // Run a line; errors are printed; false on error
  bool executeLine (const std::string &);
  // Exit status after a command (counts : script, pipe); true if the shell must stop (errexit)
  bool failed (bool ok, bool counts);
  // nullptr at the end of the input, or when the windows are gone
  char * readLine ();
  bool windowsGone ();
  void runInt ();
  void runOff ();

  void process_help          (const std::vector<std::string> &, glGrib::Render *) override;
  void process_get           (const std::vector<std::string> &, glGrib::Render *) override;
  void process_window        (const std::vector<std::string> &, glGrib::Render *) override;
  void process_json          (const std::vector<std::string> &, glGrib::Render *) override;
  void process_list          (const std::vector<std::string> &, glGrib::Render *) override;
  void process_pick          (const std::vector<std::string> &, glGrib::Render *) override;
  void process_resolve       (const std::vector<std::string> &, glGrib::Render *) override;

  std::vector<std::string> setoptions, getoptions, commandnames;
  const std::vector<std::string> * complist = nullptr;
  std::string history;
  struct
  {
    int list_index, text_len;
  } og;
  std::thread thread;
  std::mutex mutex;
  bool synchronous = true;
};

}

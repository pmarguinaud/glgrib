#include <fstream>
#include "glGrib/ShellRegular.h"
#include "glGrib/Backend.h"
#include "glGrib/WindowSet.h"
#include "glGrib/Render.h"

#include <iostream>
#include <exception>
#include <algorithm>
#include <functional>
#include <vector>
#include <set>

#include <fstream>
#include <cstring>
#include <cerrno>

#include <unistd.h>
#include <poll.h>

#include <readline/readline.h>
#include <readline/history.h>

namespace glGrib
{

ShellRegular * ShellRegular::shellregular = nullptr;

char * ShellRegular::completionGenerator (const char * text, int state)
{

  if (! state) 
    {
      og.list_index = 0;
      og.text_len = strlen (text);
    }

  if (complist == nullptr)
    return nullptr;

  std::string tt = text;

  for (; static_cast<size_t> (og.list_index) < complist->size (); 
       og.list_index++)
    if ((*complist)[og.list_index].substr (0, og.text_len) == tt)
      return strdup ((*complist)[og.list_index++].c_str ());  // Note the ++

  return nullptr;
}


namespace
{

char * shellCompletionGenerator (const char * text, int state)
{
  return ShellRegular::getInstance ().completionGenerator (text, state);
}

// The first word : a command; after set, get, json and help : an option; otherwise file names
char ** shellCompletion (const char * text, int start, int end)
{
  const std::string line (rl_line_buffer, start);
  const size_t b = line.find_first_not_of (' ');

  if (b == std::string::npos)
    {
      ShellRegular::getInstance ().setCompletionList (true, false);
      return rl_completion_matches (text, shellCompletionGenerator);
    }

  const size_t e = line.find (' ', b);
  const std::string command = line.substr (b, e == std::string::npos ? std::string::npos : e - b);

  if ((command == "set") || (command == "help"))
    {
      ShellRegular::getInstance ().setCompletionList (false, false);
      return rl_completion_matches (text, shellCompletionGenerator);
    }
  if ((command == "get") || (command == "json"))
    {
      ShellRegular::getInstance ().setCompletionList (false, true);
      return rl_completion_matches (text, shellCompletionGenerator);
    }

  return nullptr;
}

}

ShellRegular::ShellRegular ()
{
  Options opts;
  OptionsParser p;
  opts.traverse ("", &p);
  p.getOptions (&setoptions);
  getoptions = setoptions;
  getoptions.push_back ("+diff");
  getoptions.push_back ("+base");
  for (const auto & c : getCommands ())
    commandnames.push_back (c.name);
  rl_attempted_completion_function = shellCompletion;
}

void ShellRegular::lock () 
{ 
  mutex.lock (); 
}

void ShellRegular::unlock () 
{ 
  mutex.unlock (); 
}

void ShellRegular::process_help (const std::vector<std::string> & args, Render * gwindow) 
{
  for (const auto & h : getList ())
    std::cout << h;
}

void ShellRegular::process_get (const std::vector<std::string> & args, Render * gwindow) 
{
  for (const auto & o : getList ())
     std::cout << o << " ";
  std::cout << std::endl;
}

void ShellRegular::process_json (const std::vector<std::string> & args, Render * gwindow)
{
  for (const auto & o : getList ())
     std::cout << o << " ";
  std::cout << std::endl;
}

void ShellRegular::process_list (const std::vector<std::string> & args, Render * gwindow)
{
  for (const auto & o : getList ())
     std::cout << o << std::endl;
}

void ShellRegular::process_pick (const std::vector<std::string> & args, Render * gwindow)
{
  for (const auto & o : getList ())
     std::cout << o << std::endl;
}

void ShellRegular::process_resolve (const std::vector<std::string> & args, Render * gwindow)
{
  for (const auto & o : getList ())
     std::cout << o << std::endl;
}

void ShellRegular::process_window (const std::vector<std::string> & args, Render * gwindow) 
{
  if (getList ().size () > 0)
    {
      std::cout << "Window list:" << std::endl;
      for (const auto & id : getList ())
        std::cout << (std::to_string (getWindowId ()) == id ? " > " : "   ") << id << std::endl;
    }
}


namespace
{

std::string eatSpace (std::string line)
{
  while (line.length () && line[0] == ' ')
    line = line.substr (1);
  return line;
}

}

std::vector<std::string> ShellRegular::tokenize (const std::string & _line)
{
  std::vector<std::string> args;

  std::string line = _line;

  try 
    {
      while (1)
        {
          line = eatSpace (line); 
          if (line.length () && (line[0] == '#'))
            return args;          
          std::string arg = OptionsUtil::nextToken (&line);
          if (arg == "") 
            break;
          args.push_back (arg);
        }
    }
  catch (const std::runtime_error & e)
    {
      throw std::runtime_error ("Malformed command " + _line + ": " + e.what ());
    }


  return args;
}

void ShellRegular::start (WindowSet * ws)
{
  const auto & opts = getOptions ();

  // Before any thread : the error goes to the caller
  if ((opts.script != "") && (! std::ifstream (opts.script)))
    throw std::runtime_error ("Cannot open script " + opts.script);

  // Windows are refreshed by the main thread while the shell runs; batch
  // rendering (EGL) runs the commands of the shell synchronously
  synchronous = ! (getBackend () && getBackend ()->isInteractive ());

  setWindowSet (ws);
  if (synchronous)
    {
      run ();
    }
  else
    {
      // The commands go to the main thread
      openQueue ();
      thread = std::thread ([this] () { this->run (); });
    }
}

bool ShellRegular::executeLine (const std::string & line)
{
  bool ok = true;

  lock ();
  try
    {
      const auto args = tokenize (line);
      // Synchronous : closed and cloned windows, here; otherwise the main
      // thread runs the command, and does nothing when the windows are gone
      if (synchronous)
        getWindowSet ()->runShell (this, false);
      if ((! synchronous) || getWindowSet ()->size ())
        execute (args);
    }
  catch (const std::exception & e)
    {
      std::cerr << "Error: " << e.what () << std::endl;
      ok = false;
    }
  unlock ();

  return ok;
}

bool ShellRegular::failed (bool ok, bool counts)
{
  // Errors typed at a terminal do not change the exit status
  if (ok || (! counts))
    return false;
  setExitFailure ();
  return getOptions ().errexit.on;
}

bool ShellRegular::windowsGone ()
{
  // The main thread has left its loop
  if (! synchronous)
    return queueClosed ();
  return getWindowSet ()->size () == 0;
}

namespace
{

char * rlLine = nullptr;
bool rlDone = false;

void rlHandler (char * line)
{
  rlLine = line;
  rlDone = true;
  // No new prompt until the next line is asked for
  rl_callback_handler_remove ();
}

}

char * ShellRegular::readLine ()
{
  rlLine = nullptr;
  rlDone = false;

  rl_callback_handler_install ("glGrib> ", rlHandler);

  // Wake up regularly, to leave when the last window is gone (Escape, close, offscreen frames)
  while (! rlDone)
    {
      if (windowsGone ())
        {
          rl_callback_handler_remove ();
          std::cout << std::endl;
          return nullptr;
        }
      struct pollfd pfd = {fileno (rl_instream ? rl_instream : stdin), POLLIN, 0};
      int n = poll (&pfd, 1, 100);
      if ((n < 0) && (errno != EINTR))
        {
          rl_callback_handler_remove ();
          return nullptr;
        }
      if (n > 0)
        rl_callback_read_char ();
    }

  return rlLine;
}

void ShellRegular::runInt ()
{
  // History in the home directory, for a terminal only
  const bool tty = isatty (fileno (stdin));
  const char * home = getenv ("HOME");
  history = (tty && home) ? std::string (home) + "/.glGribHistory" : "";

  const int maxHistory = 1000;

  if (history != "")
    {
      if (read_history (history.c_str ()) != 0)
        write_history (history.c_str ());
      stifle_history (maxHistory);
    }

  while (! windowsGone ())
    {
      char * line = readLine ();

      if (line == nullptr)
        {
          requestClose ();
          break;
        }

      if ((history != "") && (strlen (line) > 0))
        {
          add_history (line);
          append_history (1, history.c_str ());
          history_truncate_file (history.c_str (), maxHistory);
        }
 
      const bool stop = failed (executeLine (line), ! tty);
      
      free (line);

      // --shell.errexit.on : the first error ends the session
      if (stop)
        {
          requestClose ();
          break;
        }
    }
}

void ShellRegular::runOff ()
{
  const auto & opts = getOptions ();

  std::ifstream fp (opts.script);

  if (! fp)
    throw std::runtime_error ("Cannot open script " + opts.script);

  // A failed command : the script goes on, unless --shell.errexit.on
  bool stop = false;
  std::string line; 
  while (std::getline (fp, line)) 
    {
      if (windowsGone ())
        break;
      if ((stop = failed (executeLine (line), true)))
        break;
    }

  if (opts.prompt.on && (! stop))
    {
      runInt ();
    }
  else
    {
      requestClose ();
    }
}

void ShellRegular::run ()
{
  const auto & opts = getOptions ();
  if (opts.script != "")
    runOff ();
  else
    runInt ();
}

void ShellRegular::setup (const OptionsShell & o)
{ 
  setOptions (o);
}

}

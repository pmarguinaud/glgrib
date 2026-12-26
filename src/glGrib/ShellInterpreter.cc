#include "glGrib/ShellInterpreter.h"
#include "glGrib/WindowSet.h"

#include <iostream>
#include <exception>
#include <algorithm>
#include <functional>
#include <vector>
#include <set>

#include <unistd.h>

namespace glGrib
{

ShellInterpreter * ShellInterpreter::shellinterp = nullptr;

ShellInterpreter::ShellInterpreter ()
{
}

void ShellInterpreter::lock () 
{ 
  mutex.lock (); 
}

void ShellInterpreter::unlock () 
{ 
  mutex.unlock (); 
}

// The render thread (bindings with a window)
void ShellInterpreter::runWset ()
{
  bool started = false;

  try
    {
      glStart (gopts.render);
      started = true;

      WindowSet * ws = WindowSet::create (gopts);

      lock ();
      setWindowSet (ws);
      unlock ();

      // The commands go to this thread
      openQueue ();
 
      {
        std::lock_guard<std::mutex> lk (startMutex);
        hasstarted = true;
      }
      startCond.notify_all ();

      ws->run (this);
    }
  catch (const std::exception & e)
    {
      std::lock_guard<std::mutex> lk (startMutex);
      // An error after the start is only printed
      if (hasstarted)
        std::cerr << "Error: " << e.what () << std::endl;
      else
        error = std::current_exception ();
    }

  // The window set is gone : the commands that follow return nothing
  lock ();
  clearWindowSet ();
  setClosed ();
  unlock ();

  if (started)
    glStop ();

  {
    std::lock_guard<std::mutex> lk (startMutex);
    hasstarted = true;
  }
  startCond.notify_all ();
}

void ShellInterpreter::start (WindowSet * ws)
{
  if (gopts.render.offscreen.on)
    {
      glStart (gopts.render);
      try
        {
          setWindowSet (WindowSet::create (gopts));
        }
      catch (...)
        {
          glStop ();
          throw;
        }
    }
  else
    {
      hasstarted = false;
      error = nullptr;
      thread = std::thread ([this] () { this->runWset (); });
      std::unique_lock<std::mutex> lk (startMutex);
      startCond.wait (lk, [this] () { return hasstarted; });
      if (error)
        {
          lk.unlock ();
          thread.join ();
          setClosed (false);
          std::rethrow_exception (error);
        }
    }
}

void ShellInterpreter::run ()
{
}

void ShellInterpreter::setup (const OptionsShell & o)
{ 
  setOptions (o);
}

void ShellInterpreter::stop (const std::vector <std::string> & args)
{
  if (gopts.render.offscreen.on)
    {
      if (! started ())
        return;
      getWindowSet ()->close ();
      // Deletes the windows
      clearWindowSet ();
      glStop ();
    }
  else
    {
      // The render thread closes the windows
      requestClose ();
      // The render thread deletes the window set
      wait ();
    }

  setClosed (false);
}

void ShellInterpreter::start (const std::vector <std::string> & args)
{
  int argc = args.size ();
  std::vector<const char *> argv (argc);
  for (size_t i = 0; i < args.size (); i++)
    argv[i] = args[i].c_str ();
  start (argc, argv.data ());
}

void ShellInterpreter::start (int argc, const char * argv[])
{
  glGrib::Options opts;
  if (! opts.parse (argc, argv))
    throw std::runtime_error ("start: wrong options");
  gopts = opts;
  start (nullptr);
}

void ShellInterpreter::execute (const std::vector<std::string> & args)
{
  clearList ();

  if (args.size () == 0)
    return;

  if (args[0] == "start")
    {
      if (started ())
        throw std::runtime_error ("start: already started (call stop first)");
      // The window was closed : wait for the end of the render thread
      if (closed ())
        stop (args);
      return start (args);
    }

  if (args[0] == "stop")
    return stop (args);

  if (closed ())
    return;

  if (! started ())
    throw std::runtime_error (args[0] + ": not started (call start first)");

  std::lock_guard<ShellInterpreter> lk (*this);

  // The render thread may have deleted the window set in between
  if (! started ())
    return;

  Shell::execute (args);
}

}

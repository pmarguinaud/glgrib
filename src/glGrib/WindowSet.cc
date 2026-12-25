#include "glGrib/WindowSet.h"
#include "glGrib/WindowDiffSet.h"
#include "glGrib/WindowReviewSet.h"
#include "glGrib/Render.h"
#include "glGrib/Backend.h"
#include "glGrib/ShellRegular.h"


namespace glGrib
{

void WindowSet::handleMasterWindow ()
{
  const Render * wl = nullptr;
  
  for (auto w : *this)
    if (w->isMaster ())
      {
        if (wl != nullptr)
          w->unsetMaster ();
        else
          wl = w;
      }
  if (wl != nullptr)
    for (auto w : *this)
      w->getScene ().setViewOptions (wl->getScene ().getViewOptions ());
}

void WindowSet::runShell (Shell ** _shell, bool render)
{
  Shell * shell = *_shell;
  for (auto w : *this)
    {
      if ((! shell) && (w->getStartShell ()))
        {
          shell = &ShellRegular::getInstance ();
          shell->setup (w->getScene ().getOptions ().shell);
          shell->start (this);
        }
  
      if (render)
        w->run (shell);
  
      if (w->isClosed ())
        {
          erase (w);
          delete w;
          break;
        }
  
      if (w->isCloned ())
        {
          Render * w1 = w->clone ();
          insert (w1);
          break;
	}
      if (w->isCleared ())
        {
          w->clear ();
        }
    }

  *_shell = shell;

  {
    std::lock_guard<std::mutex> lk (passMutex);
    passes++;
  }
  passCond.notify_all ();
}

void WindowSet::waitPasses (int n)
{
  std::unique_lock<std::mutex> lk (passMutex);
  const long p = passes + n;
  while (running && (passes < p))
    passCond.wait_for (lk, std::chrono::milliseconds (100));
}

void WindowSet::updateWindows ()
{
  for (auto w : *this)
    {
      Field * f = w->getScene ().getCurrentField ();

      if (f == nullptr)
        continue;

      auto cg = w->getContext ();

      int d = 0.0f;

      if (w->getNext ())
        d = +1;
      if (w->getPrev ())
        d = -1;

      if (d == 0)
        continue;

      int rank = w->getScene ().getCurrentFieldRank ();
      auto fopts = opts.field[rank];

      float slot = std::max (0.0f, std::min (float (f->getSlotMax ()-1), f->getSlot ()+d));
      fopts.slot = slot;

      w->getScene ().setFieldOptions (rank, fopts);

    }
}

void WindowSet::run (Shell * shell)
{
  while (! empty ())
    {
      handleMasterWindow ();
      updateWindows ();
      runShell (&shell);
    }
  {
    std::lock_guard<std::mutex> lk (passMutex);
    running = false;
  }
  passCond.notify_all ();
}

Render * WindowSet::getWindowById (int id)
{
  for (auto w : *this)
    if (w->id () == id)
      return w;
  return nullptr;
}

void WindowSet::close ()
{
  for (auto win : *this)
    win->shouldClose ();
}


Render * WindowSet::createWindow (const Options & opts)
{
  Backend * backend = getBackend ();

  if (backend == nullptr)
    throw std::runtime_error ("No backend started : call glStart first");

  // A window, hidden or not (GLFW), or offscreen rendering (EGL)
  Render * gwindow = backend->createRender (opts);

  insert (gwindow);
  
  return gwindow;
}

WindowSet::WindowSet (const Options & o, bool newwin)
{
  opts = o;
  if (newwin)
    createWindow (opts);
}

WindowSet::~WindowSet ()
{
  // The windows left (bindings stop, synchronous shell)
  for (auto w : *this)
    delete w;
  clear ();
}

WindowSet * WindowSet::create (const Options & opts)
{
  // Interactive window sets
  if (getBackend () && getBackend ()->isInteractive ())
    {
      if (opts.diff.on)
        return new WindowDiffSet (opts);
      if (opts.review.on)
        return new WindowReviewSet (opts);
    }
  return new WindowSet (opts);
}

}

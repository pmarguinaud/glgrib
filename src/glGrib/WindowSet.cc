#include "glGrib/WindowSet.h"
#include "glGrib/WindowDiffSet.h"
#include "glGrib/WindowReviewSet.h"
#include "glGrib/Render.h"
#include "glGrib/Backend.h"
#include "glGrib/ShellRegular.h"

#include <algorithm>


namespace glGrib
{

void WindowSet::copyView (Render * wl)
{
  const OptionsView view = wl->getScene ().getViewOptions ();
  for (auto w : *this)
    if (w != wl)
      {
        // setViewOptions may rebuild buffers (vector arrows...)
        auto cg = w->getContext ();
        w->getScene ().setViewOptions (view);
        w->setDirty ();
      }
  // The copies are not changes to copy back
  for (auto w : *this)
    viewVersion = std::max (viewVersion, w->getScene ().getViewVersion ());
}

void WindowSet::handleMasterWindow ()
{
  Render * wl = nullptr;
  
  // The window made master last, not the first one in the set (ordered by address)
  for (auto w : *this)
    if (w->isMaster () && ((wl == nullptr) || (w->getMasterRank () > wl->getMasterRank ())))
      wl = w;
  for (auto w : *this)
    if (w->isMaster () && (w != wl))
      w->unsetMaster ();

  // Its view is copied when it changes, or when it becomes master; not at every pass
  if ((wl != nullptr) && ((wl != master) || (wl->getScene ().getViewVersion () > viewVersion)))
    copyView (wl);

  master = wl;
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
          // Held until the end of the pass, as if the shell had been started before (run)
          if (render && shell->started ())
            shell->lock ();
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
          auto cg = w->getContext ();
          w->clear ();
          w->setDirty ();
        }
    }

  *_shell = shell;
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
      // The current options of the field (keys, shell), not those of the command line
      auto fopts = f->getOptions ();

      // A diff reads the slot and the next one
      int last = f->getSlotMax () - 1 - (fopts.diff.on ? 1 : 0);
      float slot = std::max (0.0f, std::min (float (last), f->getSlot ()+d));
      fopts.slot = slot;

      w->getScene ().setFieldOptions (rank, fopts);
      w->setDirty ();

    }
}

void WindowSet::run (Shell * shell)
{
  while (! empty ())
    {
      // One lock for the main thread : the shell thread runs its commands between two passes
      // (and during the swaps, see Window::run)
      if (shell && shell->started ())
        shell->lock ();
      handleMasterWindow ();
      updateWindows ();
      runShell (&shell);
      // Render on demand (WP17) : no window has anything new to draw
      bool idle = true;
      for (auto w : *this)
        if (w->needsFrame ())
          idle = false;
      if (shell && shell->started ())
        shell->unlock ();
      // Wait for an event, at most 0.1 s; the shell thread may run its commands meanwhile, 
      // and wakes the main thread after each one
      if (idle && (! empty ()))
        (*begin ())->waitEvents (shell, 0.1);
    }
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

WindowSet * WindowSet::create (const Options & opts)
{
  // Interactive window sets; offscreen review and diff are rendered by the window 
  // (Render::renderOffscreen), with EGL as with GLFW
  if (getBackend () && getBackend ()->isInteractive () && (! opts.render.offscreen.on))
    {
      if (opts.diff.on)
        return new WindowDiffSet (opts);
      if (opts.review.on)
        return new WindowReviewSet (opts);
    }
  return new WindowSet (opts);
}

}

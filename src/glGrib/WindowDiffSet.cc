#include "glGrib/WindowDiffSet.h"
#include "glGrib/Backend.h"

#include <iostream>
#include <algorithm>


namespace glGrib
{

namespace
{

void setDiffOptions (OptionsField & opts1, OptionsField & opts2, 
                     const std::string & path1, const std::string & path2)
{
  opts1.diff.on = true;
  opts1.path.clear ();
  opts1.path.push_back (path1);
  opts1.path.push_back (path2);
  opts1.palette.name = "cold_hot";
  opts1.user_pref.on = false;
  opts2.path.clear ();
  opts2.path.push_back (path2);
}

}

WindowDiffSet::WindowDiffSet (const Options & o)
  : WindowSet (o, false)
{
  Options opts1 = getOptions (), opts2 = getOptions ();

  if (getOptions ().diff.path.size () != 2)
    throw std::runtime_error (std::string ("Option --diff.path requires two arguments"));


  auto fixOpts = [] (Options * opts)
  {
    opts->diff.on = false;
    opts->diff.path.clear ();
    for (size_t i = 0; i < opts->field.size (); i++)
      opts->field[i].path.clear ();
  };

  fixOpts (&opts1);
  fixOpts (&opts2);

  int maxWidth = 2000, maxHeight = 1000;
  if (getBackend ())
    getBackend ()->getScreenSize (&maxWidth, &maxHeight);

  // Side by side, each half the screen; a size given on the command line is kept
  const OptionsRender ropts;
  int width = maxWidth / 2, height = maxHeight;
  if (o.render.width != ropts.width)
    width = o.render.width;
  if (o.render.height != ropts.height)
    height = o.render.height;

  opts1.render.position.x = 0;
  opts1.render.position.y = 0;
  opts1.render.width = width;
  opts1.render.height = height;

  opts2.render.position.x = opts1.render.position.x + opts1.render.width;
  opts2.render.position.y = 0;
  opts2.render.width = width;
  opts2.render.height = height;

  cont1 = Container::create (getOptions ().diff.path[0], true);
  cont2 = Container::create (getOptions ().diff.path[1], true);


  cont1->buildIndex ();
  cont2->buildIndex ();

  rank = getNextRank ();

  if (rank < 0)
    throw std::runtime_error (std::string ("No common field in ") + getOptions ().diff.path[0] 
                            + " and " + getOptions ().diff.path[1]);

  const std::string & ext = cont1->getExt (rank);

  setDiffOptions (opts1.field[0], opts2.field[0], 
                  getOptions ().diff.path[0] + "%" + ext, 
                  getOptions ().diff.path[1] + "%" + ext);

  gwindow1 = createWindow (opts1);
  gwindow2 = gwindow1->clone ();

  gwindow2->setOptions (opts2.render);

  {
    auto cg = gwindow2->getContext ();
    gwindow2->setup (opts2);
  }

  insert (gwindow2);

  // Both windows have the view of the command line
  for (auto w : *this)
    viewVersion = std::max (viewVersion, w->getScene ().getViewVersion ());
}

void WindowDiffSet::handleMasterWindow ()
{
  gwindow1 = getWindow (gwindow1);
  gwindow2 = getWindow (gwindow2);

  // The window whose view changed last (input, shell, animation) since the last copy
  Render * wl = nullptr;
  for (auto w : {gwindow1, gwindow2})
    if ((w != nullptr) && (w->getScene ().getViewVersion () > viewVersion))
      if ((wl == nullptr) || (w->getScene ().getViewVersion () > wl->getScene ().getViewVersion ()))
        wl = w;

  if (wl != nullptr)
    copyView (wl);
}

// Messages of the first file are walked by position, skipping those that the
// second file does not have; the walk stops at both ends of the file
int WindowDiffSet::getNextRank () const
{
  for (int r = rank + 1; r < static_cast<int> (cont1->size ()); r++)
    if (cont2->hasExt (cont1->getExt (r)))
      return r;
  return -1;
}

int WindowDiffSet::getPrevRank () const
{
  for (int r = std::min (rank, static_cast<int> (cont1->size ())) - 1; r >= 0; r--)
    if (cont2->hasExt (cont1->getExt (r)))
      return r;
  return -1;
}

void WindowDiffSet::updateWindows ()
{
  gwindow1 = getWindow (gwindow1);
  gwindow2 = getWindow (gwindow2);

  bool next = false, prev = false;
  for (auto w : {gwindow1, gwindow2})
    if (w != nullptr)
      {
        next = w->getNext () || next;
        prev = w->getPrev () || prev;
      }

  int r = -1;

  // The indexes of files changed on disk are built again : the walk keeps its rank
  if (gwindow1->getNext () || gwindow2->getNext () || gwindow1->getPrev () || gwindow2->getPrev ())
    {
      cont1 = Container::create (cont1->getFile (), true);
      cont2 = Container::create (cont2->getFile (), true);
    }
  
  if (gwindow1->getNext () || gwindow2->getNext ())
    r = getNextRank ();
  
  if (gwindow1->getPrev () || gwindow2->getPrev ())
    r = getPrevRank ();
  
  if (r < 0)
    return;

  rank = r;

  const std::string & ext = cont1->getExt (rank);
  
  auto fopts1 = getOptions ().field[0];
  auto fopts2 = getOptions ().field[0];
  
  setDiffOptions (fopts1, fopts2, cont1->getFile () + "%" + ext, cont2->getFile () + "%" + ext);
  
  if (gwindow1 != nullptr)
    {
      // First window
      auto cg = gwindow1->getContext ();
      gwindow1->getScene ().setFieldOptions (0, fopts1);
      gwindow1->setDirty ();
    }
  
  if (gwindow2 != nullptr)
    {
      // Second window
      auto cg = gwindow2->getContext ();
      gwindow2->getScene ().setFieldOptions (0, fopts2);
      gwindow2->setDirty ();
    }
}

}

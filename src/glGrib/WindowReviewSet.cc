#include "glGrib/WindowReviewSet.h"

#include <iostream>
#include <algorithm>

namespace glGrib
{

WindowReviewSet::WindowReviewSet (const Options & o)
  : WindowSet (o, false)
{
  const auto & opts = getOptions ();
  Options opts_ = opts;

  if (opts.review.path->size () == 0)
    throw std::runtime_error (std::string ("Option --review.path is required"));


  cont = Container::create (opts.review.path, true);

  cont->buildIndex ();

  if (cont->size () == 0)
    throw std::runtime_error (cont->noField ());

  rank = 0;

  opts_.field[0].path.resize (1);
  opts_.field[0].path[0] = opts.review.path + "%" + cont->getExt (rank);

  gwindow = createWindow (opts_);
}

// Messages are walked by position : the walk stops at both ends of the file
int WindowReviewSet::getNextRank () const
{
  return rank + 1 < static_cast<int> (cont->size ()) ? rank + 1 : -1;
}

int WindowReviewSet::getPrevRank () const
{
  return std::min (rank, static_cast<int> (cont->size ())) - 1;
}

void WindowReviewSet::updateWindows ()
{
  gwindow = getWindow (gwindow);
  if (gwindow == nullptr)
    return;

  // The flags are cleared when they are read
  const bool next = gwindow->getNext (), prev = gwindow->getPrev ();

  int r = -1;

  // The index of a file changed on disk is built again : the walk keeps its rank
  if (next || prev)
    cont = Container::create (cont->getFile (), true);
  
  if (next)
    r = getNextRank ();
  
  if (prev)
    r = getPrevRank ();
  
  if (r < 0)
    return;

  rank = r;
  
  auto fopts = getOptions ().field[0];
  
  fopts.path.resize (1);
  fopts.path[0] = cont->getFile () + "%" + cont->getExt (rank);

  auto cg = gwindow->getContext ();
  gwindow->getScene ().setFieldOptions (0, fopts);
  gwindow->setDirty ();
  
}

}

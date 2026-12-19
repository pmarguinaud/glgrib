#include <netcdf>
#include <string>
#include <vector>
#include <algorithm>
#include <limits>
#include <cmath>

#include "glGrib/KdTree.h"

template <int N>
void glGrib::KdTree<N>::KdNode::display (bool all, const int depth) const
{
  const KdNode * node = this;
  const auto & points = *(node->points);

  auto spc = [](int i) { while (i > 0) { printf (" "); i--; } };

  for (int i = 0; i < N; i++)
    {
      spc (depth*2); 
      printf (" x[%d] = %12.4e %d\n", i, points[node->mid].x[i], node->dir);
    }

  if (node->prev)
    {
      spc (depth*2); printf ("-PREV\n");
      node->prev->display (all, depth+1);
    }
  if (node->next)
    {
      spc (depth*2); printf ("-NEXT\n");
      node->next->display (all, depth+1);
    }


  if (node->list.size ())
    {
      spc (depth*2); printf (" COUNT = %ld\n", node->list.size ());
    }


  if (all && node->list.size ())
    {
      spc (depth*2); printf (" LIST\n");
      
      for (const auto & p : node->list)
        {
          spc (depth*2); 
	  printf ("(");
	  for (int i = 0; i < N; i++)
            {
	      printf ("%12.4e", points[p].x[i]);
              if (i > 0)
                printf (",");
	    }
	  printf (")\n");
	}
    }

}

template <int N>
void glGrib::KdTree<N>::KdNode::build (int depth, int nPoint)
{
  // Split the points of this node at the median of their widest coordinate.
  // The list of indices is partitioned in place (nth_element : linear time, no copy
  // on the stack, which overflowed beyond 2 million points), then moved to the two
  // children. The recursion is serial : nested OpenMP regions at every node made the
  // build 5 times slower with 14 threads than with one.

  KdNode * node = this;
  auto & list = node->list;
  const int n = list.size ();
  const auto & points = *(node->points);

  if (n == 0)
    return;

  Point min (+std::numeric_limits<float>::max ());
  Point max (-std::numeric_limits<float>::max ());

  for (int i = 0; i < n; i++)
    {
      const Point & p = points[list[i]];
      for (int j = 0; j < N; j++)
        {
          min.x[j] = std::min (min.x[j], p.x[j]);
          max.x[j] = std::max (max.x[j], p.x[j]);
        }
    }

  float dx[N];
  for (int j = 0; j < N; j++)
    dx[j] = max.x[j] - min.x[j];

  float * dmax = std::max_element (&dx[0], &dx[0] + N);
  const int jmax = dmax - &dx[0];

  auto cmp = [jmax,&points] (int i, int j) 
    { return points[i].x[jmax] < points[j].x[jmax]; };

  const int i = n / 2;

  // Elements before i are not above the median, elements after i are not below
  std::nth_element (list.begin (), list.begin () + i, list.end (), cmp);

  node->mid = list[i]; 

  if (n < nPoint)
    return;

  if (*dmax > 0.)
    {
      node->dir = jmax;

      KdNode * prev = new KdNode (&points); prev->up = node;
      KdNode * next = new KdNode (&points); next->up = node;

      node->prev = prev;
      node->next = next;

      prev->list.assign (list.begin (), list.begin () + i);
      next->list.assign (list.begin () + i, list.end ());

      // Free the memory of this node's list (resize (0) would keep it)
      std::vector<int> ().swap (list);

      prev->build (depth+1, nPoint);
      next->build (depth+1, nPoint);
    }
}

template <int N>
typename glGrib::KdTree<N>::Result glGrib::KdTree<N>::KdNode::searchDumb (const Point & p) const
{
  Result r;
  const auto & points = *(this->points);
  const int n = points.size ();

  for (int i = 0; i < n; i++)
    {
      float dd = p.distance (points[i]);
      if (dd < r.dist)
        {
          r.rank = i;
	  r.dist = dd;
	  r.count++;
	}
    }

  return r;
}

template <int N>
void glGrib::KdTree<N>::KdNode::displayPath (const Point & p, const Point & q, FILE * fp) const
{
  const auto & points = *(this->points);
  Result r;

  searchDown (p, &r);

  const KdNode * node = r.node;

  fprintf (fp, "(");
  for (int i = 0; i < N; i++)
    fprintf (fp, "%12.4e%s", p.x[i], i < N ? ", " : ")");
  fprintf (fp, " %6d [%6d] %6d %f\n", 
           node->prev ? node->prev->id : -1, node->id, node->next ? node->next->id : -1,
	   p.distance (q));
  fprintf (fp, "\n");

  for (node = node->up; node; node = node->up)
    {
      const Point p = points[node->mid];
      fprintf (fp, "(");
      for (int i = 0; i < N; i++)
        fprintf (fp, "%12.4e%s", p.x[i], i < N ? ", " : ")");
      fprintf (fp, " %6d [%6d] %6d %f\n", 
               node->prev ? node->prev->id : -1, node->id, node->next ? node->next->id : -1,
	       p.distance (q));
      fprintf (fp, " ");
      for (int i = 0; i < N; i++)
        fprintf (fp, "%12s%s", node->dir == i ? "------------" : "", i < N ? "  " : " \n");
    }
}

template <int N>
float glGrib::KdTree<N>::KdNode::mindist (const Point & p) const
{
  const auto * node = this;
  const auto & points = node->getPoints ();
  float dist = p.distance (points[node->mid]);

  if (node->prev)
    dist = std::min (dist, node->prev->mindist (p));

  if (node->next)
    dist = std::min (dist, node->next->mindist (p));

  const int n = node->list.size ();
  for (int i = 0; i < n; i++)
    dist = std::min (dist, p.distance (points[node->list[i]]));

  return dist;
}

template <int N>
typename glGrib::KdTree<N>::Result glGrib::KdTree<N>::KdNode::search (const Point & p, int maxCount) const
{
  Result r;
  searchFull (p, &r, maxCount, nullptr);
  return r;
}

template <int N>
void glGrib::KdTree<N>::KdNode::searchFull 
(const Point & p, Result * r, int maxCount, const KdNode * stop, int depth) const
{
  const std::string indent (depth * 2, ' ');

  const auto & points = *(this->points);

  searchDown (p, r);

  for (const KdNode * node = r->node; node != stop; )
    {
      const KdNode * down = node;     // current node is down
      node = node->up;                // node above current node

      if (node == stop)
        break;

      // Distance to plan spanned by node above
      const int dir = node->dir, mid = node->mid;
      float dplan = std::abs (points[mid].x[dir] - p.x[dir]);
      float dnode = p.distance (points[node->mid]);  // distance to node above

      if (dnode < r->dist)
        {
          r->node = node; // node above is better, it is now the best node
	  r->rank = node->mid;
	  r->dist = dnode;
        }
      
      if ((dplan < r->dist) && (r->count < maxCount))
        {
	  Result r1;

          if ((down == node->prev) && node->next)
            {
              node->next->searchFull (p, &r1, maxCount, node, depth+1);
            }
          else 
          if ((down == node->next) && node->prev)
            {
              node->prev->searchFull (p, &r1, maxCount, node, depth+1); 
            }
      
          if (r1.dist < r->dist)
            {
	      r1.count += r->count;
	      *r = r1;
            }
        }

    }

}

template <int N>
void glGrib::KdTree<N>::KdNode::searchDown 
(const Point & p, Result * r) const
{
  const KdNode * node = this;
  const KdNode * next = node->next;
  const KdNode * prev = node->prev;
  const auto & points = *(node->points);

  r->count++;

  if (points[node->mid] == p)
    {
      r->rank = node->mid;
      r->node = this;
      r->dist = 0.;
      return;
    }

  if (next || prev)
    {
      if (next && (p.x[node->dir] >= points[node->mid].x[node->dir]))
        {
          next->searchDown (p, r);
	}
      else 
      if (prev && (p.x[node->dir] <= points[node->mid].x[node->dir]))
        {
          prev->searchDown (p, r);
	}
    }
  else
    {
      const int n = node->list.size ();
      r->node = node;

      for (int i = 0; i < n; i++)
        {
          const Point & q = points[node->list[i]];
          float dpq = p.distance (q);
	  if (dpq <= r->dist)
            {
              r->dist = dpq;
	      r->rank = node->list[i];
              r->count++;
	    }
        }
    }
}

template <int N>
void glGrib::KdTree<N>::build ()
{
  const int n = root.points->size ();
  root.list.resize (n);
  for (int i = 0; i < n; i++)
    root.list[i] = i;
  root.build (0);
  built = true;
}

template class glGrib::KdTree<3>;
template<> int glGrib::KdTree<3>::Id = 0;




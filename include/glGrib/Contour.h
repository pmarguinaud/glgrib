#pragma once

#include "glGrib/Geometry.h"

#include <vector>

namespace glGrib
{

namespace Contour
{

// What does not depend on the level : computed once, shared by all levels
class Domain
{
public:
  explicit Domain (const const_GeometryPtr & geometry)
  {
    setup (geometry, [] (int) { return false; });
  }
  // Triangles with a vertex for which missing (jglo) is true are not contoured;
  // they act as the boundary of the domain
  template <typename MISSING>
  Domain (const const_GeometryPtr & geometry, const MISSING & missing)
  {
    setup (geometry, missing);
  }
  // Triangles with an edge on the boundary or next to an excluded triangle : open lines start there
  const std::vector<int> & getEdgeTriangles () const
  {
    return edges;
  }
  bool isExcluded (int it) const
  {
    return (! excluded.empty ()) && excluded[it];
  }
private:
  template <typename MISSING>
  void setup (const const_GeometryPtr & geometry, const MISSING & missing)
  {
    const int nt = geometry->getNumberOfTriangles ();
    std::vector<char> isedge (nt);
    bool any = false;

    excluded.resize (nt);
#pragma omp parallel for reduction (||:any)
    for (int it = 0; it < nt; it++)
      {
        int jglo[3];
        geometry->getTriangleVertices (it, jglo);
        excluded[it] = missing (jglo[0]) || missing (jglo[1]) || missing (jglo[2]);
        any = any || excluded[it];
        isedge[it] = (! excluded[it]) && geometry->triangleIsEdge (it);
      }

    if (any)
      {
        // Neighbours of excluded triangles; each thread collects them, then they are marked
#pragma omp parallel
        {
          std::vector<int> next;
#pragma omp for nowait
          for (int it = 0; it < nt; it++)
            if (excluded[it])
              {
                int jglo[3], itri[3];
                glm::vec3 xyz[3];
                geometry->getTriangleNeighbours (it, jglo, itri, xyz);
                for (int i = 0; i < 3; i++)
                  if ((itri[i] >= 0) && (! excluded[itri[i]]))
                    next.push_back (itri[i]);
              }
#pragma omp critical
          for (int it : next)
            isedge[it] = true;
        }
      }
    else
      {
        excluded.clear ();
      }

    for (int it = 0; it < nt; it++)
      if (isedge[it])
        edges.push_back (it);
  }
  std::vector<int> edges;
  std::vector<char> excluded;
};

// Follow the line of level val0 that crosses triangle it0, if it was not followed yet.
// open : it0 is an edge triangle, and only open lines are wanted (first pass)
template <typename ISO, typename VAL>
void processTriangle
  (int it0, const VAL & val, float val0, bool * seen, 
   ISO * iso, const const_GeometryPtr & geometry, const Domain & domain, bool open)
{
  int count = 0;
  bool cont = true;
  bool edge = false;
  bool single = false; // Open line made of one segment, between two boundary edges of it0
  int it = it0;

  int jglo[3], itri[3];
  glm::vec3 xyz[3];
  float vv[3];

  // Edge i of the current triangle crosses the level
  auto crosses = [&vv, val0] (int i)
  {
    return (vv[i] < val0) != (vv[(i + 1) % 3] < val0);
  };

  // Edge i of the current triangle is on the boundary of the domain, or next to an excluded triangle
  auto boundary = [&itri, &domain] (int i)
  {
    return (itri[i] < 0) || domain.isExcluded (itri[i]);
  };

  // Emit the crossing point on edge i of the current triangle; the ends of the edge
  // are sorted by index, so that both triangles of the edge give the same point
  auto pushEdge = [&] (int i)
  {
    int iA = i, iB = (i + 1) % 3, iC = (i + 2) % 3;
    if (jglo[iA] > jglo[iB])
      std::swap (iA, iB);
    float a = (val0 - vv[iA]) / (vv[iB] - vv[iA]);
    iso->push (xyz[iA], xyz[iB], xyz[iC], jglo[iA], jglo[iB], jglo[iC], a);
  };

  iso->start ();

  while (cont)
    {
      cont = false;

      if (seen[it])
        break;

      seen[it] = true;

      // FAST
      geometry->getTriangleVertices (it, jglo);

      int n = 0;
      for (int i = 0; i < 3; i++)
        if (val(jglo[i]) < val0)
          n++;

      if ((n == 0) || (n == 3)) // 3 vertices have the same color
        break;

      // SLOW
      geometry->getTriangleNeighbours (it, jglo, itri, xyz);

      // Get values for current triangle
      for (int i = 0; i < 3; i++)
        vv[i] = val(jglo[i]);

      if (count == 0) // First triangle; see if it is at the edge of the domain
        {
          int c = 0;
          for (int i = 0; i < 3; i++)
            {
              int iA = i, iB = (i + 1) % 3;
              bool bA = vv[iA] < val0, bB = vv[iB] < val0;
              int itAB = itri[iA];
              if ((bA != bB) && (! seen[itAB]))
                c++;
            }
          edge = c != 2;

          // First pass : an edge triangle inside a line is not the start of an open line;
          // the line will be followed from one of its ends, or is closed (second pass)
          if (open && (! edge))
            {
              seen[it] = false;
              return;
            }

          // Start of an open line : emit the crossing point on the boundary. When no
          // edge leads to an unseen triangle (c == 0), the line is a single segment
          // between two boundary edges of this triangle
          if (edge)
            {
              int ib[3], nb = 0;
              for (int i = 0; i < 3; i++)
                if (crosses (i) && boundary (i))
                  ib[nb++] = i;
              if ((c > 0) && (nb > 0))
                {
                  pushEdge (ib[0]);
                }
              else if ((c == 0) && (nb == 2))
                {
                  pushEdge (ib[0]);
                  pushEdge (ib[1]);
                  single = true;
                }
            }
        }

      // Find a way out of current triangle
      for (int i = 0; i < 3; i++)
        if (crosses (i) && (! seen[itri[i]]))
          {
            pushEdge (i);
            it = itri[i];
            count++;
            cont = true;
            break;
          }

      // End of an open line : emit the crossing point on the boundary
      if ((! cont) && edge && (count > 0))
        for (int i = 0; i < 3; i++)
          if (crosses (i) && boundary (i))
            {
              pushEdge (i);
              break;
            }

      // Reset back seen array to false for the first triangle, so that closed lines can come back to it;
      // there, no unseen neighbour is left and the line stops; close () then adds the first point
      if ((count == 2) && (! edge))
        seen[it0] = false;
    }

  if ((count > 0) || single)
    iso->close (edge);

  return;
}

template <typename ISO, typename VAL>
void processTriangles (const const_GeometryPtr & geometry, const Domain & domain, 
                       const float level, ISO * iso, const VAL & val)
{
  const int nt = geometry->getNumberOfTriangles ();
  Buffer<bool> seen (nt + 1);

  // Excluded triangles are marked seen : lines stop there
  seen[0] = true;
  for (int it = 0; it < nt; it++)
    seen[it+1] = domain.isExcluded (it);
  
  // First visit edge triangles (open contours)
  for (int it : domain.getEdgeTriangles ())
    processTriangle (it, val, level, &seen[1], iso, geometry, domain, true);
  
  // Second : visit all triangles; lines not followed yet are closed
  for (int it = 0; it < nt; it++)
    processTriangle (it, val, level, &seen[1], iso, geometry, domain, false);
}

template <typename ISO, typename VAL>
void processTriangles (const const_GeometryPtr & geometry, const float level,
                       ISO * iso, const VAL & val)
{
  processTriangles (geometry, Domain (geometry), level, iso, val);
}


}

}

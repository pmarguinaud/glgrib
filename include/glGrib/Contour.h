#pragma once

#include "glGrib/Geometry.h"

namespace glGrib
{

namespace Contour
{

template <typename ISO, typename VAL>
void processTriangle
  (int it0, const VAL & val, float val0, bool * seen, 
   ISO * iso, const const_GeometryPtr & geometry)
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

  // Edge i of the current triangle is on the boundary of the domain
  auto boundary = [&itri] (int i)
  {
    return itri[i] < 0;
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
          if ((! edge) && geometry->triangleIsEdge (it))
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
void processTriangles (const const_GeometryPtr & geometry, const float level,
                      ISO * iso, const VAL & val)
{
  const int nt = geometry->getNumberOfTriangles ();
  Buffer<bool> seen (nt + 1);

  for (int i = 0; i < nt + 1; i++)
    seen[i] = false;
  seen[0] = true;
  
  // First visit edge triangles (open contours)
  for (int it = 0; it < nt; it++)
    if (geometry->triangleIsEdge (it))
      processTriangle (it, val, level, &seen[1], iso, geometry);
  
  // Second : visit inner triangles (closed contours)
  for (int it = 0; it < nt; it++)
    processTriangle (it, val, level, &seen[1], iso, geometry);
}


}

}

#include "glGrib/LabelCollision.h"
#include "glGrib/Trigonometry.h"

#include <algorithm>
#include <cmath>

namespace glGrib
{

bool LabelCollision::isUpToDate (const View & view) const
{
  return (view.getMVP () == MVP) && (view.getWidth () == width) && (view.getHeight () == height) 
      && (! visible.empty ());
}

void LabelCollision::update (const View & view, const labels_t & labels, float scale, float margin)
{
MVP = view.getMVP ();
  width = view.getWidth (); height = view.getHeight ();

  const size_t n = labels.size ();
  const float H = view.getHeight ();
  const float cs = 64.0f;     // Size of the cells of the screen grid
  const int nx = view.getWidth () / cs + 1, ny = view.getHeight () / cs + 1;

  // Order of the labels : priority, then labels already shown (so that they do
  // not flicker at the threshold while zooming), then rank
  std::vector<size_t> rank (n);
  for (size_t i = 0; i < n; i++)
    rank[i] = i;
  if (labels.priority.size () == n)
    std::stable_sort (rank.begin (), rank.end (), [&labels] (size_t a, size_t b) 
                      { return labels.priority[a] > labels.priority[b]; });
  std::vector<float> key (n);
  for (size_t r = 0; r < n; r++)
    {
      size_t i = rank[r];
      bool shown = (visible.size () == n) && visible[i];
      key[i] = static_cast<float> (r) / n - (shown ? 0.1f : 0.0f);
    }
  std::vector<size_t> order = rank;
  std::stable_sort (order.begin (), order.end (), [&key] (size_t a, size_t b) { return key[a] < key[b]; });

  // Screen boxes of the labels shown, in a grid of cells
  std::vector<glm::vec4> kept;
  std::vector<std::vector<int>> grid (nx * ny);

  std::vector<bool> show (n, false);

  for (size_t i : order)
    {
      if (labels.empty[i])
        continue;

      glm::vec3 xyz = scale * glm::vec3 (labels.X[i], labels.Y[i], labels.Z[i]);
      if (! view.isOnVisibleSide (xyz))
        continue;

      float sx, sy;
      view.getScreenCoordsFromXYZ (&sx, &sy, xyz);

      // Box of the label (units of the window height; letters are 1 / 50 of the
      // height per unit of the shader), rotated by its angle
      const float * b = &labels.box[4*i];
      float A = deg2rad * labels.A[i];
      float c = std::cos (A), s = std::sin (A);
      float x0 = +1e30f, y0 = +1e30f, x1 = -1e30f, y1 = -1e30f;
      for (int corner = 0; corner < 4; corner++)
        {
          float px = b[corner & 1 ? 2 : 0], py = b[corner & 2 ? 3 : 1];
          float qx = H * (c * px - s * py), qy = H * (s * px + c * py);
          x0 = std::min (x0, qx); x1 = std::max (x1, qx);
          y0 = std::min (y0, qy); y1 = std::max (y1, qy);
        }
      glm::vec4 r (sx + x0 - margin, sy + y0 - margin, sx + x1 + margin, sy + y1 + margin);

      int i0 = std::max (0, std::min (nx - 1, static_cast<int> (r.x / cs)));
      int i1 = std::max (0, std::min (nx - 1, static_cast<int> (r.z / cs)));
      int j0 = std::max (0, std::min (ny - 1, static_cast<int> (r.y / cs)));
      int j1 = std::max (0, std::min (ny - 1, static_cast<int> (r.w / cs)));

      bool free = true;
      for (int jj = j0; free && (jj <= j1); jj++)
        for (int ii = i0; free && (ii <= i1); ii++)
          for (int k : grid[jj * nx + ii])
            {
              const glm::vec4 & q = kept[k];
              if ((r.x < q.z) && (q.x < r.z) && (r.y < q.w) && (q.y < r.w))
                {
                  free = false;
                  break;
                }
            }

      if (! free)
        continue;

      show[i] = true;
      for (int jj = j0; jj <= j1; jj++)
        for (int ii = i0; ii <= i1; ii++)
          grid[jj * nx + ii].push_back (kept.size ());
      kept.push_back (r);
    }

  visible = show;
}

}

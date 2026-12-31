#include "glGrib/View.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Projection.h"
#include "Formulas.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <cctype>
#include <cmath>
#include <stdexcept>

namespace glGrib
{

namespace
{

// Number of clip distances written by shaders (see shaders/include/projection.h)
const int nclip = 4;

// Cylindrical projections : primitives closer to the cut than this are dropped;
// must be smaller than pi / 2 (distance between the cut and the region drawn by a pass)
const float cutBand = 0.45f * pi;


// Schmidt transform (as in shaders/include/schmidt.h);
// the inverse transform is obtained with 1 / stretch
const glm::vec3 schmidt (const glm::vec3 & pos, const glm::mat3 & rotd, const glm::mat3 & roti,
                         float stretch)
{
  glm::vec3 xyz = glm::normalize (roti * pos);
  float lon = formulas::lonOfPos (xyz);
  float lat = formulas::schmidtLat (formulas::latOfPos (xyz), stretch);
  xyz = lonlat2xyz (lon, lat);
  return glm::normalize (rotd * xyz);
}

// Longitude of p, or lon if p is too close to a pole
float lonOf (const glm::vec3 & p, float lon)
{
  if ((p.x * p.x + p.y * p.y) < 1.0e-10f)
    return lon;
  return std::atan2 (p.y, p.x);
}

}

const glm::mat3 & View::getCoordm () const
{
  return coordm;
}

void View::calcCoordm ()
{
  coordm = glm::mat3 (1.0f);
  if (opts.trans.on && (opts.trans.matrix.size () == 9))
    {
      const std::vector<float> & m = opts.trans.matrix;
      coordm = glm::mat3 (glm::vec3 (m[0], m[1], m[2]),
                          glm::vec3 (m[3], m[4], m[5]),
                          glm::vec3 (m[6], m[7], m[8]));
      auto ii = coordm * glm::transpose (coordm) - glm::mat3 (1.0f);
      float ddd = std::sqrt (glm::dot (ii[0], ii[0])
                         + glm::dot (ii[1], ii[1])
                         + glm::dot (ii[2], ii[2]));
      float eps = 1e-7;
      if (std::fabs (ddd) > eps)
        {
          throw std::runtime_error ("coordm is not an orthogonal matrix");
        }
    }
}

const glm::vec3 View::toFrame (const glm::vec3 & xyz) const
{
  glm::vec3 p = glm::normalize (xyz);
  if (opts.zoom.on)
    {
      p = schmidt (p, zoom_rotd, zoom_roti, opts.zoom.stretch);
    }
  if (opts.trans.on)
    p = getCoordm () * p;
  return p;
}

const glm::vec3 View::fromFrame (const glm::vec3 & xyz) const
{
  glm::vec3 p = glm::normalize (xyz);
  if (opts.trans.on)
    p = glm::transpose (getCoordm ()) * p;
  if (opts.zoom.on)
    {
      p = schmidt (p, zoom_rotd, zoom_roti, 1.0f / opts.zoom.stretch);
    }
  return p;
}

void View::delMVP (Program * program) const
{
  glDisable (GL_SCISSOR_TEST);
}

int View::getNumberOfPasses () const
{
  return ps.current ()->isCut () ? 3 : 1;
}

bool View::isPassNeeded (int p) const
{
  if (! ps.current ()->isCut ())
    return true;
  // Margin : a band that only touches the window adds nothing
  const float eps = 1.0e-4f;
  switch (p)
    {
      case 0: return (dlonminWindow < +halfpi - eps) && (dlonmaxWindow > -halfpi + eps);
      case 1: return dlonmaxWindow > +halfpi + eps;
      case 2: return dlonminWindow < -halfpi - eps;
    }
  return true;
}

void View::enableClipping () const
{
  if (isPlane ())
    for (int i = 0; i < nclip; i++)
      glEnable (GL_CLIP_DISTANCE0 + i);
}

void View::disableClipping () const
{
  for (int i = 0; i < nclip; i++)
    glDisable (GL_CLIP_DISTANCE0 + i);
}

void View::setMVP (Program * program) const
{
  program->set ("MVP", MVP);
  program->set ("proj", ps.current ()->getType ());


  program->set ("schmidt_apply", opts.zoom.on);

  if (opts.zoom.on)
    {
      program->set ("schmidt_rotd", zoom_rotd);
      program->set ("schmidt_roti", zoom_roti);
      program->set ("schmidt_stretch", float (opts.zoom.stretch));
    }

  bool apply_coordm = opts.trans.on;
  program->set ("apply_coordm", apply_coordm);
  if (apply_coordm)
    {
      program->set ("COORDM", getCoordm ());
    }

  if (isPlane ())
    {
      program->set ("proj_lonc", lonc);
      program->set ("proj_kc", kc);
      program->set ("proj_par", ps.current ()->getParameters ());
      program->set ("proj_ndc", kc / halfHeight);
      program->set ("proj_ndc2map", ndc2map);

      int wrap = 0;
      float shift = 0.0f, xmin = -1.0e+6f, xmax = +1.0e+6f;

      if (ps.current ()->isCut ())
        {
          // X is the longitude from the central meridian
          // Pass 0 : X in [-pi,pi[, draw [-pi/2,pi/2], drop primitives near X = +/-pi
          // Pass 1 : X in [0,2pi[, draw [pi/2,pi], drop primitives near X = 0
          // Pass 2 : same as pass 1, draw [pi,3pi/2] shifted by -2pi
          switch (pass)
            {
              case 0: wrap = 0; shift = 0.0f;        xmin = -halfpi; xmax = +halfpi;      break;
              case 1: wrap = 1; shift = 0.0f;        xmin = +halfpi; xmax = pi;           break;
              case 2: wrap = 1; shift = -twopi;      xmin = pi;      xmax = pi + halfpi;  break;
            }
        }

      float latmax = getClipLat ();

      program->set ("proj_wrap", wrap);
      program->set ("proj_shift", shift);
      program->set ("proj_xmin", xmin);
      program->set ("proj_xmax", xmax);
      program->set ("proj_cut", cutBand);
      float ymax = 0.0f;
      switch (ps.current ()->getType ())
        {
          case Projection::LATLON:   ymax = latmax; break;
          case Projection::MERCATOR: ymax = formulas::mercatorY (latmax); break;
          default:                   ymax = pi; // These maps have a finite size
        }
      program->set ("proj_ymax", ymax);
      // Polar projections : points beyond latitude view.clip.polar in the other
      // hemisphere are not drawn (1 +/- z < dmin)
      float latpolar = getClipPolar ();
      program->set ("proj_dmin", 1.0f - std::sin (latpolar));
    }

  if (opts.clip.on)
    {
      float xmin = width  * opts.clip.xmin, xmax = width  * opts.clip.xmax,
	    ymin = height * opts.clip.ymin, ymax = height * opts.clip.ymax;
      glEnable (GL_SCISSOR_TEST);
      glScissor (xmin, ymin, xmax-xmin, ymax-ymin);
    }
}

float View::getHalfHeight0 () const
{
  // Half height of the window at its centre, in Earth radii, as seen on the globe
  switch (typeFromString (opts.transformation))
    {
      case ORTHOGRAPHIC:
        return 1.05f * opts.fov / 20.0f;
      case PERSPECTIVE:
      default:
        return std::max (opts.distance - 1.0f, 0.01f) * std::tan (glm::radians (float (opts.fov)) / 2.0f);
    }
}

void View::calcMVPPlane ()
{
  Projection * p = ps.current ();

  glm::vec3 pc = toFrame (lonlat2xyz (glm::radians (float (opts.lon)), glm::radians (float (opts.lat))));

  const glm::vec3 pa = toFrame (lonlat2xyz (glm::radians (anchorLon), glm::radians (anchorLat)));

  if (opts.meridian.on)
    {
      lonc = glm::radians (float (opts.meridian.lon));
    }
  else if (p->followsView ())
    {
      lonc = lonOf (pc, glm::radians (float (opts.lon)));
    }
  else
    {
      lonc = lonOf (pa, glm::radians (anchorLon));
    }

  // Without view.parallels.on, the latitude of the view when the projection was chosen
  if (opts.parallels.on)
    p->setParallels (glm::radians (float (opts.parallels.lat1)), glm::radians (float (opts.parallels.lat2)), false);
  else
    p->setParallels (formulas::latOfPos (pa), formulas::latOfPos (pa), true);

  centre = p->map (pc, lonc);
  kc = p->scale (pc);
  halfHeight = kc * getHalfHeight0 ();

  const float ratio = getRatio ();
  const float r = glm::radians (float (opts.roll));
  const float cr = std::cos (r), sr = std::sin (r);
  const float ax = 1.0f / (ratio * halfHeight), ay = 1.0f / halfHeight;

  // World coordinates are (depth, X, Y); glm matrices are column major
  glm::mat4 m (0.0f);
  m[1][0] = +ax * cr; m[2][0] = -ax * sr; m[3][0] = -ax * (cr * centre.x - sr * centre.y);
  m[1][1] = +ay * sr; m[2][1] = +ay * cr; m[3][1] = -ay * (sr * centre.x + cr * centre.y);
  m[0][2] = -0.1f;
  m[3][3] = +1.0f;

  glm::mat4 trans = glm::mat4 (1.0f);

  if ((! opts.center.on) && (ratio > 1.0f))
    trans = glm::translate (trans, glm::vec3 ((ratio - 1.0f) / 2.0f, 0.0f, 0.0f));

  projection = trans;
  view       = m;
  model      = glm::mat4 (1.0f);
  MVP = projection * view * model;

  // Range of longitudes shown by the window : the window is [-1,1] in normalized device
  // coordinates, shifted by trans; invert the affine transform at its corners
  const float tx = trans[3][0];
  ndc2map = glm::vec2 (cr / ax, sr / ay);
  glm::vec2 corner[4];
  int ic = 0;
  // Objects are clipped by their anchor, which may be outside of the window : margin
  // (cylindrical maps : they are clipped exactly)
  const float margin = p->isCylindrical () ? 1.0f : 1.2f;
  for (float xn : {-1.0f, +1.0f})
  for (float yn : {-1.0f, +1.0f})
    {
      float u = (xn - tx) / ax, v = yn / ay;
      corner[ic++] = centre + margin * glm::vec2 (cr * u + sr * v, cr * v - sr * u);
    }
  p->getLonRange (corner, &dlonminWindow, &dlonmaxWindow);
}

void View::calcMVP ()
{
  Projection::type pt = Projection::typeFromString (opts.projection);
  ps.setType (pt);

  viewport   = glm::vec4 (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height));

  if (isPlane ())
    {
      calcMVPPlane ();
      return;
    }

  float coslon = glm::cos (glm::radians (float (opts.lon))),
        sinlon = glm::sin (glm::radians (float (opts.lon))),
        coslat = glm::cos (glm::radians (float (opts.lat))),
        sinlat = glm::sin (glm::radians (float (opts.lat)));

  glm::vec3 pos
    (opts.distance * coslon * coslat,
     opts.distance * sinlon * coslat,
     opts.distance *          sinlat);

  float ratio = static_cast<float> (width) / static_cast<float> (height);

  glm::mat4 trans = glm::mat4 (1.0f);

  if ((! opts.center.on) && (ratio > 1.0f))
    trans = glm::translate (trans, glm::vec3 ((ratio - 1.0f) / 2.0f, 0.0f, 0.0f));


  // (Roll, pitch, yaw) matrix
  glm::mat3 RPY = glm::rotate (glm::mat4 (1.0f), glm::radians (float (opts.roll )), glm::vec3 (0.0f, 0.0f, 1.0f))
                * glm::rotate (glm::mat4 (1.0f), glm::radians (float (opts.yaw  )), glm::vec3 (0.0f, 1.0f, 0.0f))
                * glm::rotate (glm::mat4 (1.0f), glm::radians (float (opts.pitch)), glm::vec3 (1.0f, 0.0f, 0.0f));


  // Matrix to go from/to local coordinate system
  glm::mat3 R = glm::mat3 (glm::vec3 (-sinlon         , +coslon         ,    0.0f),
                           glm::vec3 (+coslon * sinlat, +sinlon * sinlat, -coslat),
                           glm::vec3 (-coslon * coslat, -sinlon * coslat, -sinlat));

  glm::vec3 posOR = glm::inverse (R) * - pos; // Coordinates of origin in local system,
                                              // should be = glm::vec3 (0.0f, 0.0f, opts.distance)
  glm::vec3 posQR = RPY * posOR;              // Rotate origin in local coordinates system
  glm::vec3 posQr = R * posQR + pos;          // Coordinates of rotated origin back in original system

  glm::vec3 up = R * RPY * glm::vec3 (+0.0f, -1.0f, 0.0f);

  glm::mat4 p;
  switch (typeFromString (opts.transformation))
    {
      case PERSPECTIVE:
        p = glm::perspective (glm::radians (float (opts.fov)), ratio, 0.1f, 100.0f);
	break;
      case ORTHOGRAPHIC:
        const float margin = 1.05;
	float zoom = opts.fov / 20.0f;
        p = glm::ortho (-ratio * margin * zoom, +ratio * margin * zoom,
			 -1.0f * margin * zoom,  +1.0f * margin * zoom,
			 0.100f, 100.0f);
	break;
    }

  projection = trans * p;

  view       = glm::lookAt (pos, posQr, up);
  model      = glm::mat4 (1.0f);
  MVP = projection * view * model;
}

void View::setViewport (int w, int h)
{
  width = w;
  height = h;
  calcMVP ();
}

int View::getScreenCoordsFromLatLon (float * xpos, float * ypos, float lat, float lon) const
{
  lat = glm::radians (lat);
  lon = glm::radians (lon);

  glm::vec3 pos = lonlat2xyz (lon, lat);

  return getScreenCoordsFromXYZ (xpos, ypos, pos);
}

int View::getLatLonFromScreenCoords (float xpos, float ypos, float * lat, float * lon) const
{
  glm::vec3 pos;

  if (! getXYZFromScreenCoords (xpos, ypos, &pos))
    return 0;

  *lat = glm::degrees (formulas::latOfPos (pos));
  *lon = glm::degrees (formulas::lonOfPos (pos));

  return 1;
}

int View::getScreenCoordsFromXYZ (float * xpos, float * ypos, const glm::vec3 & xyz) const
{
  glm::vec3 pos = xyz;

  if (isPlane ())
    {
      glm::vec2 XY = ps.current ()->map (toFrame (xyz), lonc);
      pos = glm::vec3 (0.0f, XY.x, XY.y);
    }

  pos = project (pos);

  *xpos = pos.x;
  *ypos = pos.y;

  return 1;
}

bool View::isOnVisibleSide (const glm::vec3 & xyz) const
{
  if (isPlane ())
    return true;
  glm::vec4 c = glm::inverse (view * model) * glm::vec4 (0.0f, 0.0f, 0.0f, 1.0f);
  glm::vec3 camera = glm::vec3 (c) / c.w;
  return glm::dot (xyz, camera - xyz) > 0.0f;
}

glm::vec4 View::getFarSidePlane () const
{
  glm::mat4 inv = glm::inverse (view * model);
  if (typeFromString (opts.transformation) == ORTHOGRAPHIC)
    {
      // Parallel rays : the visible hemisphere faces the camera
      glm::vec3 back = glm::normalize (glm::vec3 (inv * glm::vec4 (0.0f, 0.0f, 1.0f, 0.0f)));
      return glm::vec4 (back, 0.0f);
    }
  glm::vec4 c = inv * glm::vec4 (0.0f, 0.0f, 0.0f, 1.0f);
  glm::vec3 camera = glm::vec3 (c) / c.w;
  // Camera inside the sphere : nothing hidden
  if (glm::length (camera) <= 1.0f)
    return glm::vec4 (0.0f, 0.0f, 0.0f, -1.0f);
  // Points beyond the horizon of the camera : dot (p, camera) < 1
  return glm::vec4 (camera, 1.0f);
}

float View::getClipLat () const
{
  return glm::radians (glm::clamp (90.0f - opts.clip.dlat, 1.0f, 89.9f));
}

float View::getClipPolar () const
{
  return glm::radians (glm::clamp (float (opts.clip.polar), -89.0f, 89.0f));
}

std::vector<glm::vec3> View::getOutline (float scale) const
{
  std::vector<glm::vec3> p;

  if (isPlane ())
    {
      for (const glm::vec2 & xy : ps.current ()->outline (getClipLat (), getClipPolar ()))
        p.push_back (glm::vec3 (scale - 1.0f, xy.x, xy.y));
      return p;
    }

  // Horizon : circle of centre a c, of radius r, c being the direction of the camera
  const glm::vec4 plane = getFarSidePlane ();
  const glm::vec3 n = glm::vec3 (plane);
  const float d = glm::length (n);

  // Camera inside the sphere of radius 1, or of radius scale
  if ((d == 0.0f) || ((plane.w != 0.0f) && (d <= scale)))
    return p;

  const glm::vec3 c = n / d;
  const float a = plane.w != 0.0f ? scale * scale / d : 0.0f;
  const float r = std::sqrt (scale * scale - a * a);
  const glm::vec3 u = glm::normalize (glm::cross (c, std::abs (c.z) < 0.9f ? glm::vec3 (0.0f, 0.0f, 1.0f) : glm::vec3 (1.0f, 0.0f, 0.0f)));
  const glm::vec3 v = glm::cross (c, u);

  const int np = 720;
  for (int i = 0; i <= np; i++)
    {
      const float t = twopi * static_cast<float> (i % np) / static_cast<float> (np);
      p.push_back (a * c + r * (std::cos (t) * u + std::sin (t) * v));
    }

  return p;
}

int View::getXYZFromScreenCoords (float xpos, float ypos, glm::vec3 * xyz) const
{
  if (isPlane ())
    {
      // The transform is affine : any depth will do
      glm::vec3 w = unproject (glm::vec3 (xpos, ypos, 0.5f));
      glm::vec3 p;
      if (! ps.current ()->unmap (glm::vec2 (w.y, w.z), lonc, &p))
        return 0;
      *xyz = fromFrame (p);
      return 1;
    }

  glm::vec3 xa = unproject (glm::vec3 (xpos, ypos, +0.985601f));
  glm::vec3 xb = unproject (glm::vec3 (xpos, ypos, +0.900000f));

  const ProjectionXYZ * p = static_cast<const ProjectionXYZ *> (ps.current ());

  if (! p->unproject (xa, xb, xyz))
    return 0;

  return 1;
}

float View::fracToDistAtNadir (float frac) const
{
  return pixelToDistAtNadir (height * frac);
}

float View::pixelToDistAtNadir (float pixels) const
{
  if (isPlane ())
    return pixels * 2.0f * halfHeight / static_cast<float> (height) / kc;

  float lon = deg2rad * opts.lon, lat = deg2rad * opts.lat;

  float coslon0 = std::cos (lon), sinlon0 = std::sin (lon);
  float coslat0 = std::cos (lat), sinlat0 = std::sin (lat);

  glm::vec3 pos0 = glm::vec3 (coslon0 * coslat0, sinlon0 * coslat0, sinlat0);

  float xpos0, ypos0;
  getScreenCoordsFromXYZ (&xpos0, &ypos0, pos0);

  float xpos1 = xpos0, ypos1 = ypos0 + pixels;

  glm::vec3 pos1;

  if (getXYZFromScreenCoords (xpos1, ypos1, &pos1))
    {
      // Double precision required here
      glm::dvec3 dpos0 = pos0;
      glm::dvec3 dpos1 = pos1;
      dpos0 = glm::normalize (dpos0);
      dpos1 = glm::normalize (dpos1);
      return acos (glm::dot (dpos0, dpos1));
    }
  else
    {
      return pi;
    }
}

void View::move (OptionsView * o, int dx, int dy) const
{
  if (! isPlane ())
    {
      o->lat = float (o->lat) + 5.0f * dy;
      o->lon = float (o->lon) + 5.0f * dx;
      return;
    }

  // Plane projections : move by 10% of the height of the window
  const float step = 0.2f * halfHeight;
  const float r = glm::radians (float (opts.roll));
  const float cr = std::cos (r), sr = std::sin (r);
  glm::vec2 c = centre + step * (float (dx) * glm::vec2 (cr, -sr) + float (dy) * glm::vec2 (sr, cr));

  glm::vec3 p;
  if (! ps.current ()->unmap (c, lonc, &p))
    return;

  p = fromFrame (p);

  o->lat = glm::degrees (formulas::latOfPos (p));
  o->lon = glm::degrees (lonOf (p, glm::radians (float (o->lon))));
}

void View::resetMeridian ()
{
  anchorLon = opts.lon;
  anchorLat = opts.lat;
  calcMVP ();
}

void View::setOptions (const OptionsView & o)
{
  bool reset = Projection::typeFromString (o.projection) != Projection::typeFromString (opts.projection);
  opts = o;
  calcCoordm ();
  calcZoom ();
  if (reset)
    resetMeridian ();
  else
    calcMVP ();
}

void View::setup (const OptionsView & o)
{
  opts = o;
  calcCoordm ();
  calcZoom ();
  resetMeridian ();
}

View::transform_type View::typeFromString (std::string str)
{
  for (size_t i = 0; i < str.length (); i++)
    str[i] = std::toupper (str[i]);
#define if_type(x) if (str == #x) return x
    if_type (PERSPECTIVE);
    if_type (ORTHOGRAPHIC);
#undef if_type
  throw std::runtime_error ("Unknown transformation `" + str
                          + "' : valid transformations are PERSPECTIVE, ORTHOGRAPHIC");
}

void View::toggleTransformType ()
{
  if (typeFromString (opts.transformation) == PERSPECTIVE)
    opts.transformation = "ORTHOGRAPHIC";
  else
    opts.transformation = "PERSPECTIVE";
  calcMVP ();
}


void View::calcZoom ()
{
  float lonP = opts.zoom.lon, latP = opts.zoom.lat;

  glm::mat4 zoom4rotd, zoom4roti;
  zoom4rotd = glm::rotate (glm::mat4 (1.0f),
                           glm::radians (+90.0f-static_cast<float> (latP)),
                           glm::vec3 (-sinf (glm::radians (lonP)),
                                      +cosf (glm::radians (lonP)),
                                      0.0f))
            * glm::rotate (glm::mat4 (1.0f),
                           glm::radians (+180.0f+static_cast<float> (lonP)),
                           glm::vec3 (0.0f, 0.0f, 1.0f));


  zoom4roti = glm::rotate (glm::mat4 (1.0f),
              glm::radians (-180.0f-static_cast<float> (lonP)),
              glm::vec3 (0.0f, 0.0f, 1.0f))
            * glm::rotate (glm::mat4 (1.0f),
                           glm::radians (-90.0f+static_cast<float> (latP)),
                           glm::vec3 (-sinf (glm::radians (lonP)),
                                      +cosf (glm::radians (lonP)),
                                      0.0f));

  zoom_rotd = glm::mat3 (zoom4rotd);
  zoom_roti = glm::mat3 (zoom4roti);
}

}

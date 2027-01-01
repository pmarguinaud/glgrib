#include "glGrib/Scene.h"
#include "glGrib/Units.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Clear.h"
#include "glGrib/FieldVector.h"

#include <algorithm>
#include <sys/time.h>
#include <typeinfo>
#include <cxxabi.h>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cmath>
#include <iostream>
#include <limits>
#include <exception>
#include <algorithm>

namespace glGrib
{

namespace
{

// Name of the class of an object, for the messages of glCheck
template <typename T>
const std::string className (const T * obj)
{
  int status = 0;
  char * str = abi::__cxa_demangle (typeid (*obj).name (), nullptr, nullptr, &status);
  std::string name = (status == 0) && str ? str : typeid (*obj).name ();
  free (str);
  return name;
}

}

void Scene::clear ()
{
  glGrib::clear (*this);
  Options opts;
  setup (opts);
}

Scene & Scene::operator= (const Scene & other)
{

  if (this != &other)
    {
      d = other.d;
     
      for (auto f : fieldlist)
        if (f != nullptr)
          delete f;
     
      fieldlist.clear ();
     
      for (auto f : other.fieldlist)
        if (f == nullptr)
          fieldlist.push_back (nullptr);
        else
          fieldlist.push_back (f->clone ());


      for (auto f : geopointslist)
        if (f != nullptr)
          delete f;
     
      geopointslist.clear ();
     
      for (auto f : other.geopointslist)
        if (f == nullptr)
          geopointslist.push_back (nullptr);
        else
          geopointslist.push_back (f->clone ());


   }
  return *this;
}

Scene::~Scene () 
{
  for (auto f : fieldlist)
    if (f != nullptr)
      delete f;
  for (auto f : geopointslist)
    if (f != nullptr)
      delete f;
}

void Scene::render (const Object3D * obj) const
{
  render (obj, d.opts.scene.light);
}

void Scene::render (const Object3D * obj, const OptionsLight & light) const
{
  if (obj == nullptr)
    return;
  if (! obj->isReady ())
    return;
  if (! obj->visible ())
    return;
  // Plane projections : objects are clipped by the projection, and cylindrical 
  // projections need several passes to draw objects across the date line
  d.view.enableClipping ();
  for (bool front : {false, true})
    for (int pass = 0; pass < d.view.getNumberOfPasses (); pass++)
      {
        if (! d.view.isPassNeeded (pass))
          continue;
        d.view.setPass (pass);
        if (front)
          obj->renderFront (d.view, light);
        else
          obj->render (d.view, light);
      }
  d.view.setPass (0);
  d.view.disableClipping ();
  if (glDebugOn ())
    glCheck (className (obj));
}

void Scene::render (const Object2D * obj) const
{
  if (obj == nullptr)
    return;
  if (! obj->isReady ())
    return;
  obj->render (obj->getSide () == Object2D::LEFT ? d.MVP_L : d.MVP_R);
  if (glDebugOn ())
    glCheck (className (obj));
}

void Scene::render () const
{
  const OptionColor & bg = d.opts.scene.background;
  glClearColor (bg.r / 255.0f, bg.g / 255.0f, bg.b / 255.0f, 0.0f);
  glClear (GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  // Debugging aid : a triangle drawn with the TEST shaders
  if (d.opts.scene.test.on && d.test.isReady ())
    d.test.render (d.view, d.opts.scene.light);

  // The light darkens the landscape, the fields and the geopoints (unless their
  // light.on is off), not the overlays
  const OptionsLight & light = d.opts.scene.light;
  OptionsLight nolight = light;
  nolight.on = false;

  std::vector<std::pair<const Object3D*,const OptionsLight*>> obj_list;

  obj_list.push_back (std::make_pair (&d.landscape, &light));

  for (auto f : fieldlist)
    if (f != nullptr)
      obj_list.push_back (std::make_pair (f, f->isLit () ? &light : &nolight));

  for (auto f : geopointslist)
    if (f != nullptr)
      obj_list.push_back (std::make_pair (f, f->getOptions ().light.on ? &light : &nolight));

  obj_list.push_back (std::make_pair (&d.coast, &nolight));
  obj_list.push_back (std::make_pair (&d.border, &nolight));
  obj_list.push_back (std::make_pair (&d.rivers, &nolight));
  obj_list.push_back (std::make_pair (&d.departements, &nolight));
  for (const auto & l : d.lines)
    obj_list.push_back (std::make_pair (&l, &nolight));
  obj_list.push_back (std::make_pair (&d.grid, &nolight));
  obj_list.push_back (std::make_pair (&d.cities, &nolight));
  obj_list.push_back (std::make_pair (&d.land, &nolight));


  // Sort 3D objects : render farther first; objects of equal scale keep the
  // order of the list (fields after the landscape, in the order given), and the
  // last one drawn wins (GL_LEQUAL)
  std::stable_sort (obj_list.begin (), obj_list.end (), 
                    [] (const std::pair<const Object3D*,const OptionsLight*> & a, 
                        const std::pair<const Object3D*,const OptionsLight*> & b) 
                    { return a.first->getScale () < b.first->getScale (); });


  for (auto obj : obj_list)
    render (obj.first, *obj.second);

  // On top of the map; it is not clipped by the projection, one pass is enough
  if (d.outline.isReady () && d.outline.visible ())
    {
      d.outline.render (d.view, nolight);
      if (glDebugOn ())
        glCheck ("Outline");
    }

  render (&d.section.getPath ());

  render (&d.image);

  render (&d.section);

  auto renderColorbar = [this] (const Colorbar & c)
  {
    Colorbar::source_t source;
    if (c.isReady () && getColorbarSource (c.getOptions (), &source))
      render (&c);
  };
  renderColorbar (d.colorbar);
  for (const auto & c : d.legend)
    renderColorbar (c);

  render (&d.mapscale);

  render (&d.arrowkey);

  render (&d.strmess);

  // Reports of the observations picked
  for (auto f : geopointslist)
    if ((f != nullptr) && f->visible ())
      render (f->getPickPanel ());

  render (&d.strdate);

  render (&d.strtitle);

  render (&d.ticks);

  for (auto & str : d.str)
    render (&str);

}

// Date of the scene : the current field if it is ready, else the first ready field

const OptionDate * Scene::getDate ()
{
  auto date = [] (const Field * fld) -> const OptionDate *
  {
    if ((fld == nullptr) || (! fld->isReady ()))
      return nullptr;
    const std::vector<FieldMetadata> & meta = fld->getMeta ();
    return meta.size () >= 1 ? &meta[0].term : nullptr;
  };

  if (const OptionDate * d = date (getCurrentField ()))
    return d;

  for (auto fld : fieldlist)
    if (const OptionDate * d = date (fld))
      return d;

  return nullptr;
}

namespace
{

// Date as a string, with a strftime format

std::string formatDate (const OptionDate & date, const std::string & format)
{
  const time_t t = OptionDate::tFromDate (date);
  struct tm tm;
  memset (&tm, 0, sizeof (tm));
  gmtime_r (&t, &tm);
  char tmp[256];
  size_t len = strftime (tmp, sizeof (tmp), format.c_str (), &tm);
  return std::string (tmp, len);
}

// Position of the sun (NOAA solar position equations) : declination (lat) and
// longitude where the local solar time is hour (12 : point under the sun)

void sunPosition (const OptionDate & date, float hour, float * lon, float * lat)
{
  const time_t t = OptionDate::tFromDate (date);
  struct tm tm;
  memset (&tm, 0, sizeof (tm));
  gmtime_r (&t, &tm);

  const int year = tm.tm_year + 1900;
  const bool leap = ((year % 4 == 0) && (year % 100 != 0)) || (year % 400 == 0);
  const double ut = tm.tm_hour + tm.tm_min / 60.0 + tm.tm_sec / 3600.0;   // hours

  // Fractional year
  const double g = 2.0 * M_PI / (leap ? 366.0 : 365.0) * (tm.tm_yday + (ut - 12.0) / 24.0);

  // Equation of time (minutes) and declination (radians)
  const double eqtime = 229.18 * (0.000075 + 0.001868 * std::cos (g) - 0.032077 * std::sin (g)
                      - 0.014615 * std::cos (2.0 * g) - 0.040849 * std::sin (2.0 * g));
  const double decl = 0.006918 - 0.399912 * std::cos (g) + 0.070257 * std::sin (g)
                    - 0.006758 * std::cos (2.0 * g) + 0.000907 * std::sin (2.0 * g)
                    - 0.002697 * std::cos (3.0 * g) + 0.00148  * std::sin (3.0 * g);

  // Local solar time (minutes) = 60 ut + eqtime + 4 lon
  *lon = static_cast<float> ((60.0 * (hour - ut) - eqtime) / 4.0);
  *lat = static_cast<float> (decl * 180.0 / M_PI);
}

}

namespace
{

// x modulo y, in [0, y[

float ffmod (float x, float y)
{
  x = std::fmod (x, y);
  return x < 0.0f ? x + y : x;
}

// Longitude in [-180, 180[

float wrapLon (float lon)
{
  lon = ffmod (lon + 180.0f, 360.0f) - 180.0f;
  return lon >= 180.0f ? lon - 360.0f : lon;
}

}

void Scene::updateLight ()
{
  // Westward, as the sun over the earth; from the second image
  if (d.opts.scene.light.rotate.on)
    d.opts.scene.light.lon = wrapLon (d.opts.scene.light.lon 
                           - d.opts.scene.light.rotate.rate * static_cast<float> (d.dstep));

  const OptionDate * date = nullptr;

  if (d.opts.scene.light.date_from_grib.on)
    date = getDate ();
  else if (d.opts.scene.light.date.year != 0)
    date = &d.opts.scene.light.date;

  if (date != nullptr)
    {
      float lon, lat;
      sunPosition (*date, 12.0f, &lon, &lat);
      d.opts.scene.light.lat = lat;
      d.opts.scene.light.lon = wrapLon (lon);
    }
}

void Scene::updateView ()
{
  OptionsView o = d.view.getOptions ();
  const float lon0 = o.lon, lat0 = o.lat, fov0 = o.fov;

  // Eastward, as the earth turns : the longitude at the centre decreases; from the second image
  if (d.opts.scene.rotate_earth.on)
    o.lon = wrapLon (o.lon - d.opts.scene.rotate_earth.rate * static_cast<float> (d.dstep));
  bool resize = false;

  // A travelling set (command line or shell) starts at this update
  if (d.travelling_reset)
    {
      d.travelling_start = d.tstep;
      d.travelling_fov = o.fov;   // Positions without fov keep the field of view of the start
      d.travelling_reset = false;
    }

  if (d.opts.scene.travelling.on)
    {
      float frames = d.opts.scene.travelling.frames;
      float a = static_cast<float> (d.tstep - d.travelling_start) / frames;
      if (a <= 1)
        {
          if (d.opts.scene.travelling.ease.on)
            a = a * a * (3.0f - 2.0f * a);

          const auto & pos1 = d.opts.scene.travelling.pos1;
          const auto & pos2 = d.opts.scene.travelling.pos2;

          // Great circle from pos1 to pos2 (slerp)
          glm::vec3 p1 = lonlat2xyz (deg2rad * pos1.lon, deg2rad * pos1.lat);
          glm::vec3 p2 = lonlat2xyz (deg2rad * pos2.lon, deg2rad * pos2.lat);
          float c = std::max (-1.0f, std::min (1.0f, glm::dot (p1, p2)));
          float omega = std::acos (c);

          if (std::sin (omega) > 1.0e-4f)
            {
              glm::vec3 p = (std::sin ((1.0f - a) * omega) * p1 + std::sin (a * omega) * p2) / std::sin (omega);
              glm::vec2 lonlat = xyz2lonlat (glm::normalize (p));
              o.lon = wrapLon (rad2deg * lonlat.x);
              o.lat = rad2deg * lonlat.y;
            }
          else
            {
              // Same or antipodal positions : longitude (shortest way) and latitude interpolated
              float dlon21 = ffmod (pos2.lon - pos1.lon, 360);
              float dlon12 = ffmod (pos1.lon - pos2.lon, 360);
              float dlon = dlon21 > dlon12 ? -dlon12 : dlon21;
              o.lon = wrapLon (pos1.lon + dlon * a);
              o.lat = pos1.lat + (pos2.lat - pos1.lat) * a;
            }

          // Geometric zoom : the same ratio at each step
          float fov1 = pos1.fov <= 0.0f ? d.travelling_fov : pos1.fov;
          float fov2 = pos2.fov <= 0.0f ? d.travelling_fov : pos2.fov;
          o.fov = fov1 * std::pow (fov2 / fov1, a);

          // Objects are resized once the view is at its new position
          resize = true;
        }
    }
  else if ((d.opts.scene.lon_at_hour >= 0.0f) && 
           (d.opts.scene.lon_at_hour <= 24.0f))
    {
      const OptionDate * date = getDate ();
      if (date != nullptr)
        {
          float lon, lat;
          sunPosition (*date, d.opts.scene.lon_at_hour, &lon, &lat);
          o.lon = wrapLon (lon);
        }
    }

  d.view.setOptions (o);

  if ((float (o.lon) != lon0) || (float (o.lat) != lat0) || (float (o.fov) != fov0))
    setViewChanged ();

  if (resize)
    {
      reSize ();
    }
  else
    {
      d.ticks.reSize (d.view);
      d.mapscale.reSize (d.view);
    }
}

void Scene::updateInterpolation ()
{
  if (d.opts.scene.interpolation.on)
    {
      int slotmax = 0;

      for (auto f : fieldlist)
        if (f != nullptr)
          slotmax = std::max (slotmax, f->getSlotMax ());

      slotmax--;

      float slot = static_cast<float> (d.tstep / static_cast<double> (d.opts.scene.interpolation.frames));
      if (slot > slotmax)
        slot = slotmax;

      // Create a field again only when its slot changes
      for (size_t j = 0; j < fieldlist.size (); j++)
        {
          // Each field stops at its own last slot
          float slotj = slot;
          if (fieldlist[j] != nullptr)
            slotj = std::max (0.0f, std::min (slotj, static_cast<float> (fieldlist[j]->getSlotMax () - 1)));
          if ((fieldlist[j] != nullptr) && (d.opts.field[j].slot == slotj))
            continue;
          OptionsField opts = d.opts.field[j];
          opts.slot = slotj;
          setFieldOptions (j, opts);
	}
    }
}


void Scene::updateDate ()
{
  if (d.opts.scene.date.on)
    {
      const OptionDate * date = getDate ();

      if (date != nullptr)
        {
          std::string str = formatDate (*date, d.opts.scene.date.format);
          if (strdate != str)
            {
              strdate = str;
              d.strdate.update (strdate);
            }
	}
    }
}

std::string Scene::getCurrentFieldName () const
{
  std::string name;

  Field * fld = getCurrentField ();
  if (fld != nullptr) 
    {
      const std::vector<FieldMetadata> & meta = fld->getMeta ();
      name = meta[0].getName ();
    }
  else if (const GeoPoints * points = getCurrentGeoPoints ())
    {
      // Observations : name, units, channel and level of the values
      name = points->getTitle ();
    }
  return name;
}

void Scene::updateTitle ()
{
  if (d.opts.scene.title.on)
    {
      std::string title = d.opts.scene.title.text;
      std::string fname = getCurrentFieldName ();

      if ((fname != "") && (title == ""))
        {
          title = fname;
          // A difference (path[slot] - path[slot+1]) says so (decision FP12)
          const Field * fld = getCurrentField ();
          if ((fld != nullptr) && fld->getOptions ().diff.on)
            title = title + " (difference)";
        }
      if (strtitle != title)
        {
          strtitle = title;
          glGrib::clear (d.strtitle);
          FontPtr font = getGlGribFontPtr (d.opts.scene.title.font);
          d.strtitle.setup (font, title, d.opts.scene.title.x, 
                              d.opts.scene.title.y, d.opts.scene.title.font.bitmap.scale, 
                              StringTypes::str2align (d.opts.scene.title.a));
          d.strtitle.setSide (d.opts.scene.title.side == "RIGHT" ? Object2D::RIGHT : Object2D::LEFT);
          d.strtitle.setForegroundColor (d.opts.scene.title.font.color.foreground);
          d.strtitle.setBackgroundColor (d.opts.scene.title.font.color.background);
          d.strtitle.setHalo (d.opts.scene.title.font.halo.width);
        }
    }
}

bool Scene::getColorbarSource (const OptionsColorbar & o, Colorbar::source_t * source) const
{
  const bool selected = (o.field_rank < 0) && (o.geopoints_rank < 0);
  const Field * fld = nullptr;
  const GeoPoints * points = nullptr;

  if (selected)
    {
      fld = getCurrentField ();
      points = getCurrentGeoPoints ();
    }
  else if (o.geopoints_rank >= 0)
    {
      if (o.geopoints_rank < static_cast<int> (geopointslist.size ()))
        points = geopointslist[o.geopoints_rank];
    }
  else if (o.field_rank < static_cast<int> (fieldlist.size ()))
    {
      fld = fieldlist[o.field_rank];
    }

  source->ratio = static_cast<float> (d.view.getWidth ()) / static_cast<float> (d.view.getHeight ());

  if ((fld != nullptr) && fld->useColorBar () && (selected || (fld->isReady () && fld->visible ())))
    {
      source->palette = &fld->getPalette ();
      source->classes = fld->getFillClasses ();
      if (o.histogram.on && (fld->getValues ().size () > 0))
        source->values = fld->getValues ()[0];
      if (fld->getMeta ().size () > 0)
        {
          const FieldMetadata & meta = fld->getMeta ()[0];
          source->valmis = meta.valmis;
          source->title = meta.getName ();
          source->units = meta.units;
        }
      return true;
    }

  if ((points != nullptr) && points->useColorBar () && (selected || (points->isReady () && points->visible ())))
    {
      source->palette = &points->getColorBarPalette ();
      if (o.histogram.on)
        source->values = points->getColorBarValues ();
      source->title = points->getTitle ();
      return true;
    }

  return false;
}

void Scene::updateColorbar ()
{
  auto update = [this] (Colorbar & c)
  {
    Colorbar::source_t source;
    if (c.isReady () && getColorbarSource (c.getOptions (), &source))
      c.update (source);
  };
  update (d.colorbar);
  for (auto & c : d.legend)
    update (c);
}

void Scene::updateArrowKey ()
{
  // Reference arrow of the first vector field drawn with arrows of variable length
  for (auto fld : fieldlist)
    {
      const FieldVector * vec = dynamic_cast<const FieldVector *> (fld);
      if ((vec == nullptr) || (! vec->isReady ()) || (! vec->visible ()))
        continue;
      const auto & arrow = vec->getOptions ().vector.arrow;
      if ((! arrow.on) || arrow.fixed.on)
        continue;
      d.arrowkey.update (d.view, vec->getArrowLength (), vec->getArrowRef (), 
                         arrow.head_size, arrow.head_min, arrow.width);
      return;
    }
  d.arrowkey.update (d.view, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
}

void Scene::updateSection ()
{
  // The field chosen, otherwise the selected one, otherwise the first vertical section. A hidden
  // field stays in the panel : its wall may be hidden
  auto vertical = [] (const Field * f)
  {
    return (f != nullptr) && f->isReady () && (f->getKind () == Field::VERTICAL);
  };
  const int rank = d.section.getOptions ().field_rank;
  const Field * field = nullptr;
  if (rank >= 0)
    field = rank < static_cast<int> (fieldlist.size ()) ? fieldlist[rank] : nullptr;
  else if (vertical (getCurrentField ()))
    field = getCurrentField ();
  else
    for (auto f : fieldlist)
      if ((field == nullptr) && vertical (f))
        field = f;
  d.section.update (vertical (field) ? field : nullptr, d.view);
}

void Scene::updateGeoPoints ()
{
  for (auto points : geopointslist)
    if (points != nullptr)
      points->update ();
}

void Scene::updateFields ()
{
  for (auto fld : fieldlist)
    if (fld != nullptr)
      fld->update ();
}

// Length of the timeline in frames : the travelling and the interpolation from start to end

int Scene::getTimelineFrames () const
{
  int frames = 1;

  if (d.opts.scene.travelling.on)
    frames = std::max (frames, d.opts.scene.travelling.frames + 1);

  if (d.opts.scene.interpolation.on)
    {
      int slotmax = 0;
      for (auto f : fieldlist)
        if (f != nullptr)
          slotmax = std::max (slotmax, f->getSlotMax ());
      if (slotmax > 1)
        frames = std::max (frames, (slotmax - 1) * d.opts.scene.interpolation.frames + 1);
    }

  return frames;
}

namespace
{

double getClock ()
{
  struct timeval tv;
  gettimeofday (&tv, nullptr);
  return static_cast<double> (tv.tv_sec) + 1.0e-6 * static_cast<double> (tv.tv_usec);
}

}

// realtime : in a window, where --scene.fps gives the time base

void Scene::update (bool realtime)
{
  // Time of the animations, in frames : one per update, or fps per second in a window
  const double clock = getClock ();
  if (d.nupdate == 0)
    d.dstep = 0.0;
  else if (realtime && (d.opts.scene.fps > 0.0f))
    d.dstep = (clock - d.tclock) * d.opts.scene.fps;
  else
    d.dstep = 1.0;
  d.tclock = clock;
  d.tstep += d.dstep;

  // Fields first : the view, the light, the date and the colour bar follow them
  updateInterpolation ();
  updateView ();
  updateLight ();
  updateDate ();
  updateTitle ();
  updateGeoPoints ();
  updateFields ();
  updateColorbar ();
  updateArrowKey ();
  updateSection ();
  // In a window, after the first frame, the line layers are read in the background;
  // elsewhere (offscreen, synchronous shell) in the frame, so that the images do not depend on timing
  d.linesasync = realtime && (d.nupdate > 0);
  collectLines ();
  updateLinesResolution ();

  d.nupdate++;

}

void Scene::setup (const Options & o)
{
  d.opts = o;

  if (d.opts.scene.test.on)
    d.test.setup ();

  setViewport (d.opts.render.width, d.opts.render.height);
  setViewOptions (d.opts.view);
  setLightOptions (d.opts.scene.light);

  setObjectOptions (d.image, d.opts.scene.image);

  // Handles kept by the loader : u and v for vector fields, two slots with
  // interpolation; at least a few, for fields added later by the shell
  {
    size_t size = 0;
    for (const auto & f : d.opts.field)
      {
        if (f.path.size () == 0)
          continue;
        std::string type = f.type;
        std::transform (type.begin (), type.end (), type.begin (), ::toupper);
        const bool vector = (type == "VECTOR") || (type == "STREAM") || (type == "PARTICLE");
        size += (vector ? 2 : 1) * (d.opts.scene.interpolation.on ? 4 : 1);
      }
    ld.setSize (std::max (size, static_cast<size_t> (4)));
  }

  setLandscapeOptions (d.opts.landscape);
  setGridOptions (d.opts.grid);
  setOutlineOptions (d.opts.outline);
  setTicksOptions (d.opts.ticks);
  setLandOptions (d.opts.land);

  for (auto f : d.opts.field)
    fieldlist.push_back ((Field *)nullptr);

  // Interpolation : the palette takes the range of all the time steps
  if (d.opts.scene.interpolation.on)
    for (auto & f : d.opts.field)
      setInterpolationRange (&f);

  for (size_t i = 0; i < d.opts.field.size (); i++)
    setFieldOptions (i, d.opts.field[i]);

  // After the fields : the lines may be restricted to their domain
  setCoastOptions (d.opts.coast);
  setBorderOptions (d.opts.border);
  setRiversOptions (d.opts.rivers);
  setDepartementsOptions (d.opts.departements);
  for (size_t i = 0; i < d.lines.size (); i++)
    setUserLinesOptions (i, d.opts.lines[i]);

  setDateOptions (d.opts.scene.date);
  setTitleOptions (d.opts.scene.title);
  setTextOptions (d.opts.scene.text);
  setCitiesOptions (d.opts.cities);

  for (auto p : d.opts.geopoints)
    geopointslist.push_back ((GeoPoints *)nullptr);

  for (size_t i = 0; i < d.opts.geopoints.size (); i++)
    setGeoPointsOptions (i, d.opts.geopoints[i]);

  setMapScaleOptions (d.opts.mapscale);
  setArrowKeyOptions (d.opts.arrowkey);
  setSectionOptions (d.opts.section);
  setColorBarOptions (d.opts.colorbar);
  for (size_t i = 0; i < d.legend.size (); i++)
    setLegendOptions (i, d.opts.legend[i]);

  d.currentFieldRank = d.opts.scene.select.field_rank;

  warnAnimations ();
  d.setupdone = true;


  if (d.opts.scene.center.on)
    centerOnCurrentField ();

  reSize ();
}

// Range of the values of all the time steps of a scalar field, for the palette, unless
// the options give it (the user preferences, read when the field is created, take precedence)

void Scene::setInterpolationRange (OptionsField * o)
{
  if (o->path.size () < 2)
    return;

  std::string type = o->type;
  std::transform (type.begin (), type.end (), type.begin (), ::toupper);
  if ((type != "SCALAR") && (type != "CONTOUR") && (type != "ISOFILL"))
    return;

  const bool dmin = Palette::isDefaultMin (o->palette.min), dmax = Palette::isDefaultMax (o->palette.max);
  if ((! dmin) && (! dmax))
    return;

  float min = +std::numeric_limits<float>::max (), max = -std::numeric_limits<float>::max ();

  try
    {
      for (const auto & path : o->path)
        {
          // A metadata-only load (nullptr) gives no range since loading-fixes (#46) : decode
          FieldMetadata meta;
          BufferPtr<float> data;
          ld.load (&data, path, o->geometry, &meta, o->missing);
          UnitConversion (o->units, meta, o->diff.on).apply (&meta);
          min = std::min (min, meta.valmin);
          max = std::max (max, meta.valmax);
        }
    }
  catch (const std::runtime_error & e)
    {
      return;   // The field will report the error
    }

  if (min > max)
    return;

  if (dmin)
    o->palette.min = min;
  if (dmax)
    o->palette.max = max;
}

// Animations that drive the same value : one warning at setup

void Scene::warnAnimations () const
{
  const auto & s = d.opts.scene;
  const bool lon_at_hour = (s.lon_at_hour >= 0.0f) && (s.lon_at_hour <= 24.0f);
  const bool date = s.light.date_from_grib.on || (s.light.date.year != 0);

  if (s.travelling.on && lon_at_hour)
    std::cerr << "Warning: --scene.travelling overrides --scene.lon_at_hour while it runs" << std::endl;
  if (s.travelling.on && s.rotate_earth.on)
    std::cerr << "Warning: --scene.travelling overrides --scene.rotate_earth while it runs" << std::endl;
  if (lon_at_hour && s.rotate_earth.on)
    std::cerr << "Warning: --scene.lon_at_hour overrides --scene.rotate_earth" << std::endl;
  if (s.light.on && date && s.light.rotate.on)
    std::cerr << "Warning: the date of the light (--scene.light.date or date_from_grib) overrides --scene.light.rotate" << std::endl;
}

void Scene::centerOnCurrentField ()
{
  Field * field = getCurrentField ();
  if (field != nullptr)
    {
      const_GeometryPtr geometry = field->getGeometry ();
      if (d.opts.scene.center.gridpoint < 0)
        {
          geometry->getView (&d.view);
          d.view.resetMeridian ();
        }
      else
        {
          OptionsView view_opts = d.view.getOptions ();
          float lon, lat;
          geometry->index2latlon (d.opts.scene.center.gridpoint, &lat, &lon);
          view_opts.lat = lat * rad2deg;
          view_opts.lon = lon * rad2deg;
          d.view.setOptions (view_opts);
          d.view.resetMeridian ();
        }
      setViewChanged ();
    }
}

void Scene::setViewport (int _width, int _height)
{
  d.view.setViewport (_width, _height);
  float width = d.view.getWidth (), height = d.view.getHeight ();
  float ratio = width / height;

  d.MVP_L = glm::ortho (0.0f, ratio, 0.0f, 1.0f, 0.1f, 100.0f)
          * glm::lookAt (glm::vec3 (+1.0f,0.0f,0.0f), glm::vec3 (0,0,0), glm::vec3 (0,0,1));
  
  d.MVP_R = glm::ortho (1.0f - ratio, 1.0f, 0.0f, 1.0f, 0.1f, 100.0f)
          * glm::lookAt (glm::vec3 (+1.0f,0.0f,0.0f), glm::vec3 (0,0,0), glm::vec3 (0,0,1));
}

void Scene::reSize ()
{
  d.landscape.reSize (d.view);
  d.coast.reSize (d.view);
  d.border.reSize (d.view);
  d.rivers.reSize (d.view);
  d.departements.reSize (d.view);
  for (auto & l : d.lines)
    l.reSize (d.view);
  d.grid.reSize (d.view);
  d.outline.reSize (d.view);
  d.ticks.reSize (d.view);
  d.mapscale.reSize (d.view);
  for (auto f : fieldlist)
    if (f)
      f->reSize (d.view);
  updateArrowKey ();
}

const Options Scene::getOptions () const
{
  Options o = d.opts;

  o.view           = d.view.getOptions ();
  o.landscape      = d.landscape.getOptions ();
  o.grid           = d.grid.getOptions ();
  o.outline        = d.outline.getOptions ();
  o.ticks          = d.ticks.getOptions ();
  o.coast          = d.coast.getOptions ();
  o.border         = d.border.getOptions ();
  o.rivers         = d.rivers.getOptions ();
  o.departements   = d.departements.getOptions ();
  for (size_t i = 0; i < d.lines.size (); i++)
    o.lines[i] = d.lines[i].getOptions ();
  o.cities         = d.cities.getOptions ();
  o.mapscale       = d.mapscale.getOptions ();
  o.arrowkey       = d.arrowkey.getOptions ();
  o.section        = d.section.getOptions ();
  o.land           = d.land.getOptions ();

  for (size_t i = 0; i < fieldlist.size (); i++)
    if (fieldlist[i] != nullptr)
      o.field[i] = fieldlist[i]->getOptions ();

  for (size_t i = 0; i < geopointslist.size (); i++)
    if (geopointslist[i] != nullptr)
      o.geopoints[i] = geopointslist[i]->getOptions ();

  return o;
}

bool Scene::isAnimated () const
{
  const auto & s = d.opts.scene;

  if (s.rotate_earth.on || s.light.rotate.on || s.interpolation.on)
    return true;

  // A travelling moves the view until its last frame, then stays there
  if (s.travelling.on && (d.travelling_reset || (d.tstep - d.travelling_start <= s.travelling.frames)))
    return true;

  for (auto f : fieldlist)
    {
      if ((f == nullptr) || (! f->visible ()))
        continue;
      const auto & o = f->getOptions ();
      switch (f->getKind ())
        {
          case Field::PARTICLE:
            return true;
          case Field::STREAM:
            if (o.stream.motion.on)
              return true;
            break;
          case Field::SCALAR:
            // The mask uncovers the field frame after frame
            if (o.scalar.mask.on)
              return true;
            break;
          default:
            break;
        }
    }

  for (auto p : geopointslist)
    if ((p != nullptr) && p->getOptions ().time.on)
      return true;

  return false;
}

void Scene::setViewOptions (const OptionsView & o)
{
  d.view.setup (o);
  setViewChanged ();
  reSize ();
  // A view set from the shell may need another resolution at once (no frame without a window)
  updateLinesResolution ();
}

void Scene::setLandscapeOptions (const OptionsLandscape & o)
{
  // The image is not read again when its path and format do not change
  Landscape::image_t image = d.landscape.getImage ();
  glGrib::clear (d.landscape);
  try
    {
      d.landscape.setup (&ld, o, image);
    }
  catch (const std::exception & e)
    {
      glGrib::clear (d.landscape);
      std::cout << "Cannot load landscape : " << e.what () << std::endl;
    }
}

void Scene::setGeoPointsOptions (int j, const OptionsGeoPoints & o)
{
  if (geopointslist[j] != nullptr)
    delete geopointslist[j];

  geopointslist[j] = new GeoPoints ();
  geopointslist[j]->setup (o, fieldlist);
}

void Scene::setFieldOptions (int j, const OptionsField & o)
{
  if (fieldlist[j] != nullptr)
    delete fieldlist[j];

  // Keep the options given (shell, keys) : the interpolation starts from them
  if (&d.opts.field[j] != &o)
    d.opts.field[j] = o;

  fieldlist[j] = Field::create (o, &ld);

  if (fieldlist[j] != nullptr)
    {
      fieldlist[j]->reSize (d.view);
      fieldlist[j]->setOffscreen (d.opts.render.offscreen.on);
    }

  if (d.opts.scene.center.on)
    centerOnCurrentField ();

  d.fieldboxdone = false;
  if (d.setupdone)
    updateLinesDomain ();
}

// Union of the boxes of the fields loaded (each box is computed once per geometry)
const LonLatBox & Scene::getFieldBox ()
{
  if (! d.fieldboxdone)
    {
      LonLatBox box;
      bool first = true;
      for (auto fld : fieldlist)
        {
          if (fld == nullptr)
            continue;
          const_GeometryPtr geometry = fld->getGeometry ();
          if (geometry == nullptr)
            continue;
          if (first)
            box = geometry->getLonLatBox ();
          else
            box.merge (geometry->getLonLatBox ());
          first = false;
        }
      d.fieldbox = box;
      d.fieldboxdone = true;
    }
  return d.fieldbox;
}

std::vector<Lines *> Scene::getLineLayers ()
{
  std::vector<Lines *> list = {&d.coast, &d.border, &d.rivers, &d.departements};
  for (auto & l : d.lines)
    list.push_back (&l);
  return list;
}

// Read again the line layers fitted to the fields if the box of the fields has changed
void Scene::updateLinesDomain ()
{
  const auto layers = getLineLayers ();
  if (std::none_of (layers.begin (), layers.end (), [] (const Lines * l) { return l->fitsFieldBox (); }))
    return;

  const LonLatBox & box = getFieldBox ();

  // Copies of the options : the setters clear the objects first
  if (d.coast.fitsFieldBox () && (d.coast.getFieldBox () != box))
    setCoastOptions (OptionsCoast (d.coast.getOptions ()));
  if (d.border.fitsFieldBox () && (d.border.getFieldBox () != box))
    setBorderOptions (OptionsBorder (d.border.getOptions ()));
  if (d.rivers.fitsFieldBox () && (d.rivers.getFieldBox () != box))
    setRiversOptions (OptionsRivers (d.rivers.getOptions ()));
  if (d.departements.fitsFieldBox () && (d.departements.getFieldBox () != box))
    setDepartementsOptions (OptionsDepartements (d.departements.getOptions ()));
  for (size_t i = 0; i < d.lines.size (); i++)
    if (d.lines[i].fitsFieldBox () && (d.lines[i].getFieldBox () != box))
      setUserLinesOptions (i, OptionsUserLines (d.lines[i].getOptions ()));
}

namespace
{

// --*.lines.resolution auto : the resolution is the coarsest one (c l i h f) whose threshold
// is not above the size of a pixel at the centre of the view (km); the threshold of each
// resolution is the tolerance of the GSHHG simplification (25, 5, 1, 0.2 km for c l i h) : 
// the lines are within a pixel of the full resolution. The resolution read changes only when 
// the size of a pixel is lines_hyst times past a threshold. Wide lines (NP14 F) : the thresholds
// are multiplied by the width, a line w pixels wide shows no more detail than w pixels
const char lines_res[] = "clihf";
const float lines_kmpp[] = {25.0f, 5.0f, 1.0f, 0.2f};
const float lines_hyst = 1.25f;
const float earth_km = 6371.229f;

int linesLevel (float kmpp)
{
  for (int i = 0; i < 4; i++)
    if (kmpp >= lines_kmpp[i])
      return i;
  return 4;
}

}

LonLatBox Scene::getViewBox () const
{
  const View & view = d.view;
  const float w = view.getWidth (), h = view.getHeight ();
  const int n = 16;
  std::vector<float> lon, lat;

  // Points of the edge of the screen
  for (int i = 0; i <= n; i++)
    {
      const float f = static_cast<float> (i) / static_cast<float> (n);
      const float xy[4][2] = {{f * w, 0.0f}, {f * w, h}, {0.0f, f * h}, {w, f * h}};
      for (const auto & p : xy)
        {
          float la, lo;
          if (! view.getLatLonFromScreenCoords (p[0], p[1], &la, &lo))
            return LonLatBox ();
          lon.push_back (lo);
          lat.push_back (la);
        }
    }

  // A pole on the screen : all longitudes
  auto seen = [&view, w, h] (float z)
  {
    float x, y;
    view.getScreenCoordsFromXYZ (&x, &y, glm::vec3 (0.0f, 0.0f, z));
    return (x >= 0.0f) && (x <= w) && (y >= 0.0f) && (y <= h) 
        && view.isOnVisibleSide (glm::vec3 (0.0f, 0.0f, z));
  };

  return LonLatBox::fromPoints (lon, lat, seen (+1.0f), seen (-1.0f));
}

LinesAuto Scene::chooseLinesAuto (const OptionsLines & o, const LinesAuto * current)
{
  LinesAuto a;

  // No resolution letter in the name of the file : auto does nothing
  if (Lines::pathOfResolution (o.path, 'c') == "")
    return a;

  // Size of a pixel : mean over an eighth of the height of the screen (one pixel is 
  // too small for the float computations at large zooms), one pixel if this is off the Earth
  const float n = std::max (1.0f, std::floor (d.view.getHeight () / 8.0f));
  float dist = d.view.pixelToDistAtNadir (n);
  float kmpp = earth_km * dist / n;
  if (dist >= pi - 1e-3f)
    kmpp = earth_km * d.view.pixelToDistAtNadir (1.0f);
  // Size of the smallest detail a line can show : a pixel, or the width of a wide line
  const float kmpl = kmpp * std::max (1.0f, static_cast<float> (o.width));
  int k = linesLevel (kmpl);

  // Hysteresis : keep the current resolution while it is between the coarsest and the 
  // finest that a pixel lines_hyst times larger or smaller would choose
  if ((current != nullptr) && (current->resolution.length () == 1))
    {
      const int lo = linesLevel (kmpl * lines_hyst), hi = linesLevel (kmpl / lines_hyst);
      const int c = std::string (lines_res).find (current->resolution[0]);
      k = std::min (std::max (c, lo), hi);
    }

  a.resolution = std::string (1, lines_res[k]);
  a.kmpp = kmpp;

  // Resolutions h and f, or views of these resolutions (wide lines read a coarser file) : 
  // the box of the view, widened by half its size (at least 1 degree), unless bounds are 
  // given; kept while the view stays inside. With fit, Lines::prepare reads the 
  // intersection of this box and the box of the fields (NP14 G)
  if (((k >= 3) || (linesLevel (kmpp) >= 3)) && (! LonLatSelection (o).isOn ()))
    {
      const LonLatBox v = getViewBox ();
      if (v.on)
        {
          if ((current != nullptr) && (current->resolution == a.resolution) 
           && current->box.on && current->box.contains (v))
            {
              a.box = current->box;
            }
          else
            {
              const float size = std::max (v.latmax - v.latmin, v.alllon ? 0.0f : v.width);
              a.box = v.widen (std::max (1.0f, 0.5f * size));
            }
        }
    }

  return a;
}

void Scene::updateLinesResolution ()
{
  updateLinesAuto (d.coast);
  updateLinesAuto (d.border);
  updateLinesAuto (d.rivers);
  updateLinesAuto (d.departements);
  for (auto & l : d.lines)
    updateLinesAuto (l);
}

void Scene::collectLines (bool wait)
{
  for (Lines * l : getLineLayers ())
    l->collect (wait);
}

bool Scene::hasLinesDone () const
{
  for (const Lines * l : const_cast<Scene *> (this)->getLineLayers ())
    if (l->hasReadDone ())
      return true;
  return false;
}

void Scene::setLegendOptions (int j, const OptionsColorbar & o)
{
  d.opts.legend[j] = o;
  glGrib::clear (d.legend[j]);
  if (o.on)
    {
      d.legend[j].setup (o);
      updateColorbar ();
    }
}

void Scene::setColorBarOptions (const OptionsColorbar & o)
{
  d.opts.colorbar = o;
  glGrib::clear (d.strmess);
  glGrib::clear (d.colorbar);

  if (d.opts.colorbar.on)
    {
      FontPtr font = getGlGribFontPtr (d.opts.colorbar.font);
      d.strmess.setup (font, std::string (30, ' '), 1.0f, 1.0f, 
                       d.opts.colorbar.font.bitmap.scale, StringTypes::NE);
      d.strmess.setForegroundColor (d.opts.colorbar.font.color.foreground);
      d.strmess.setSide (Object2D::RIGHT);
      d.colorbar.setup (d.opts.colorbar);
      updateColorbar ();
    }
}

void Scene::setTextOptions (const OptionsText & o)
{
  d.opts.scene.text = o;
  glGrib::clear (d.str);
  if (d.opts.scene.text.on)
    {
      FontPtr font = getGlGribFontPtr (d.opts.scene.text.font);
      for (size_t i = 0; i < d.opts.scene.text.s.size (); i++)
        {
          String2D<0,1> str;
          d.str.push_back (str);

          if ((i >= d.opts.scene.text.x.size ()) || (i >= d.opts.scene.text.y.size ()))
            {
              std::cout << "Option scene.text : " << d.opts.scene.text.s.size () << " strings, but " 
                        << d.opts.scene.text.x.size () << " x and " << d.opts.scene.text.y.size () 
                        << " y values; string `" << d.opts.scene.text.s[i] << "' and the next ones not drawn" << std::endl;
              break;
            }

          StringTypes::align_t a = i < d.opts.scene.text.a.size () ? 
            StringTypes::str2align (d.opts.scene.text.a[i]) : StringTypes::C;

          d.str[i].setup (font, d.opts.scene.text.s[i], d.opts.scene.text.x[i], 
                          d.opts.scene.text.y[i], d.opts.scene.text.font.bitmap.scale, a);
          d.str[i].setForegroundColor (d.opts.scene.text.font.color.foreground);
          d.str[i].setBackgroundColor (d.opts.scene.text.font.color.background);
          d.str[i].setHalo (d.opts.scene.text.font.halo.width);
          d.str[i].setSide (d.opts.scene.text.side == "LEFT" ? Object2D::LEFT : Object2D::RIGHT);
        }
    }
}

void Scene::setGridColorOptions (const OptionColor & color)
{
  d.grid.setColorOptions (color);
}

void Scene::setGridScaleOptions (float scale)
{
  d.grid.setScaleOptions (scale);
}

void Scene::setFieldPaletteOptions (int j, const OptionsPalette & opts)
{
  Field * fld = fieldlist[j];
  if (fld == nullptr)
    return;
  // Keep the palette : the field is created again when the slot of an interpolation changes
  d.opts.field[j].palette = opts;
  fld->setPaletteOptions (opts);
}

void Scene::addFieldSeen (int j, const std::set<std::string> & seen)
{
  if ((j < 0) || (j >= static_cast<int> (fieldlist.size ())) || (fieldlist[j] == nullptr))
    return;
  fieldlist[j]->addSeen (seen);
}

void Scene::setDateOptions (const OptionsDate & o)
{
  strdate = "";
  d.opts.scene.date = o;
  glGrib::clear (d.strdate);
  if (d.opts.scene.date.on)
    {
      FontPtr font = getGlGribFontPtr (d.opts.scene.date.font);
      d.strdate.setup (font, std::string (std::max (static_cast<size_t> (20), formatDate (OptionDate (2000, 12, 31, 23, 59, 59), d.opts.scene.date.format).size ()), ' '),
                       d.opts.scene.date.x, d.opts.scene.date.y,
                       d.opts.scene.date.font.bitmap.scale, StringTypes::str2align (d.opts.scene.date.a));
      d.strdate.setSide (d.opts.scene.date.side == "LEFT" ? Object2D::LEFT : Object2D::RIGHT);
      d.strdate.setForegroundColor (d.opts.scene.date.font.color.foreground);
      d.strdate.setBackgroundColor (d.opts.scene.date.font.color.background);
      d.strdate.setHalo (d.opts.scene.date.font.halo.width);
    }
}

void Scene::setTitleOptions (const OptionsTitle & o)
{
  strtitle = "";
  d.opts.scene.title = o;
  glGrib::clear (d.strtitle);
}

void Scene::setLightOptions (const OptionsLight & o)
{
  d.opts.scene.light = o;
}

void Scene::setSceneOptions (const OptionsScene & o)
{
  // A new travelling starts at the current frame
  auto samePos = [] (const OptionsPosition & p, const OptionsPosition & q)
  {
    return (p.lon == q.lon) && (p.lat == q.lat) && (p.fov == q.fov);
  };
  const OptionsTravelling & t = d.opts.scene.travelling;
  if ((o.travelling.on != t.on) || (o.travelling.frames != t.frames) 
   || (o.travelling.ease.on != t.ease.on)
   || (! samePos (o.travelling.pos1, t.pos1)) || (! samePos (o.travelling.pos2, t.pos2)))
    d.travelling_reset = true;

  d.opts.scene.light.rotate = o.light.rotate;
  d.opts.scene.rotate_earth = o.rotate_earth;
  d.opts.scene.fps          = o.fps;
  d.opts.scene.background   = o.background;
  d.opts.scene.lon_at_hour  = o.lon_at_hour;
  d.opts.scene.travelling   = o.travelling;

  if (o.select.field_rank != d.opts.scene.select.field_rank)
    d.currentFieldRank = o.select.field_rank;
  d.opts.scene.select = o.select;

  const bool center = o.center.on && ((! d.opts.scene.center.on) 
                   || (o.center.gridpoint != d.opts.scene.center.gridpoint));
  d.opts.scene.center = o.center;
  if (center)
    centerOnCurrentField ();
}

}

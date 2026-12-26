#include "glGrib/Scene.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Clear.h"
#include "glGrib/FieldVector.h"

#include <algorithm>
#include <sys/time.h>
#include <typeinfo>
#include <cxxabi.h>
#include <cstdlib>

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
  if (obj == nullptr)
    return;
  if (! obj->isReady ())
    return;
  if (! obj->visible ())
    return;
  // Plane projections : objects are clipped by the projection, and cylindrical 
  // projections need several passes to draw objects across the date line
  d.view.enableClipping ();
  for (int pass = 0; pass < d.view.getNumberOfPasses (); pass++)
    {
      if (! d.view.isPassNeeded (pass))
        continue;
      d.view.setPass (pass);
      obj->render (d.view, d.opts.scene.light);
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
  glClear (GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  // Debugging aid : a triangle drawn with the TEST shaders
  if (d.opts.scene.test.on && d.test.isReady ())
    d.test.render (d.view, d.opts.scene.light);

  std::vector<const Object3D*> obj_list;

  obj_list.push_back (&d.landscape);

  for (auto f : fieldlist)
    if (f != nullptr)
      obj_list.push_back (f);

  for (auto f : geopointslist)
    if (f != nullptr)
      obj_list.push_back (f);

  obj_list.push_back (&d.coast);
  obj_list.push_back (&d.border);
  obj_list.push_back (&d.rivers);
  obj_list.push_back (&d.departements);
  obj_list.push_back (&d.grid);
  obj_list.push_back (&d.cities);
  obj_list.push_back (&d.land);


  // Sort 3D objects : render farther first; objects of equal scale keep the
  // order of the list (fields after the landscape, in the order given), and the
  // last one drawn wins (GL_LEQUAL)
  std::stable_sort (obj_list.begin (), obj_list.end (), 
             [] (const Object3D * a, 
                 const Object3D * b) 
             { return a->getScale () < b->getScale (); });


  for (auto obj : obj_list)
    render (obj);

  render (&d.image);

  if (getFieldColorbar ())
    render (&d.colorbar);
  else if (getGeoPointsColorbar ()) 
    render (&d.colorbar);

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

const OptionDate * Scene::getDate ()
{
  for (auto fld : fieldlist)
    if (fld)
      if (fld->isReady ())
        {
          const std::vector<FieldMetadata> & meta = fld->getMeta ();
	  if (meta.size () >= 1)
            return &meta[0].term;
        }
  return nullptr;
}


void Scene::updateLight ()
{
  if (d.opts.scene.light.rotate.on)
    d.opts.scene.light.lon -= d.opts.scene.light.rotate.rate;

  const OptionDate * date = nullptr;

  if (d.opts.scene.light.date_from_grib.on)
    date = getDate ();
  else if (d.opts.scene.light.date.year != 0)
    date = &d.opts.scene.light.date;

  if (date != nullptr)
    {
      const int nday[12] = {31, 28, 31, 30, 31, 30, 
                            31, 31, 30, 31, 30, 31};
      const float dtrop = 23.0f + 26.0f / 60.0f;  // Tropics
      const float eday  = 31 + 28 + 20;           // 20th of March, equinox
      float cday = date->day-1;
      float time = (date->hour * 60.0f + date->minute) * 60.0f + date->second;
      for (int m = 0; m < date->month-1; m++)
        cday += nday[m];
      d.opts.scene.light.lat = dtrop * std::sin (twopi * (cday - eday) / 365.0f);
      d.opts.scene.light.lon = 360.0f * ((12.0f * 3600.0f - time) / (24.0f * 3600.0f));
    }
}

namespace
{

float ffmod (float x, float y)
{
  while (x < 0)
    x += y;
  while (x > y)
    x -= y;
  return x;
}

}

void Scene::updateView ()
{
  OptionsView o = d.view.getOptions ();
  const float lon0 = o.lon, lat0 = o.lat, fov0 = o.fov;

  if (d.opts.scene.rotate_earth.on)
    o.lon += d.opts.scene.rotate_earth.rate;
  if (d.opts.scene.travelling.on)
    {
      float frames = d.opts.scene.travelling.frames;
      float a = static_cast<float> (d.nupdate) / frames;
      if (a <= 1)
        {
          float lon1 = d.opts.scene.travelling.pos1.lon;
          float lon2 = d.opts.scene.travelling.pos2.lon;
          float dlon21 = ffmod (lon2 - lon1, 360);
          float dlon12 = ffmod (lon1 - lon2, 360);

	  // Choose shortest path
	  float dlon = dlon21 > dlon12 ? -dlon12 : dlon21;

          float lat1 = d.opts.scene.travelling.pos1.lat;
          float lat2 = d.opts.scene.travelling.pos2.lat;
          float dlat = lat2 - lat1;

          float fov1 = d.opts.scene.travelling.pos1.fov;
          float fov2 = d.opts.scene.travelling.pos2.fov;
          float dfov = fov2 - fov1;

          o.lon = lon1 + dlon * a;
          o.lat = lat1 + dlat * a;
          o.fov = fov1 + dfov * a;

	  reSize ();
        }
    }
  else if ((d.opts.scene.lon_at_hour >= 0.0f) && 
           (d.opts.scene.lon_at_hour <= 24.0f))
    {
      const OptionDate * date = getDate ();
      if (date != nullptr)
        {
          float hh = d.opts.scene.lon_at_hour - (date->hour + date->minute / 60.0f);
	  if (hh > 24.0f) 
            hh -= 24.0f;
	  else if (hh < 0.0f)
            hh += 24.0f;
	  float lon = 360.0f * (hh / 24.0f);
	  if (lon < 0.0f)
            lon += 360.0f;
	  else if (lon > 360.0f)
            lon -= 360.0f;
          o.lon = lon;
        }
    }

  d.view.setOptions (o);

  if ((float (o.lon) != lon0) || (float (o.lat) != lat0) || (float (o.fov) != fov0))
    setViewChanged ();

  d.ticks.reSize (d.view);
  d.mapscale.reSize (d.view);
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

      float slot = static_cast<float> (d.nupdate) / static_cast<float> (d.opts.scene.interpolation.frames);
      if (slot > slotmax)
        slot = slotmax;

      for (size_t j = 0; j < fieldlist.size (); j++)
        {
          // Each field stops at its own last slot
          float slotj = slot;
          if (fieldlist[j] != nullptr)
            slotj = std::max (0.0f, std::min (slotj, static_cast<float> (fieldlist[j]->getSlotMax () - 1)));
          d.opts.field[j].slot = slotj;
          setFieldOptions (j, d.opts.field[j]);
	}
    }
}


void Scene::updateDate ()
{
  if (d.opts.scene.date.on)
    {
      const OptionDate * date = nullptr;

      Field * fld = getCurrentField ();
      if (fld != nullptr)
        {
          const std::vector<FieldMetadata> & meta = fld->getMeta ();
          if (meta.size () >= 1)
            date = &meta[0].term;
	}
      else
        {
          date = getDate ();
	}

      if (date != nullptr)
        {
          if (strdate != date->asString ())
            {
              strdate = date->asString ();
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
          glGrib::clear (d.strtitle);
          FontPtr font = getGlGribFontPtr (d.opts.scene.title.font);
          d.strtitle.setup (font, title, d.opts.scene.title.x, 
                              d.opts.scene.title.y, d.opts.scene.title.font.bitmap.scale, 
                              StringTypes::str2align (d.opts.scene.title.a));
          d.strtitle.setForegroundColor (d.opts.scene.title.font.color.foreground);
          d.strtitle.setBackgroundColor (d.opts.scene.title.font.color.background);
          d.strtitle.setHalo (d.opts.scene.title.font.halo.width);
        }
    }
}

void Scene::updateColorbar ()
{
  const Field * fld = getFieldColorbar ();
  const GeoPoints * points = getGeoPointsColorbar ();
  if (fld)
    d.colorbar.update (fld->getPalette ());
  else if (points)
    d.colorbar.update (points->getPalette ());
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
                         arrow.head_size, arrow.head_min);
      return;
    }
  d.arrowkey.update (d.view, 0.0f, 0.0f, 0.0f, 0.0f);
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

void Scene::update ()
{

  updateColorbar ();
  updateView ();
  updateLight ();
  updateInterpolation ();
  updateDate ();
  updateTitle ();
  updateGeoPoints ();
  updateFields ();
  updateArrowKey ();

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
  setTicksOptions (d.opts.ticks);
  setLandOptions (d.opts.land);
  setCoastOptions (d.opts.coast);
  setBorderOptions (d.opts.border);
  setRiversOptions (d.opts.rivers);
  setDepartementsOptions (d.opts.departements);

  for (auto f : d.opts.field)
    fieldlist.push_back ((Field *)nullptr);

  for (size_t i = 0; i < d.opts.field.size (); i++)
    setFieldOptions (i, d.opts.field[i]);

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
  setColorBarOptions (d.opts.colorbar);

  d.currentFieldRank = d.opts.scene.select.field_rank;


  if (d.opts.scene.center.on)
    centerOnCurrentField ();

  reSize ();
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
  d.grid.reSize (d.view);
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
  o.ticks          = d.ticks.getOptions ();
  o.coast          = d.coast.getOptions ();
  o.border         = d.border.getOptions ();
  o.rivers         = d.rivers.getOptions ();
  o.departements   = d.departements.getOptions ();
  o.cities         = d.cities.getOptions ();
  o.mapscale       = d.mapscale.getOptions ();
  o.arrowkey       = d.arrowkey.getOptions ();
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

  if (s.rotate_earth.on || s.light.rotate.on || s.travelling.on || s.interpolation.on)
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
}

void Scene::setLandscapeOptions (const OptionsLandscape & o)
{
  glGrib::clear (d.landscape);
  d.landscape.setup (&ld, o);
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

  fieldlist[j] = Field::create (o, &ld);

  if (d.opts.scene.center.on)
    centerOnCurrentField ();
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
      d.strdate.setup (font, std::string (20, ' '), 1.0f, 0.0f, 
                       d.opts.scene.date.font.bitmap.scale, StringTypes::SE);
      d.strdate.setSide (Object2D::RIGHT);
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
  if (d.opts.scene.title.on)
    {
    }
}

void Scene::setLightOptions (const OptionsLight & o)
{
  d.opts.scene.light = o;
}

void Scene::setSceneOptions (const OptionsScene & o)
{
  d.opts.scene.rotate_earth = o.rotate_earth;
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

#include "glGrib/Scene.h"
#include "glGrib/Trigonometry.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Clear.h"
#include "glGrib/FieldVector.h"

#include <sys/time.h>
#include <cmath>
#include <algorithm>

namespace glGrib
{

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
}

void Scene::render (const Object2D * obj) const
{
  if (obj == nullptr)
    return;
  if (! obj->isReady ())
    return;
  obj->render (obj->getSide () == Object2D::LEFT ? d.MVP_L : d.MVP_R);
}

void Scene::render () const
{
  glClear (GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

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


  // Sort 3D objects : render farther first
  std::sort (obj_list.begin (), obj_list.end (), 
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
          d.opts.field[j].slot = slot;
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
        title = fname;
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
  updateLinesResolution ();

  d.nupdate++;

}

void Scene::setup (const Options & o)
{
  d.opts = o;

  d.test.setup ();

  setViewport (d.opts.render.width, d.opts.render.height);
  setViewOptions (d.opts.view);
  setLightOptions (d.opts.scene.light);

  setObjectOptions (d.image, d.opts.scene.image);

  if (d.opts.scene.interpolation.on)
    {
      int size = 0;
      for (auto f : d.opts.field)
        {
          bool defined = f.path.size () != 0;
	  if (! defined)
            continue;
          size += 4;
	}
      ld.setSize (size);
    }
  else
    {
      int size = 0;
      for (auto f : d.opts.field)
        if (f.path.size () != 0)
          size++;
      ld.setSize (size);
    }

  setLandscapeOptions (d.opts.landscape);
  setGridOptions (d.opts.grid);
  setTicksOptions (d.opts.ticks);
  setLandOptions (d.opts.land);

  for (auto f : d.opts.field)
    fieldlist.push_back ((Field *)nullptr);

  for (size_t i = 0; i < d.opts.field.size (); i++)
    setFieldOptions (i, d.opts.field[i]);

  // After the fields : the lines may be restricted to their domain
  setCoastOptions (d.opts.coast);
  setBorderOptions (d.opts.border);
  setRiversOptions (d.opts.rivers);
  setDepartementsOptions (d.opts.departements);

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

  d.setupdone = true;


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

void Scene::setViewOptions (const OptionsView & o)
{
  d.view.setup (o);
  reSize ();
  // A view set from the shell may need another resolution at once (no frame without a window)
  updateLinesResolution ();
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

// Read again the line layers fitted to the fields if the box of the fields has changed
void Scene::updateLinesDomain ()
{
  bool fit = d.coast.fitsFieldBox () || d.border.fitsFieldBox ()
          || d.rivers.fitsFieldBox () || d.departements.fitsFieldBox ();
  if (! fit)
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
}

namespace
{

// --*.lines.resolution auto : the resolution is the coarsest one (c l i h f) whose threshold
// is not above the size of a pixel at the centre of the view (km); the threshold of each
// resolution is the tolerance of the GSHHG simplification (25, 5, 1, 0.2 km for c l i h) : 
// the lines are within a pixel of the full resolution. The resolution read changes only when 
// the size of a pixel is lines_hyst times past a threshold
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
  int k = linesLevel (kmpp);

  // Hysteresis : keep the current resolution while it is between the coarsest and the 
  // finest that a pixel lines_hyst times larger or smaller would choose
  if ((current != nullptr) && (current->resolution.length () == 1))
    {
      const int lo = linesLevel (kmpp * lines_hyst), hi = linesLevel (kmpp / lines_hyst);
      const int c = std::string (lines_res).find (current->resolution[0]);
      k = std::min (std::max (c, lo), hi);
    }

  a.resolution = std::string (1, lines_res[k]);
  a.kmpp = kmpp;

  // Resolutions h and f : the box of the view, widened by half its size (at least 1 degree), 
  // unless bounds are given or the lines fit a field; kept while the view stays inside
  const bool fitted = o.fit.on && getFieldBox ().on;
  if ((k >= 3) && (! LonLatSelection (o).isOn ()) && (! fitted))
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

          if (i >= d.opts.scene.text.x.size ())
            break;
          if (i >= d.opts.scene.text.y.size ())
            break;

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

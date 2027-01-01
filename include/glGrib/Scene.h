#pragma once

#include <vector>
#include <set>
#include <iostream>
#include <stdexcept>
#include <type_traits>

#include "glGrib/Font.h"
#include "glGrib/Image.h"
#include "glGrib/String.h"
#include "glGrib/View.h"
#include "glGrib/Object.h"
#include "glGrib/Program.h"
#include "glGrib/Landscape.h"
#include "glGrib/Grid.h"
#include "glGrib/Outline.h"
#include "glGrib/Ticks.h"
#include "glGrib/Field.h"
#include "glGrib/Coast.h"
#include "glGrib/Border.h"
#include "glGrib/Rivers.h"
#include "glGrib/UserLines.h"
#include <array>
#include "glGrib/Departements.h"
#include "glGrib/Colorbar.h"
#include "glGrib/Mapscale.h"
#include "glGrib/ArrowKey.h"
#include "glGrib/Section.h"
#include "glGrib/Cities.h"
#include "glGrib/GeoPoints.h"
#include "glGrib/Test.h"
#include "glGrib/Land.h"
#include "glGrib/Loader.h"
#include "glGrib/Clear.h"

#include <set>
#include <iostream>
#include <stdexcept>

namespace glGrib
{

class Scene
{
public:


  Scene () {}
  Scene & operator= (const Scene & other);
  virtual ~Scene ();
  void setup (const Options &);
  void render () const;
  void render (const Object3D *) const;
  void render (const Object3D *, const OptionsLight &) const;
  void render (const Object2D *) const;
 
  void clear ();

  int getCurrentFieldRank () const
  {
    return d.currentFieldRank;
  }

  int getCurrentGeoPointsRank () const
  {
    return d.currentGeoPointsRank;
  }

  Field * getCurrentField () const
  { 
    const int k = d.currentFieldRank;
    return (0 <= k) && (k < static_cast<int> (fieldlist.size ())) ? fieldlist[k] : nullptr;
  }

  GeoPoints * getCurrentGeoPoints () const
  {
    const int k = d.currentGeoPointsRank;
    return (0 <= k) && (k < static_cast<int> (geopointslist.size ())) ? geopointslist[k] : nullptr;
  }

  void getLightPos (float * lon, float * lat) const
  {
    *lon = d.opts.scene.light.lon;
    *lat = d.opts.scene.light.lat;
  }

  void setLightPos (float lon, float lat) 
  { 
    d.opts.scene.light.lon = lon;
    d.opts.scene.light.lat = lat;
  }

  void setLight ()
  {
    d.opts.scene.light.on = true;
  }

  void unsetLight () { d.opts.scene.light.on = false; }
  bool hasLight () const { return d.opts.scene.light.on; }
  void update (bool = false);
  int getTimelineFrames () const;
  void updateColorbar ();
  void updateArrowKey ();
  void updateSection ();
  void updateLight ();
  void updateInterpolation ();
  void updateView ();
  void updateDate ();
  void updateTitle ();
  void updateGeoPoints ();
  void updateFields ();

  void setCurrentFieldRank (int r) 
  { 
    d.currentFieldRank = r; 
    d.currentGeoPointsRank = -1;
  }
  void setCurrentGeoPointsRank (int r) 
  { 
    d.currentGeoPointsRank = r; 
    d.currentFieldRank = -1;
  }

  // Field or observations of a colour bar : those of its options, or the selected ones ; false if
  // there is nothing to show
  bool getColorbarSource (const OptionsColorbar &, Colorbar::source_t *) const;

  void setViewport (int, int);

  void setMessage (const std::string & mess) { if (d.strmess.isReady ()) d.strmess.update (mess); }
  void reSize ();
  const OptionDate * getDate ();

  template <typename T, typename O>
  void setObjectOptions (T & object, const O & o)
  {
    glGrib::clear (object);
    object.setup (o);
    object.reSize (d.view);
  }

  // Line layers, cities and land : a read error (missing file, bad selector) is reported,
  // the layer is switched off with the options given, and glgrib goes on
  template <typename T, typename O>
  void setLayerOptions (T & object, const O & o)
  {
    try
      {
        setObjectOptions (object, o);
      }
    catch (const std::runtime_error & e)
      {
        std::cerr << "Error: " << e.what () << std::endl;
        O off = o;
        off.on = false;
        setObjectOptions (object, off);
      }
  }

  // Line layers : with --*.lines.fit.on, the lines are read in the box of the fields
  // (set after glGrib::clear, before setup); a read error as in setLayerOptions
  // With --*.lines.resolution auto, the resolution and the box of the view are chosen from
  // the view (chooseLinesAuto), or given (a, from updateLinesResolution)
  template <typename T, typename O>
  void setLinesOptions (T & object, const O & o, const LinesAuto * a = nullptr)
  {
    LonLatBox box;
    if (o.on && o.lines.fit.on && (! LonLatSelection (o.lines).isOn ()))
      box = getFieldBox ();
    LinesAuto state;
    if (o.on && (o.lines.resolution == "auto"))
      state = a ? *a : chooseLinesAuto (o.lines, nullptr);
    try
      {
        glGrib::clear (object);
        object.setFieldBox (box);
        object.setAuto (state);
        object.setup (o);
        object.reSize (d.view);
      }
    catch (const std::runtime_error & e)
      {
        std::cerr << "Error: " << e.what () << std::endl;
        O off = o;
        off.on = false;
        setObjectOptions (object, off);
      }
  }

  void hideAllFields ()
  {
    for (auto f : fieldlist)
      if (f != nullptr)
        f->hide ();
  }
  
  void showAllFields ()
  {
    for (auto f : fieldlist)
      if (f != nullptr)
        f->show ();
  }

  const View & getView () const
  {
    return d.view;
  }

  View & getView () 
  {
    return d.view;
  }

  void setViewOptions (const OptionsView &);
  void setLandscapeOptions (const OptionsLandscape &);
  void setLandscapeWireFrameOption (bool wireframe)
  {
    d.landscape.setWireFrameOption (wireframe);
  }
  void setLandscapeFlatOption (bool flat)
  {
    d.landscape.setFlatOption (flat);
  }
  void setLandscapePositionOptions (const glGrib::OptionsLandscapePosition &o)
  {
    d.landscape.setPositionOptions (o);
  }
  void setGridOptions (const OptionsGrid & o)
  {
    setObjectOptions (d.grid, o);
  }
  void setOutlineOptions (const OptionsOutline & o)
  {
    setObjectOptions (d.outline, o);
  }
  void setTicksOptions (const OptionsTicks & o)
  {
    setObjectOptions (d.ticks, o);
  }
  void setLandOptions (const OptionsLand & o)
  {
    setLayerOptions (d.land, o);
  }
  void setCoastOptions (const OptionsCoast & o)
  {
    setLinesOptions (d.coast, o);
  }
  void setBorderOptions (const OptionsBorder & o)
  {
    setLinesOptions (d.border, o);
  }
  void setRiversOptions (const OptionsRivers & o)
  {
    setLinesOptions (d.rivers, o);
  }
  void setDepartementsOptions (const OptionsDepartements & o)
  {
    setLinesOptions (d.departements, o);
  }
  void setUserLinesOptions (int j, const OptionsUserLines & o)
  {
    setLinesOptions (d.lines[j], o);
  }
  void setMapScaleOptions (const OptionsMapscale & o)
  {
    setObjectOptions (d.mapscale, o);
  }
  void setArrowKeyOptions (const OptionsArrowKey & o)
  {
    setObjectOptions (d.arrowkey, o);
    updateArrowKey ();
  }
  void setSectionOptions (const OptionsSection & o)
  {
    setObjectOptions (d.section, o);
  }
  void setImageOptions (const OptionsImage & o)
  {
    setObjectOptions (d.image, o);
  }
  void setCitiesOptions (const OptionsCities & o)
  {
    setLayerOptions (d.cities, o);
  }
  void setGeoPointsOptions (int, const OptionsGeoPoints &);

  void setFieldOptions (int, const OptionsField &);
  void setFieldPaletteOptions (int, const OptionsPalette &);
  // Options given to a field after its creation (shell) : they win over the user preferences
  void addFieldSeen (int, const std::set<std::string> &);
  void setGridColorOptions (const OptionColor &);
  void setGridScaleOptions (float);
  void setColorBarOptions (const OptionsColorbar &);
  void setLegendOptions (int, const OptionsColorbar &);
  void setTextOptions (const OptionsText &);
  void setDateOptions (const OptionsDate &);
  void setLightOptions (const OptionsLight &);
  void setSceneOptions (const OptionsScene &);
  void setTitleOptions (const OptionsTitle &);

  const Options getOptions () const;

  const OptionsScene & getSceneOptions () const 
  { 
    return d.opts.scene; 
  }
  const OptionsView & getViewOptions () const
  {
    return d.view.getOptions ();
  }
  const OptionsLandscape & getLandscapeOptions () const
  {
    return d.landscape.getOptions ();
  }
  const OptionsGrid & getGridOptions () const
  {
    return d.grid.getOptions ();
  }
  const OptionsOutline & getOutlineOptions () const
  {
    return d.outline.getOptions ();
  }
  const OptionsTicks & getTicksOptions () const
  {
    return d.ticks.getOptions ();
  }
  const OptionsLand & getLandOptions () const
  {
    return d.land.getOptions ();
  }
  const OptionsCoast & getCoastOptions () const
  {
    return d.coast.getOptions ();
  }
  const OptionsBorder & getBorderOptions () const
  {
    return d.border.getOptions ();
  }
  const OptionsRivers & getRiversOptions () const
  {
    return d.rivers.getOptions ();
  }
  const OptionsDepartements & getDepartementsOptions () const
  {
    return d.departements.getOptions ();
  }
  const OptionsMapscale & getMapScaleOptions () const
  {
    return d.mapscale.getOptions ();
  }
  const OptionsArrowKey & getArrowKeyOptions () const
  {
    return d.arrowkey.getOptions ();
  }
  const OptionsSection & getSectionOptions () const
  {
    return d.section.getOptions ();
  }
  const OptionsImage & getImageOptions () const
  {
    return d.image.getOptions ();
  }
  const OptionsCities & getCitiesOptions () const
  {
    return d.cities.getOptions ();
  }


  std::string getCurrentFieldName () const;

  void centerOnCurrentField ();
  void setInterpolationRange (OptionsField *);
  void warnAnimations () const;

  // Changes of the view (keys, mouse, shell, earth rotation, travelling) : the window sets
  // copy the view of a window to the others when it changes (diff mode, master window)
  unsigned long getViewVersion () const
  {
    return viewVersion;
  }

  // Something moves at each frame (earth or light rotation, travelling, interpolation, 
  // particles, stream motion, progressive mask, geopoints in time) : render on demand (WP17)
  // draws continuously
  bool isAnimated () const;
  // Lines read in the background : upload those that have arrived (wait : wait for them all)
  void collectLines (bool wait = false);
  // A line layer has new lines to upload : a frame is needed
  bool hasLinesDone () const;

private:
  static unsigned long & viewVersionCount () { static unsigned long count = 0; return count; }
  void setViewChanged () { viewVersion = ++viewVersionCount (); }
  unsigned long viewVersion = 0;
  const LonLatBox & getFieldBox ();
  void updateLinesDomain ();
  // All the line layers
  std::vector<Lines *> getLineLayers ();
  // --*.lines.resolution auto : resolution and box of the view for the current view;
  // current : the state of the layer (hysteresis, box kept while the view stays inside)
  LinesAuto chooseLinesAuto (const OptionsLines &, const LinesAuto * current);
  // Box of the lat/lon seen (not on if a point of the edge of the screen is off the Earth)
  LonLatBox getViewBox () const;
  // Read again the line layers in auto whose state changes with the view
  void updateLinesResolution ();
  template <typename T>
  void updateLinesAuto (T & object)
  {
    if ((! object.getOptions ().on) || (! object.isAuto ()))
      return;
    LinesAuto a = chooseLinesAuto (object.getOptions ().lines, &object.getAuto ());
    if ((a == object.getAuto ()) && (! object.isStale ()))
      return;
    // In a window, once the layer has lines : read in the background (NP14 E), the current
    // lines are drawn until the new ones arrive (collectLines)
    if (d.linesasync && object.isReady ())
      {
        typename std::decay<decltype (object.getOptions ())>::type o = object.getOptions ();
        object.setAuto (a);
        object.setAsync (true);
        try
          {
            object.setup (o);
          }
        catch (const std::runtime_error & e)
          {
            std::cerr << "Error: " << e.what () << std::endl;
            object.dropState ();
          }
        object.setAsync (false);
        return;
      }
    // A copy of the options : the setter clears the object first
    typename std::decay<decltype (object.getOptions ())>::type o = object.getOptions ();
    setLinesOptions (object, o, &a);
  }
  std::vector<Field*> fieldlist;
  std::vector<GeoPoints*> geopointslist;

  class _data
  {
    public:
      Options opts;
      View view;
      Landscape landscape;
      Coast coast;
      Border border;
      Rivers rivers;
      Grid grid;
      Outline outline;
      Ticks ticks;
      Departements departements;
      std::array<UserLines,10> lines;
      Cities cities;
      Test test;
      Land land;
    private:
      Image image;
      Colorbar colorbar;
      std::array<Colorbar,10> legend;
      Mapscale mapscale;
      ArrowKey arrowkey;
      Section section;
      String2D<0,1> strmess;
      String2D<0,1> strdate;
      String2D<0,1> strtitle;
      std::vector<String2D<0,1>> str;
      int nupdate = 0;
      double tstep = 0.0;          // Time of the animations, in frames
      double dstep = 0.0;          // Time since the previous update, in frames
      double tclock = 0.0;         // Clock at the previous update (seconds)
      double travelling_start = 0.0;  // Time at which the travelling started
      bool travelling_reset = true;   // Travelling set : starts at the next update
      float travelling_fov = 0.0f;  // Field of view at the start of the travelling
      // Box of the fields, for the line layers; computed when needed
      LonLatBox fieldbox;
      bool fieldboxdone = false;
      bool setupdone = false;
      bool linesasync = false;    // Line layers read in the background (window, after the first frame)
      int currentFieldRank = 0;
      int currentGeoPointsRank = 0;
      glm::mat4 MVP_R, MVP_L;
      friend class Scene;
  };
  std::string strdate = "";
  std::string strtitle = "";

  _data d;

  Loader ld;

};


}

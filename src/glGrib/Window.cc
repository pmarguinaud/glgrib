#include <cmath>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#include "glGrib/Window.h"
#include "glGrib/Png.h"
#include "glGrib/FieldScalar.h"
#include "glGrib/FieldVector.h"
#include "glGrib/Buffer.h"
#include "glGrib/OpenGL.h"

#include <iostream>
#include <stdexcept>
#include <mutex>
#include <thread>
#include <vector>
#include <functional>
#include <cctype>

#define GLFW_EXPOSE_NATIVE_X11
#include <GLFW/glfw3native.h>

namespace glGrib
{

namespace
{

double currentTime ()
{
  struct timeval tv;
  struct timezone tz;
  gettimeofday (&tv, &tz);
  return static_cast<double> (tv.tv_sec) + static_cast<double> (tv.tv_usec) / 1e6;
}

// The shell whose lock the callbacks take while Window::waitEvents waits : the main thread 
// does not hold it then, so that the shell thread can run its commands (WP17)
Shell * waitShell = nullptr;

class EventGuard
{
public:
  EventGuard () : shell (waitShell)
  {
    if (shell != nullptr)
      shell->lock ();
  }
  ~EventGuard ()
  {
    if (shell != nullptr)
      shell->unlock ();
  }
private:
  Shell * shell;
};



void cursorPositionCallback (GLFWwindow * window, double xpos, double ypos)
{
  Window * gwindow = (Window *)glfwGetWindowUserPointer (window);
  EventGuard eg;
  // No context is current during glfwPollEvents : take the one of this window
  auto cg = gwindow->getContext ();
  gwindow->setDirty ();
  gwindow->displayCursorPosition (xpos, ypos);
}


void mouseButtonCallback (GLFWwindow * window, int button, int action, int mods)
{
  Window * gwindow = (Window *)glfwGetWindowUserPointer (window);
  EventGuard eg;
  // No context is current during glfwPollEvents : take the one of this window
  auto cg = gwindow->getContext ();
  gwindow->setDirty ();
  gwindow->onclick (button, action, mods);
}


void scrollCallback (GLFWwindow * window, double xoffset, double yoffset)
{
  Window * gwindow = (Window *)glfwGetWindowUserPointer (window);
  EventGuard eg;
  // No context is current during glfwPollEvents : take the one of this window
  auto cg = gwindow->getContext ();
  gwindow->setDirty ();
  gwindow->scroll (xoffset, yoffset);
}


void reSizeCallback (GLFWwindow * window, int width, int height)
{
  Window * gwindow = (Window *)glfwGetWindowUserPointer (window);
  EventGuard eg;
  // No context is current during glfwPollEvents : take the one of this window
  auto cg = gwindow->getContext ();
  gwindow->setDirty ();
  gwindow->reSize (width, height);
}


// The window must be drawn again (exposed, restored...)
void refreshCallback (GLFWwindow * window)
{
  Window * gwindow = (Window *)glfwGetWindowUserPointer (window);
  EventGuard eg;
  gwindow->setDirty ();
}


void keyCallback (GLFWwindow * window, int key, int scancode, int action, int mods)
{
  Window * gwindow = (Window *)glfwGetWindowUserPointer (window);
  EventGuard eg;
  // No context is current during glfwPollEvents : take the one of this window
  auto cg = gwindow->getContext ();
  gwindow->setDirty ();
  gwindow->onkey (key, scancode, action, mods);
}

class GLFWContext : public Window::Context
{
public:
  virtual void lock () override
  {   
    mutex.lock ();
    // Guards may be nested : the context current before this guard is restored when it ends
    previous.push_back (glfwGetCurrentContext ());
  }   
  virtual void unlock () override
  {   
    GLFWwindow * window = previous.back ();
    previous.pop_back ();
    glfwMakeContextCurrent (window); 
    mutex.unlock ();
  }   
private:
  std::recursive_mutex mutex;
  std::vector<GLFWwindow *> previous;
};

GLFWContext glfwcontext;

GLFWwindow * rootWindow = nullptr;

GLFWContext * getGFLWContext ()
{
  return &glfwcontext;
}

}

Window::ContextGuard Window::getContext () 
{ 
  Window::Context * ctx = getGFLWContext ();
  Window::ContextGuard cg (ctx);
  glfwMakeContextCurrent (window); 
  return cg;
}

void Window::getScreenSize (int * width, int * height)
{
  int _width, _height;
  if (width == nullptr)
    width = &_width;
  if (height == nullptr)
    height = &_height;
  GLFWmonitor * monitor = glfwGetPrimaryMonitor ();
  const GLFWvidmode * vmode = glfwGetVideoMode (monitor);
  *width = vmode->width;
  *height = vmode->height;
}

void Window::setFullScreen ()
{
  if (! opts.fullscreen.on)
    {
      glfwSetWindowSize (window, fullscreen.w, fullscreen.h);
      moveTo (fullscreen.x, fullscreen.y);
    }
  else
    {
      glfwGetWindowPos (window, &fullscreen.x, &fullscreen.y);
      glfwGetWindowSize (window, &fullscreen.w, &fullscreen.h);

      int maxWidth, maxHeight;
      getScreenSize (&maxWidth, &maxHeight);

      glfwSetWindowSize (window, maxWidth, maxHeight);

      moveTo (0, 0);
   }
}


void Window::toggleFullScreen ()
{
  opts.fullscreen.on = ! opts.fullscreen.on;
  setFullScreen ();
}

namespace
{

enum
{
  NONE    = 0,
  SHIFT   = GLFW_MOD_SHIFT,
  CONTROL = GLFW_MOD_CONTROL,
  ALT     = GLFW_MOD_ALT
};

}

// Key bindings : help and dispatch read this table; repeat : the action also runs on auto-repeat
// (moves), not only on press (toggles, clone, snapshots...)
const std::vector<Window::KeyBinding> & Window::getKeyBindings ()
{
#define KEY(mm, k, repeat, desc, action) \
  { mm, GLFW_KEY_##k, #k, repeat, desc, [] (Window & w) { w.action; } }

  static const std::vector<KeyBinding> bindings = 
  {
    KEY (CONTROL, F      , false, "Toggle full screen mode"                              , toggleFullScreen ()),
    KEY (NONE,    PAGE_UP, true , "One field forward"                                    , next = true),
    KEY (NONE,    PAGE_DOWN, true, "One field backward"                                  , prev = true),
    KEY (NONE,    T      , false, "Hide/show location & field value at cursor position"  , toggleCursorposDisplay ()),
    KEY (NONE,    TAB    , false, "Enable/disable earth rotation"                        , toggleRotate ()),
    KEY (CONTROL, TAB    , false, "Enable/disable light rotation"                        , toggleRotateLight ()),
    KEY (NONE,    Y      , false, "Display landscape or current field as wireframe"      , toggleWireframe ()),
    KEY (NONE,    D      , false, "Use a framebuffer and generate a snapshot"            , framebuffer ()),
    KEY (NONE,    W      , true , "Increase field of view"                               , widenFov ()),
    KEY (NONE,    S      , false, "Write a snapshot (PNG format)"                        , requestSnapshot ()),
    KEY (NONE,    Q      , true , "Decrease field of view"                               , shrinkFov ()),
    KEY (NONE,    P      , false, "Make earth flat/show orography"                       , toggleFlat ()),
    KEY (NONE,    6      , true , "Move camera away"                                     , increaseRadius ()),
    KEY (NONE,    EQUAL  , true , "Move camera closer"                                   , decreaseRadius ()),
    KEY (NONE,    SPACE  , false, "Reset view"                                           , resetView ()),

    KEY (SHIFT,   LEFT   , true , "Roll camera leftward"                                 , rollLeft ()),
    KEY (SHIFT,   RIGHT  , true , "Roll camera rightward"                                , rollRight ()),

    KEY (CONTROL, UP     , true , "Rotate camera upward"                                 , rotateUp ()),
    KEY (CONTROL, DOWN   , true , "Rotate camera downward"                               , rotateDown ()),
    KEY (CONTROL, LEFT   , true , "Rotate camera leftward"                               , rotateLeft ()),
    KEY (CONTROL, RIGHT  , true , "Rotate camera rightward"                              , rotateRight ()),

    KEY (NONE,    UP     , true , "Move northward"                                       , rotateNorth ()),
    KEY (NONE,    DOWN   , true , "Move southward"                                       , rotateSouth ()),
    KEY (NONE,    LEFT   , true , "Move westward"                                        , rotateWest ()),
    KEY (NONE,    RIGHT  , true , "Move eastward"                                        , rotateEast ()),

    KEY (NONE,    F1     , false, "Select field #1"                                      , selectField (0)),
    KEY (NONE,    F2     , false, "Select field #2"                                      , selectField (1)),
    KEY (NONE,    F3     , false, "Select field #3"                                      , selectField (2)),
    KEY (NONE,    F4     , false, "Select field #4"                                      , selectField (3)),
    KEY (NONE,    F5     , false, "Select field #5"                                      , selectField (4)),
    KEY (NONE,    F6     , false, "Select field #6"                                      , selectField (5)),
    KEY (NONE,    F7     , false, "Select field #7"                                      , selectField (6)),
    KEY (NONE,    F8     , false, "Select field #8"                                      , selectField (7)),
    KEY (NONE,    F9     , false, "Select field #9"                                      , selectField (8)),
    KEY (NONE,    F10    , false, "Select field #10"                                     , selectField (9)),

    KEY (CONTROL, F1     , false, "Show only field #1"                                   , showOnlyField (0)),
    KEY (CONTROL, F2     , false, "Show only field #2"                                   , showOnlyField (1)),
    KEY (CONTROL, F3     , false, "Show only field #3"                                   , showOnlyField (2)),
    KEY (CONTROL, F4     , false, "Show only field #4"                                   , showOnlyField (3)),
    KEY (CONTROL, F5     , false, "Show only field #5"                                   , showOnlyField (4)),
    KEY (CONTROL, F6     , false, "Show only field #6"                                   , showOnlyField (5)),
    KEY (CONTROL, F7     , false, "Show only field #7"                                   , showOnlyField (6)),
    KEY (CONTROL, F8     , false, "Show only field #8"                                   , showOnlyField (7)),
    KEY (CONTROL, F9     , false, "Show only field #9"                                   , showOnlyField (8)),
    KEY (CONTROL, F10    , false, "Show only field #10"                                  , showOnlyField (9)),

    KEY (SHIFT,   F1     , false, "Select geopoints #1"                                  , selectGeoPoints (0)),
    KEY (SHIFT,   F2     , false, "Select geopoints #2"                                  , selectGeoPoints (1)),
    KEY (SHIFT,   F3     , false, "Select geopoints #3"                                  , selectGeoPoints (2)),
    KEY (SHIFT,   F4     , false, "Select geopoints #4"                                  , selectGeoPoints (3)),
    KEY (SHIFT,   F5     , false, "Select geopoints #5"                                  , selectGeoPoints (4)),
    KEY (SHIFT,   F6     , false, "Select geopoints #6"                                  , selectGeoPoints (5)),
    KEY (SHIFT,   F7     , false, "Select geopoints #7"                                  , selectGeoPoints (6)),
    KEY (SHIFT,   F8     , false, "Select geopoints #8"                                  , selectGeoPoints (7)),
    KEY (SHIFT,   F9     , false, "Select geopoints #9"                                  , selectGeoPoints (8)),
    KEY (SHIFT,   F10    , false, "Select geopoints #10"                                 , selectGeoPoints (9)),

    KEY (CONTROL, H      , false, "Show all fields"                                      , showAllFields ()),
    KEY (ALT,     H      , false, "Show help"                                            , showHelp ()),

    KEY (NONE,    H      , false, "Show/hide selected field"                             , toggleHideField ()),
    KEY (NONE,    G      , true , "Increase size of current field"                       , scaleFieldUp ()),
    KEY (CONTROL, G      , true , "Decrease size of current field"                       , scaleFieldDown ()),
    KEY (NONE,    L      , false, "Turn on/off the light"                                , toggleLight ()),
    KEY (CONTROL, L      , false, "Make current window master window"                    , toggleMaster ()),

    // Ctrl-arrows rotate the camera, Alt-arrows move the light (decision X3)
    KEY (ALT,     UP     , true , "Move light northward"                                 , rotateLightNorth ()),
    KEY (ALT,     DOWN   , true , "Move light southward"                                 , rotateLightSouth ()),
    KEY (ALT,     LEFT   , true , "Move light westward"                                  , rotateLightWest ()),
    KEY (ALT,     RIGHT  , true , "Move light eastward"                                  , rotateLightEast ()),

    KEY (CONTROL, C      , false, "Clone current window"                                 , duplicate ()),
    KEY (CONTROL, P      , false, "Try next projection"                                  , nextProjection ()),
    KEY (SHIFT,   P      , false, "Try next transformation"                              , toggleTransformType ()),
    KEY (CONTROL, S      , false, "Save the palette of current field (~/.glGribrc/glGrib.db)" , saveCurrentPalette ()),
    KEY (ALT,     S      , false, "Resample current field"                               , resampleCurrentField ()),
    KEY (NONE,    V      , false, "Hide/show vector arrows"                              , toggleShowVector ()),
    KEY (CONTROL, V      , false, "Hide/show vector norm"                                , toggleShowNorm ()),
    KEY (NONE,    U      , false, "Start shell"                                          , startShell ()),
  };

#undef KEY

  // A key bound twice would never reach its second action
  static bool checked = false;
  if (! checked)
    {
      for (size_t i = 0; i < bindings.size (); i++)
        for (size_t j = 0; j < i; j++)
          if ((bindings[i].mods == bindings[j].mods) && (bindings[i].key == bindings[j].key))
            throw std::logic_error (std::string ("Key bound twice: ") 
                                  + getKeyName (bindings[i].mods, bindings[i].name));
      checked = true;
    }

  return bindings;
}

const std::string Window::getKeyName (int mods, const char * name)
{
  std::string key;
  if (mods & CONTROL)
    key += "Ctrl-";
  if (mods & ALT)
    key += "Alt-";
  if (mods & SHIFT)
    key += "Shift-";
  // Key names as in the GLFW_KEY_* macros (US layout), in lower case after the first letter
  std::string k = name;
  for (size_t i = 1; i < k.size (); i++)
    k[i] = (k[i] == '_') ? ' ' : tolower (k[i]);
  return key + k;
}

const std::string Window::getHelp (bool localNames)
{
  std::string help;
  char line[256];

  auto add = [&] (const std::string & key, const std::string & local, const std::string & desc)
  {
    snprintf (line, sizeof (line), "%-16s %-6s %s\n", key.c_str (), local.c_str (), desc.c_str ());
    help += line;
  };

  help += "Keys are named after their position on a US keyboard; the second column is the key of\n"
          "the current layout, when it is a character key\n";
  for (const auto & b : getKeyBindings ())
    {
      std::string local;
      if (localNames)
        if (const char * n = glfwGetKeyName (b.key, 0))
          local = n;
      add (getKeyName (b.mods, b.name), local, b.desc);
    }
  add ("Escape",          "", "Close window (hold the key)");
  add ("Left click",      "", "Center view at cursor position");
  add ("Ctrl-Left click", "", "Put the light above cursor position");
  add ("Alt-Left click",  "", "Print the triangle under the cursor");
  add ("Scroll",          "", "Zoom (scroll up : zoom in, narrower field of view)");
  add ("Ctrl-Scroll",     "", "Schmidt zoom (view.zoom) at the view center (scroll up : zoom in)");

  return help;
}

void Window::onkey (int key, int scancode, int action, int mods)
{
  // Modifiers held, for the scroll : the mods of the event of a modifier key do not include
  // the key itself when it is pressed
  {
    int m = 0;
    if ((key == GLFW_KEY_LEFT_CONTROL) || (key == GLFW_KEY_RIGHT_CONTROL))
      m = GLFW_MOD_CONTROL;
    else if ((key == GLFW_KEY_LEFT_SHIFT) || (key == GLFW_KEY_RIGHT_SHIFT))
      m = GLFW_MOD_SHIFT;
    else if ((key == GLFW_KEY_LEFT_ALT) || (key == GLFW_KEY_RIGHT_ALT))
      m = GLFW_MOD_ALT;
    modifiers = mods;
    if (action == GLFW_PRESS)
      modifiers |= m;
    else if (action == GLFW_RELEASE)
      modifiers &= ~m;
  }

  if ((action != GLFW_PRESS) && (action != GLFW_REPEAT))
    return;

  for (const auto & b : getKeyBindings ())
    if ((b.key == key) && (b.mods == mods))
      {
        if ((action == GLFW_REPEAT) && (! b.repeat))
          return;
        b.action (*this);
        return;
      }
}

void Window::showOnlyField (int ifield)
{
  hideAllFields (); 
  selectField (ifield); 
  toggleHideField ();
}

void Window::toggleWireframe () 
{ 
  Field * f = scene.getCurrentField ();

  if (f == nullptr)
    {
      const auto & opts = scene.getLandscapeOptions ();
      scene.setLandscapeWireFrameOption (! opts.wireframe.on); 
      return;
    }

  f->toggleWireframe ();

}

void Window::showHelp () 
{
  std::cout << getHelp (true);
}

namespace
{

FieldVector * getVector (Scene & scene)
{
  Field * f = scene.getCurrentField ();

  if (f == nullptr) 
    return nullptr;

  FieldVector * v = nullptr;

  try
    {
      v = dynamic_cast<FieldVector*>(f);
    }
  catch (const std::bad_cast & e)
    {
      v = nullptr;
    }

  return v;
}

}

void Window::toggleShowVector ()
{
  FieldVector * v = getVector (scene);
  if (v)
    v->toggleShowVector ();
}


void Window::toggleShowNorm ()
{
  FieldVector * v = getVector (scene);
  if (v)
    v->toggleShowNorm ();
}

void Window::resampleCurrentField ()
{
  Field * f = scene.getCurrentField ();

  if (f == nullptr) 
    return;

  FieldVector * v = nullptr;

  try
    {
      v = dynamic_cast<FieldVector*>(f);
    }
  catch (const std::bad_cast & e)
    {
      return;
    }

  if (v == nullptr)
    return;

  v->reSample (scene.getView ());

}

void Window::saveCurrentPalette ()
{
  Field * f = scene.getCurrentField ();
  if (f == nullptr)
    return;
  f->saveOptions ();
}

void Window::toggleTransformType ()
{
  scene.getView ().toggleTransformType ();
  // A change of the view, for the other windows (diff mode, master window)
  scene.setViewOptions (scene.getViewOptions ());
}

void Window::nextProjection ()
{
  scene.getView ().nextProjection ();
  scene.setViewOptions (scene.getViewOptions ());
}

void Window::duplicate ()
{
  cloned = true;
}

void Window::rotateLightNorth ()
{
  float x, y;
  scene.getLightPos (&x, &y);
  y += 5.0f;
  scene.setLightPos (x, y);
}

void Window::rotateLightSouth ()
{
  float x, y;
  scene.getLightPos (&x, &y);
  y -= 5.0f;
  scene.setLightPos (x, y);
}

void Window::rotateLightWest  ()
{
  float x, y;
  scene.getLightPos (&x, &y);
  x -= 5.0f;
  scene.setLightPos (x, y);
}

void Window::rotateLightEast  ()
{
  float x, y;
  scene.getLightPos (&x, &y);
  x += 5.0f;
  scene.setLightPos (x, y);
}

void Window::toggleLight ()
{
  if (scene.hasLight ())
    scene.unsetLight ();
  else
    scene.setLight ();
}

void Window::selectField (int ifield)
{
  scene.setCurrentFieldRank (ifield);
}

void Window::selectGeoPoints (int igeopoints)
{
  scene.setCurrentGeoPointsRank (igeopoints);
}

void Window::scaleFieldDown ()
{
  Field * f = scene.getCurrentField ();
  if (f != nullptr)
    {
      const OptionsField & o = f->getOptions ();
      f->setScale (std::max (float (o.scale) - 0.01f, scaleMin));
    }
}

void Window::scaleFieldUp ()
{
  Field * f = scene.getCurrentField ();
  if (f != nullptr)
    {
      const OptionsField & o = f->getOptions ();
      f->setScale (o.scale + 0.01);
    }
}

void Window::toggleHideField ()
{
  Field * fld = scene.getCurrentField ();
  if (fld == nullptr)
    return;
  if (fld->visible ())
    fld->hide ();
  else
    fld->show ();
}

void Window::hideAllFields ()
{
  scene.hideAllFields ();
}

void Window::showAllFields ()
{
  scene.showAllFields ();
}

int Window::getLatLonFromCursor (float * lat, float * lon)
{
  double xpos = 0, ypos = 0;

  glfwGetCursorPos (window, &xpos, &ypos);
  ypos = opts.height - ypos;
  
  return scene.getView ().getLatLonFromScreenCoords (xpos, ypos, lat, lon);
}

namespace
{

template <typename T>
const std::string getPointerString (const T * x, float * plat, float * plon)
{
  std::string title_;
  float & lat = *plat, & lon = *plon;
  int jglo = x->getNearestPoint (lat, lon);
  if (jglo >= 0)
    {
      char tmp[128];
      sprintf (tmp, "%6.2f %6.2f %8d", lat, lon, jglo);
      title_ = std::string (tmp);
      // Values of the buffers kept, "missing" for a missing value
      const auto & values = x->getValues ();
      const auto & meta = x->getMeta ();
      for (size_t i = 0; i < values.size (); i++)
        if (values[i].allocated ())
          {
            const float v = values[i][jglo];
            if ((i < meta.size ()) && (v == meta[i].valmis))
              sprintf (tmp, " %8s", "missing");
            else
              sprintf (tmp, " %8.6g", v);
            title_ = title_ + std::string (tmp);
          }
    }
  return title_;
}

}

void Window::displayCursorPosition (double xpos, double ypos)
{
  float lat, lon;
  if (getLatLonFromCursor (&lat, &lon))
    {
      std::string title_;
      if (const auto * field = scene.getCurrentField ())
        {
          title_ = getPointerString (field, &lat, &lon);
        }
      else if (const auto * geopoints = scene.getCurrentGeoPoints ())
        {
          // Observations : picked on the screen (observations drawn at their height
          // included), with their report on the screen
          title_ = geopoints->pickAt (scene.getView (), xpos, opts.height - ypos);
        }
      if (title_ == "")
        {
          char tmp[128];
          sprintf (tmp, "%6.2f %6.2f", lat, lon);
          title_ = std::string (tmp);
        }
      scene.setMessage (title_);
      glfwSetWindowTitle (window, title_.c_str ());
      return;
    }
  glfwSetWindowTitle (window, title.c_str ());
}

void Window::toggleCursorposDisplay ()
{
  cursorpos = ! cursorpos;

  scene.setMessage (std::string (""));
  glfwSetWindowTitle (window, title.c_str ());

  if (const auto * geopoints = scene.getCurrentGeoPoints ())
    geopoints->clearPick ();

  if (cursorpos)
    {
      double xpos = 0, ypos = 0;
      glfwSetCursorPosCallback (window, cursorPositionCallback);
      glfwGetCursorPos (window, &xpos, &ypos);
      displayCursorPosition (xpos, ypos);
    }
  else
    {
      glfwSetCursorPosCallback (window, nullptr);
    }

}

void Window::onclick (int button, int action, int mods)
{
  enum
  {
    NONE    = 0,
    SHIFT   = GLFW_MOD_SHIFT,
    CONTROL = GLFW_MOD_CONTROL,
    ALT     = GLFW_MOD_ALT
  };

// The mouse button callback holds the context of the window
#define ifClick(mm, k, action) \
do { \
if ((button == GLFW_MOUSE_BUTTON_##k) && (mm == mods)) \
  {                                                    \
    action;                                            \
    return;                                            \
  }                                                    \
} while (0)

  if (action == GLFW_PRESS) 
    {
      ifClick (NONE,    LEFT, centerViewAtCursorPos  ());
      ifClick (CONTROL, LEFT, centerLightAtCursorPos ());
      ifClick (ALT,     LEFT, debugTriangleNumber    ());
    }

#undef ifClick
}

void Window::centerLightAtCursorPos ()
{
  float lat, lon;
  if (getLatLonFromCursor (&lat, &lon))
    scene.setLightPos (lon, lat);
}

void Window::centerViewAtCursorPos ()
{
  OptionsView o = scene.getViewOptions ();
  float lon, lat;
  if (getLatLonFromCursor (&lat, &lon))
    {
      o.lon = lon;
      o.lat = lat;
      scene.setViewOptions (o);
      float xpos, ypos;
      scene.getView ().getScreenCoordsFromLatLon (&xpos, &ypos, o.lat, o.lon);
      glfwSetCursorPos (window, xpos, ypos);
    }
}

void Window::debugTriangleNumber ()
{
  Field * f = scene.getCurrentField ();
  float lon, lat;
  if (getLatLonFromCursor (&lat, &lon) && (f != nullptr))
    {
      const_GeometryPtr geometry = f->getGeometry ();
      const int it = geometry->getTriangle (lon, lat);
      std::cout << " lat = " << lat << " lon = " << lon << " triangle = " << it;
      if (it >= 0)
        {
          int jglo[3];
          geometry->getTriangleVertices (it, jglo);
          std::cout << " vertices = " << jglo[0] << ", " << jglo[1] << ", " << jglo[2];
        }
      std::cout << std::endl;
    }
}

void Window::zoom (double xoffset, double yoffset)
{
  auto cg = getContext ();

  OptionsView o = scene.getViewOptions ();

  // Constant ratio per step; a touchpad gives fractional steps; scroll up (yoffset > 0) 
  // zooms in, as in map programs (decision WP15)
  float fov = float (o.fov) * std::pow (fovFactor, - float (yoffset));
  o.fov = std::max (fovMin, std::min (fov, fovMax));

  scene.setViewOptions (o);
}

void Window::zoomSchmidt (double xoffset, double yoffset)
{
  auto cg = getContext ();

  OptionsView o = scene.getViewOptions ();

  if (! o.zoom.on)
    {
      o.zoom.on = true;
      o.zoom.stretch = 1.0f;
    }

  o.zoom.lon = o.lon;
  o.zoom.lat = o.lat;

  // A larger stretch shrinks the area at the center : scroll up zooms in (WP15)
  o.zoom.stretch *= std::pow (1.01f, - float (yoffset));

  scene.setViewOptions (o);
}

void Window::scroll (double xoffset, double yoffset)
{
  // A horizontal scroll does nothing
  if (yoffset == 0.0)
    return;

  // Modifiers recorded by the key callback (either Ctrl key)
  if (modifiers & GLFW_MOD_CONTROL)
    zoomSchmidt (xoffset, yoffset);
  else
    zoom (xoffset, yoffset);
}

void Window::renderFrame (Shell * shell)
{
  // The shell lock is held by WindowSet::run for the whole pass
  nframes++;

  auto cg = getContext ();

  // Animations follow the clock in a window (scene.fps)
  scene.update (true);

  scene.render (); 
}

void Window::run (Shell * shell)
{
  // Options set by the shell thread : GLFW window functions run on the main thread only
  if (pendingOptions)
    {
      pendingOptions = false;
      setOptions (pending);
      setDirty ();
    }

  // Render on demand (WP17) : nothing changed and nothing moves, no frame
  if (needsFrame ())
    {
      dirty = false;

      renderFrame (shell);

      // S : the frame just drawn, read from the back buffer before the swap (W14)
      if (snapshotPending)
        {
          snapshotPending = false;
          auto cg = getContext ();
          snapshot ();
        }
     
      // The shell thread runs its commands during the swap
      const bool locked = shell && shell->started ();
      if (locked)
        shell->unlock ();
     
      {
        auto cg = getContext ();
        glfwSwapBuffers (window);
      }
     
      if (locked)
        shell->lock ();
    }

  glfwPollEvents ();
  
  if ((glfwGetKey (window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
   || (glfwWindowShouldClose (window) != 0) || (shell && shell->closed ()))
    close ();
}

void Window::waitEvents (Shell * shell, double timeout)
{
  // The shell lock is free : the callbacks take it (EventGuard)
  waitShell = (shell && shell->started ()) ? shell : nullptr;
  glfwWaitEventsTimeout (timeout);
  waitShell = nullptr;
}

void Window::wake ()
{
  // Thread safe : called by the shell thread after a command
  glfwPostEmptyEvent ();
}

void Window::setHints ()
{
  auto cg = getContext ();
  
  if (opts.antialiasing.on)
    glfwWindowHint (GLFW_SAMPLES, opts.antialiasing.samples);

  auto version = getOpenGLVersion (opts.opengl.version);

  glfwWindowHint (GLFW_CONTEXT_VERSION_MAJOR, version.major);
  glfwWindowHint (GLFW_CONTEXT_VERSION_MINOR, version.minor);
  glfwWindowHint (GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE); 
  glfwWindowHint (GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

  if (opts.debug.on)
    glfwWindowHint (GLFW_OPENGL_DEBUG_CONTEXT, GL_TRUE);
}

namespace
{
int idcount = 0;
}

// The id is taken by create or clone : the first hidden window (WindowOffscreen) is #0
Window::Window () 
{
}


Window::Window (const Options & _opts) : Render::Render (_opts)
{
  create (_opts);
  try
    {
      auto cg = getContext ();
      scene.setup (_opts);
      reSize (opts.width, opts.height);
    }
  catch (...)
    {
      // ~Window is not called : free the scene in its context now
      destroy ();
      throw;
    }
}

void Window::create (const Options & o)
{
  mainThread = std::this_thread::get_id ();
  t0 = currentTime ();

  id_ = idcount++;
  opts = o.render;

  if (opts.title == "")
    title = std::string ("Window #") + std::to_string (id_);
  else
    title = opts.title;

  createGFLWwindow ();

  if ((opts.position.x != -1) && (opts.position.y != -1))
    glfwSetWindowPos (window, opts.position.x, opts.position.y);

  // Needs a current context
  auto cg = getContext ();
  glSetupDebug (o.render);
  glCheckVersion (o.render);
}

void Window::makeRootCurrent ()
{
  if (rootWindow != nullptr)
    glfwMakeContextCurrent (rootWindow);
}

void Window::destroyRoot ()
{
  if (rootWindow != nullptr)
    {
      glfwMakeContextCurrent (nullptr);
      glfwDestroyWindow (rootWindow);
    }
  rootWindow = nullptr;
}

void Window::createGFLWwindow ()
{
  setHints ();

  if (rootWindow == nullptr)
    {
      // Same context as the windows, hidden
      glfwWindowHint (GLFW_VISIBLE, GLFW_FALSE);
      int (* handler)(Display *, XErrorEvent *) = XSetErrorHandler (nullptr);
      rootWindow = glfwCreateWindow (1, 1, "glgrib", nullptr, nullptr);
      XSetErrorHandler (handler);
      glfwWindowHint (GLFW_VISIBLE, GLFW_TRUE);
      setHints ();
    }

  if (opts.fullscreen.on)
    getScreenSize (&opts.width, &opts.height);
  else if (opts.fullscreen.x.on)
    getScreenSize (&opts.width, nullptr);
  else if (opts.fullscreen.y.on)
    getScreenSize (nullptr, &opts.height);
  

  {
    // GLFW sets its on handler when creating a new window; this may interfere with other X11 libraries such as PerlTk
    int (* handler)(Display *, XErrorEvent *) = XSetErrorHandler (nullptr);
    window = glfwCreateWindow (opts.width, opts.height, title.c_str (), nullptr, rootWindow);
    XSetErrorHandler (handler);
  }

  if (window == nullptr)
    throw std::runtime_error (std::string ("Failed to open GLFW window"));

  if (opts.fullscreen.on || opts.fullscreen.x.on || opts.fullscreen.y.on)
    moveTo (0, 0);

  glfwSetWindowUserPointer (window, this);

  auto cg = getContext ();
  glInit ();

  // At most one frame per screen refresh (decision WP17)
  glfwSwapInterval (1);
  
  glfwSetInputMode (window, GLFW_STICKY_KEYS, GL_TRUE);
  glfwSetKeyCallback (window, keyCallback);
  glfwSetScrollCallback (window, scrollCallback);
  glfwSetMouseButtonCallback (window, mouseButtonCallback);
  glfwSetFramebufferSizeCallback (window, reSizeCallback);  
  glfwSetWindowRefreshCallback (window, refreshCallback);

}

  
void Window::destroy ()
{
  if (window == nullptr)
    return;
  // Delete the GL objects in the context of the window, before it is destroyed
  destroyScene ();
  glfwDestroyWindow (window);
  window = nullptr;
}

Window::~Window ()
{
  destroy ();
  if (opts.statistics.on)
    {
      double t1 = currentTime ();
      printf ("Window #%d rendered %f frames/sec (%d frames)\n", id_, nframes/(t1 - t0), nframes);
    }
}

Render * Window::clone (bool deep)
{
  Window * w = nullptr;

  w = new Window ();

  w->mainThread = mainThread;

  w->id_ = idcount++;
  w->t0 = currentTime ();

#define COPY(x) do { w->x = x; } while (0)
  COPY (opts);

  if (w->opts.title == "")
    w->title = std::string ("Window");
  else
    w->title = w->opts.title;

  w->title = w->title + " #" + std::to_string (w->id_);

  w->createGFLWwindow (); // shares the objects of the root context, as this window

  {
    // Not exactly on top of the original
    int x, y;
    glfwGetWindowPos (window, &x, &y);
    w->moveTo (x + 30, y + 30);
  }

  auto cg = w->getContext ();

  glSetupDebug (w->opts);

  if (deep)
    COPY (scene);                 // copy the scene; invoke operator=

#undef COPY

  cloned = false;

  return w;
}

void Window::setOptions (const OptionsRender & o)
{
  // Called by the shell thread : applied by Window::run, on the main thread
  if (std::this_thread::get_id () != mainThread)
    {
      pending = o;
      pendingOptions = true;
      return;
    }

  if ((o.width != opts.width) || (o.height != opts.height))
    {
      glfwSetWindowSize (window, o.width, o.height);
      opts.width = o.width;
      opts.height = o.height;
    }
  if (o.title != opts.title)
    {
      opts.title = o.title;
      glfwSetWindowTitle (window, opts.title.c_str ());
    }
  if ((o.position.x != opts.position.x) || (o.position.y != opts.position.y))
    moveTo (o.position.x, o.position.y);
  if (opts.fullscreen.on != o.fullscreen.on)
    toggleFullScreen ();
}

void Window::moveTo (int x, int y)
{
  opts.position.x = x; opts.position.y = y;
  glfwSetWindowPos (window, opts.position.x, opts.position.y);
}

}


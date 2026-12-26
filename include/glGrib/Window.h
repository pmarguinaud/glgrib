#pragma once

// GLFW backend (plugin glfw.so)

#include "glGrib/OpenGL.h"

// GLFW must not include an OpenGL header of its own : OpenGL.h did it
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "glGrib/Render.h"
#include "glGrib/Scene.h"
#include "glGrib/View.h"
#include "glGrib/Shell.h"
#include "glGrib/Options.h"

#include <string>
#include <algorithm>
#include <vector>
#include <functional>
#include <thread>

namespace glGrib
{

class Shell;

class Window : public Render
{
public:

  static void getScreenSize (int *, int *);

  // Hidden root window, created with the first window : every window shares
  // its objects with it (Backend::makeRootCurrent)
  static void makeRootCurrent ();
  static void destroyRoot ();
  // Bounds of the view and field scale changed by keys and scroll
  static constexpr float fovFactor = 1.05f, fovMin = 0.01f, fovMax = 170.0f;
  static constexpr float distanceMin = 0.1f, scaleMin = 0.01f;

  Window ();
  explicit Window (const Options &);
  virtual void setHints ();
  virtual ~Window ();
  void renderFrame (glGrib::Shell *);
  void run (class Shell * = nullptr) override;
  ContextGuard getContext () override;
  void waitEvents (class Shell *, double) override;
  void wake () override;

  void toggleCursorposDisplay ();
  void toggleFlat ()
  {
    const auto & opts = scene.getLandscapeOptions ();
    scene.setLandscapeFlatOption (! opts.flat.on);
  }
  void resetView ()
  {
    OptionsView o0;
    const OptionsView & o = scene.getViewOptions ();
    o0.projection     = o.projection;
    o0.transformation = o.transformation;
    scene.setViewOptions (o0);
  }
  void toggleRotate      () 
  { 
    OptionsScene o = scene.getSceneOptions ();
    o.rotate_earth.on = ! o.rotate_earth.on; 
    scene.setSceneOptions (o);
  }
  void toggleRotateLight () 
  { 
    OptionsScene o = scene.getSceneOptions ();
    o.light.rotate.on = ! o.light.rotate.on; 
    scene.setSceneOptions (o);
  }
  void widenFov          () 
  { 
    // Same factor and bounds as the scroll wheel
    OptionsView o = scene.getViewOptions ();
    o.fov = std::min (float (o.fov) * fovFactor, fovMax);
    scene.setViewOptions (o);
  }
  void shrinkFov          () 
  { 
    OptionsView o = scene.getViewOptions ();
    o.fov = std::max (float (o.fov) / fovFactor, fovMin);
    scene.setViewOptions (o);
  }
  void increaseRadius     () 
  { 
    OptionsView o = scene.getViewOptions ();
    o.distance += 0.1; 
    scene.setViewOptions (o);
  }
  void decreaseRadius     () 
  { 
    OptionsView o = scene.getViewOptions ();
    o.distance = std::max (float (o.distance) - 0.1f, distanceMin); 
    scene.setViewOptions (o);
  }
  void rollLeft           () 
  { 
    OptionsView o = scene.getViewOptions ();
    o.roll = float (o.roll) + 1.; 
    scene.setViewOptions (o);
  }
  void rollRight          () 
  { 
    OptionsView o = scene.getViewOptions ();
    o.roll = float (o.roll) - 1.; 
    scene.setViewOptions (o);
  }
  void rotateUp           () 
  { 
    OptionsView o = scene.getViewOptions ();
    o.pitch = float (o.pitch) + 1.; 
    scene.setViewOptions (o);
  }
  void rotateDown         ()
  {
    OptionsView o = scene.getViewOptions ();
    o.pitch = float (o.pitch) - 1.; 
    scene.setViewOptions (o);
  }
  void rotateRight        ()
  {
    OptionsView o = scene.getViewOptions ();
    o.yaw = float (o.yaw) + 1.; 
    scene.setViewOptions (o);
  }
  void rotateLeft         ()
  {
    OptionsView o = scene.getViewOptions ();
    o.yaw = float (o.yaw) - 1.; 
    scene.setViewOptions (o);
  }
  void rotateNorth () 
  { 
    OptionsView o = scene.getViewOptions ();
    scene.getView ().move (&o, +0, +1);
    scene.setViewOptions (o);
  }
  void rotateSouth () 
  { 
    OptionsView o = scene.getViewOptions ();
    scene.getView ().move (&o, +0, -1);
    scene.setViewOptions (o);
  }
  void rotateWest () 
  { 
    OptionsView o = scene.getViewOptions ();
    scene.getView ().move (&o, -1, +0);
    scene.setViewOptions (o);
  }
  void rotateEast () 
  { 
    OptionsView o = scene.getViewOptions ();
    scene.getView ().move (&o, +1, +0);
    scene.setViewOptions (o);
  }
  void toggleWireframe ();

  void scroll (double, double);
  void onclick (int, int, int);
  virtual void onkey (int, int, int, int);

  struct KeyBinding
  {
    int mods;                                   // GLFW_MOD_* 
    int key;                                    // GLFW_KEY_*
    const char * name;                          // GLFW_KEY_ name
    bool repeat;                                // also on auto-repeat
    const char * desc;
    std::function<void (Window &)> action;
  };
  static const std::vector<KeyBinding> & getKeyBindings ();
  static const std::string getKeyName (int, const char *);
  // Help of keys, mouse and scroll; local key names need GLFW to be started
  static const std::string getHelp (bool = false);
  void showOnlyField (int);
  void displayCursorPosition (double, double);
  int getLatLonFromCursor (float *, float *);
  void centerViewAtCursorPos ();
  void centerLightAtCursorPos ();
  void debugTriangleNumber ();

  void selectField (int);
  void selectGeoPoints (int);
  void scaleFieldUp ();
  void scaleFieldDown ();
  void toggleHideField ();
  void hideAllFields ();
  void showAllFields ();
  void toggleLight ();
  void rotateLightNorth ();
  void rotateLightSouth ();
  void rotateLightWest  ();
  void rotateLightEast  ();
  void duplicate          ();
  void create (const Options &);

  class Render * clone (bool = true) override;
  void shouldClose () override
  { 
    glfwSetWindowShouldClose (window, 1); 
  }
  
  void setOptions (const OptionsRender &) override;
  void nextProjection ();
  void toggleTransformType ();
  void saveCurrentPalette ();
  void resampleCurrentField ();
  void toggleShowVector ();
  void toggleShowNorm ();
  void toggleFullScreen ();
  void setFullScreen ();
  void showHelp ();
  // S : the next frame is drawn and written to a file before the swap
  void requestSnapshot ()
  {
    snapshotPending = true;
    setDirty ();
  }

  void moveTo (int, int);
  void zoom (double, double);
  void zoomSchmidt (double, double);

protected:
  // Free the scene in the context of the window, then the window
  void destroy ();

private:
  bool cursorpos = false;
  int modifiers = 0; // Modifier keys held (GLFW_MOD_*)
  std::thread::id mainThread;     // The thread that created the window
  OptionsRender pending;          // Set by the shell thread, applied by run
  bool pendingOptions = false;
  bool snapshotPending = false;   // S : snapshot of the next frame, before the swap (W14)

  GLFWwindow * window = nullptr;

  void createGFLWwindow ();
  double t0;
  std::string title = "";
  struct
  {
    int x = 100, y = 100, w = 800, h = 800;
  } fullscreen;
};

}

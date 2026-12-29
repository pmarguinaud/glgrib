#pragma once

#include "glGrib/OpenGL.h"

#include "glGrib/Scene.h"
#include "glGrib/View.h"
#include "glGrib/Shell.h"
#include "glGrib/Options.h"

#include <string>
#include <utility>

namespace glGrib
{

class Shell;

class Render
{
public:

  class Context
  {
  public:
    virtual void lock () = 0;
    virtual void unlock () = 0;
  };

  class ContextGuard  
  {
  public:
    ContextGuard (Context * ctx = nullptr) : context (ctx)
    {
      if (context != nullptr)
        context->lock ();
    }
    ~ContextGuard ()
    {
      if (context != nullptr)
        context->unlock ();
    }
    void clear ()
    {
      if (context != nullptr)
        {
          context->unlock ();
          context = nullptr;
        }
    }
  private:
    Context * context;
  };

  Render () {}
  explicit Render (const Options &);
  virtual ~Render () {}
  virtual void run (class Shell * = nullptr) = 0;
  virtual ContextGuard getContext () = 0;

  Scene & getScene ()
  {
    return scene;
  }

  void setup (const glGrib::Options & o)
  {
    scene.setup (o);
  }

  const Scene & getScene () const
  {
    return scene;
  }

  void reSize (int, int);

  // frame >= 0 : %N is the frame number (offscreen); otherwise a counter that skips existing files
  void framebuffer              (const std::string & = "snapshot_%N.png", int frame = -1);
  // Review, diff or frames, written to files, then close (Batch, WindowOffscreen)
  void renderOffscreen ();
  void snapshot                 (const std::string & = "snapshot_%N.png", int frame = -1);
  virtual class Render * clone (bool = true) = 0;
  virtual void shouldClose () = 0;
  bool isClosed () { return closed; }
  bool isCloned () { return cloned; }
  bool isCleared () { return cleared; }
  void setCloned () { cloned = true; }
  void setCleared () { cleared = true; }

  void clear ();

  // Delete the GL objects of the scene and of the offscreen framebuffer, in the
  // context of this Render; called by the destructors of Batch and Window,
  // before the context is destroyed
  void destroyScene ();
  
  int id () const { return id_; }

  bool isMaster () const { return master; }
  void setMaster () { master = true; masterRank = ++masterCount (); }
  void unsetMaster () { master = false; }
  void toggleMaster () { if (master) unsetMaster (); else setMaster (); }
  // Order in which windows became master : the last one wins
  int getMasterRank () const { return masterRank; }
  virtual void setOptions (const OptionsRender &) = 0;
  const OptionsRender getOptions () { return opts; }
  void startShell ()
  {
    start_shell = true;
  }
  bool getStartShell ()
  {
    bool _start_shell = start_shell;
    start_shell = false;
    return _start_shell;
  }

  const OptionsRender & getOptions () const { return opts; }

  bool getNext ()
  {
    bool _next = next;
    next = false;
    return _next;
  }
  bool getPrev ()
  {
    bool _prev = prev;
    prev = false;
    return _prev;
  }

  void update ()
  {
    scene.update ();
  }

  void close ()
  {
    closed = true;
  }

  int & getSnapshotCnt ()
  {
    return snapshot_cnt;
  }

  void debug (unsigned int, unsigned int, GLuint, unsigned int, int, const char *);

  // Render on demand (WP17) : a frame is drawn when something changed (input, shell, resize, 
  // field or view change) or when the scene moves
  void setDirty () { dirty = true; }
  // or when lines read in the background have arrived (NP14 E)
  bool needsFrame () const { return dirty || scene.isAnimated () || scene.hasLinesDone (); }
  // Wait for events at most timeout seconds (GLFW); the shell thread wakes the main thread
  // with Backend::postEmptyEvent when it queues a command
  virtual void waitEvents (class Shell *, double) {}

private:

  // Offscreen framebuffer of Render::framebuffer, kept from frame to frame
  class offscreen_t
  {
  public:
    GLuint fbDraw = 0, texDraw = 0, rbDraw = 0; // Drawn (multisample with antialiasing)
    GLuint fbRead = 0, texRead = 0;             // Read (resolved), or fbDraw
    int width = -1, height = -1, samples = -1;
    bool ready = false;
  };
  offscreen_t offscreen;
  void createOffscreen ();
  void deleteOffscreen ();

  int snapshot_cnt = 0;
  Scene scene;

  bool closed = false;
  bool cloned = false;
  bool cleared = false;
  bool master = false;
  int masterRank = 0;
  static int & masterCount () { static int count = 0; return count; }
  OptionsRender opts;
  bool next = false; // Next field
  bool prev = false; // Prev field
  bool start_shell = false; // Start shell
  int id_ = 0;
  int nframes = 0;
  bool dirty = true; // A frame must be drawn

  friend class Window;
  friend class WindowOffscreen;
  friend class Batch;
};


}

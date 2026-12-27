#include "glGrib/ShellInterpreter.h"
#include "glGrib/Resolve.h"
#include <Python.h>

// glGrib._shell : the commands of the shell of glgrib (Shell::getCommands), with
// start and stop; glGrib.shell and glGrib.glfw (deprecated) define their functions
// on top of execute and commands

namespace
{

// execute (NAME, ARGS...) : run a command; returns its result, a list of str;
// the arguments are converted with str (); C++ errors raise RuntimeError
PyObject * execute (PyObject * self, PyObject * args)
{
  glGrib::ShellInterpreter & shell = glGrib::ShellInterpreter::getInstance ();

  std::vector<std::string> argv;

  Py_ssize_t n = PyTuple_Size (args);

  for (Py_ssize_t i = 0; i < n; i++)
    {
      PyObject * str = PyObject_Str (PyTuple_GetItem (args, i));
      if (str == nullptr)
        return nullptr;
      Py_ssize_t len;
      const char * s = PyUnicode_AsUTF8AndSize (str, &len);
      if (s == nullptr)
        {
          Py_DECREF (str);
          return nullptr;
        }
      argv.push_back (std::string (s, len));
      Py_DECREF (str);
    }

  std::vector<std::string> res;

  try
    {
      shell.execute (argv);
      res = shell.getList ();
    }
  catch (const std::exception & e)
    {
      PyErr_SetString (PyExc_RuntimeError, e.what ());
      return nullptr;
    }

  PyObject * list = PyList_New (res.size ());
  for (size_t i = 0; i < res.size (); i++)
    {
      // Invalid UTF-8 is kept as surrogates rather than raising
      PyObject * s = PyUnicode_DecodeUTF8 (res[i].c_str (), res[i].size (), "surrogateescape");
      if (s == nullptr)
        {
          Py_DECREF (list);
          return nullptr;
        }
      PyList_SET_ITEM (list, i, s);
    }
  return list;
}

// commands () : the commands of the shell, a list of (NAME, RESULT); RESULT is
// True when the command has a result
PyObject * commands (PyObject * self, PyObject * args)
{
  const auto & cmds = glGrib::Shell::getCommands ();
  PyObject * list = PyList_New (cmds.size ());
  for (size_t i = 0; i < cmds.size (); i++)
    PyList_SET_ITEM (list, i, Py_BuildValue ("(sO)", cmds[i].name.c_str (), cmds[i].result () ? Py_True : Py_False));
  return list;
}

PyMethodDef methods[] =
{
  {"execute",  execute,  METH_VARARGS, "execute (NAME, ARGS...) : run a command of the shell, return its result (list of str)"},
  {"commands", commands, METH_NOARGS,  "commands () : the commands of the shell, list of (NAME, RESULT)"},
  {nullptr, nullptr, 0, nullptr}
};

PyModuleDef module =
{
  PyModuleDef_HEAD_INIT,
  "glGrib._shell",
  "Commands of the shell of glgrib (internal; use glGrib.shell)",
  -1,
  methods
};

}

PyMODINIT_FUNC
PyInit__shell ()
{
  glGrib::glGribPrefix = GLGRIB_PREFIX;
  return PyModule_Create (&module);
}

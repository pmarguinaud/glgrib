#include "glGrib/Resolve.h"

#include <unistd.h>
#include <sys/types.h>
#include <pwd.h>
#include <sys/stat.h>
#include <cstdlib>

#include <iostream>


namespace glGrib
{

std::string glGribPrefix;

std::string userDir ()
{
  // $HOME first (tests use a temporary one), then the home directory of the passwd entry, if any
  const char * home = std::getenv ("HOME");
  if ((home == nullptr) || (home[0] == '\0'))
    {
      struct passwd * pw = getpwuid (getuid ());
      home = pw != nullptr ? pw->pw_dir : nullptr;
    }
  // No home directory : no user directory
  if (home == nullptr)
    return "";
  return std::string (home) + "/.glGribrc";
}

std::vector<std::string> ResolveAll (const std::string & file)
{
  std::vector<std::string> list = {Resolve (file)};
  const std::string inst = Resolve (file, false);
  if (inst != list[0])
    list.push_back (inst);
  return list;
}

std::string Resolve (const std::string & file, bool user_dir)
{
  struct stat st;

  // Try current directory
 
  if (stat (file.c_str (), &st) == 0)
    return file;

  // Try user directory

  std::string path;

  const std::string user = user_dir ? userDir () : "";
  if (user != "")
    {
      path = user + "/" + file;
      if (stat (path.c_str (), &st) == 0)
        return path;
    }

  const char * GLGRIB_PREFIX = std::getenv ("GLGRIB_PREFIX");
  if (GLGRIB_PREFIX != nullptr)
    {
      const std::string prefix (GLGRIB_PREFIX);
      path = prefix + "/share/glgrib/" + file;
      if (stat (path.c_str (), &st) == 0)
        return path;
    }

  if (glGribPrefix != "")
    {
      path = glGribPrefix + "/share/glgrib/" + file;
      if (stat (path.c_str (), &st) == 0)
        return path;
    }

  // Try install directory
  const int len = 1024;
  int llen;
  char exe[32], prog[len+1];
  sprintf (exe, "/proc/%d/exe", getpid ());
  if ((llen = readlink (exe, prog, len)) > 0)
    {
      prog[llen] = '\0';
      std::string PROG = std::string (prog);
      size_t p = PROG.find_last_of ('/');
      if (p != std::string::npos)
        {
          std::string dir = PROG.substr (0, p + 1);
	  path = dir + "/../share/glgrib/" + file;
	  if (stat (path.c_str (), &st) == 0)
	    return path;
	}
    }
  
  return file;
}

}

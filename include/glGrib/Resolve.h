#pragma once

#include <string>
#include <vector>

namespace glGrib
{

// Path of a file of glgrib : current directory, user directory (unless user is false),
// $GLGRIB_PREFIX/share/glgrib, installation directory
std::string Resolve (const std::string &, bool user = true);
// The file of the user directory first, then the installed one (when they differ) : a
// glGrib.db of the user saved by an older glgrib may lack rows of the installed one
std::vector<std::string> ResolveAll (const std::string &);
// Directory of the user files : $HOME/.glGribrc
std::string userDir ();
extern std::string glGribPrefix;

}

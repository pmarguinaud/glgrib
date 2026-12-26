#pragma once

#include <string>

namespace glGrib
{

std::string Resolve (const std::string &);
// Directory of the user files : $HOME/.glGribrc
std::string userDir ();
extern std::string glGribPrefix;

}

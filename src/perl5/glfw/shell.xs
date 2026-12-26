#include "glGrib/ShellInterpreter.h"
#include "glGrib/Resolve.h"
#define PERL_NO_GET_CONTEXT

#include "EXTERN.h"
#include "perl.h"
#include "XSUB.h"
#include "ppport.h"

// glGrib::shell : the commands of the shell of glgrib (Shell::getCommands),
// with start and stop; glGrib::shell and glGrib::glfw (deprecated) define
// their methods on top of _execute_ and _commands_

MODULE = glGrib::shell		PACKAGE = glGrib::shell


BOOT:
      glGrib::glGribPrefix = GLGRIB_PREFIX;


void
_execute_ (utf8, ...)
    int utf8
PPCODE:
    {
      // Run a command (name, arguments) and return its result; utf8 : the
      // arguments are encoded and the results decoded as UTF-8 (glGrib::shell),
      // otherwise they are byte strings (glGrib::glfw)
      glGrib::ShellInterpreter & shell = glGrib::ShellInterpreter::getInstance ();
      SV * error = nullptr;
      std::vector<std::string> res;

      {
        std::vector<std::string> args;

        for (int i = 1; i < items; i++)
          {
            STRLEN len;
            const char * s = utf8 ? SvPVutf8 (ST (i), len) : SvPV (ST (i), len);
            args.push_back (std::string (s, len));
          }

        // C++ errors : croak, once the C++ objects are gone
        try
          {
            shell.execute (args);
            res = shell.getList ();
          }
        catch (const std::exception & e)
          {
            error = sv_2mortal (newSVpvf ("%s\n", e.what ()));
            if (utf8)
              SvUTF8_on (error);
          }
      }

      if (error != nullptr)
        croak_sv (error);

      EXTEND (SP, res.size ());
      for (const auto & s : res)
        PUSHs (sv_2mortal (newSVpvn_flags (s.c_str (), s.size (), utf8 ? SVf_UTF8 : 0)));
    }


void
_commands_ ()
PPCODE:
    {
      // The commands of the shell : name, 1 when the command has a result
      const auto & commands = glGrib::Shell::getCommands ();
      EXTEND (SP, 2 * commands.size ());
      for (const auto & c : commands)
        {
          PUSHs (sv_2mortal (newSVpvn (c.name.c_str (), c.name.size ())));
          PUSHs (sv_2mortal (newSViv (c.result () ? 1 : 0)));
        }
    }

package MY;

use strict;

sub const_loadlibs
{
  my $self = shift;

  my $c = $self->SUPER::const_loadlibs (@_);

  my $debian = $ENV{DEB_BUILD_ARCH};

  if ($debian)
    {
      $self->{LD_RUN_PATH} = "";
    }

  return $c;
}

package main;

use 5.016000;
use ExtUtils::MakeMaker;
use Cwd;



my $cwd = &cwd ();
my $TOP = "$cwd/../../..";

my $prefix = $ENV{GLGRIB_PREFIX} || $TOP;
my $libdir = $ENV{GLGRIB_LIBDIR} || $TOP;

my $rpath = "-Wl,-rpath,$libdir/lib";

my $debian = $ENV{DEB_BUILD_ARCH};


my ($CXXFLAGS, $LDFLAGS) = ('', '');

if ($debian)
  {
    $rpath = '';
    $prefix = '/usr';
    $CXXFLAGS = $ENV{DEB_CXXFLAGS};
    $LDFLAGS = $ENV{DEB_LDFLAGS};
  }

# libglGrib loads its backends (GLFW, EGL) as plugins, chosen at run time
# glGrib::shell (shell.xs, lib/glGrib/shell.pm) and glGrib::glfw (lib/glGrib/glfw.pm,
# deprecated alias in pure Perl, on top of glGrib::shell)

&WriteMakefile
(
  LD                => "g++ -std=c++11 $LDFLAGS",
  CC                => "g++ -std=c++11 $CXXFLAGS",
  NAME              => 'glGrib::shell',
  VERSION_FROM      => 'lib/glGrib/shell.pm', 
  PREREQ_PM         => {'JSON::PP' => 0}, 
  ABSTRACT_FROM     => 'lib/glGrib/shell.pm', 
  AUTHOR            => 'Philippe Marguinaud <pmarguinaud@hotmail.com>',
  DEFINE            => "-DGLGRIB_PREFIX='\"$prefix\"'", 
  INC               => "-I. -I$TOP/include", 
  OBJECT            => 'shell.o',
  # shell.xs uses classes of glgrib inline (Shell, ShellInterpreter) : rebuild
  # shell.o when a header of glgrib changes (KP6)
  depend            => {'shell.o' => "shell.c \$(wildcard $TOP/include/glGrib/*.h)"},
  LIBS              => "-L$libdir/lib $rpath -lglGrib",
  $debian 
?(PREFIX            => "$TOP/debian/tmp/usr",
  INSTALLDIRS       => 'vendor',) 
:()
);

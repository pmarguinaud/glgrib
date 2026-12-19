package Tk::glGribLANDSCAPEPROJECTION;

use Tk::glGribBase qw (Tk::glGrib_Popup);
our @LIST = qw (LONLAT WEBMERCATOR);

sub eq
{
  shift;
  return $_[0] eq $_[1];
}

1;

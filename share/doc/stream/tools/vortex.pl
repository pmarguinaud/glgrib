#!/usr/bin/env perl

use strict;
use warnings;
use Getopt::Long;
use File::Temp qw (tempdir);

# Write U and V GRIB files of a solid-body rotation of the atmosphere around an axis
# through (lat0, lon0): the exact streamlines are circles centred on that point.
# The grid (regular lat/lon) is taken from the U message of a template file.

my ($template, $out) = ('share/glgrib/testdata/advection_850.grib', 'vortex');
my ($lat0, $lon0, $speed) = (47.0, -10.0, 40.0);
my $res = 0.0; # Grid spacing in degrees; 0 : that of the template

&GetOptions
(
  'template=s' => \$template,
  'out=s'      => \$out,
  'lat0=f'     => \$lat0,
  'lon0=f'     => \$lon0,
  'speed=f'    => \$speed,
  'res=f'      => \$res,
);

my $deg2rad = atan2 (1, 1) / 45;

sub gribGet
{
  my ($file, $key) = @_;
  my $value = `grib_get -w shortName=u -p $key $file`;
  chomp ($value);
  return $value;
}

my %g = map { ($_, &gribGet ($template, $_)) }
  qw (Ni Nj latitudeOfFirstGridPointInDegrees longitudeOfFirstGridPointInDegrees
      latitudeOfLastGridPointInDegrees longitudeOfLastGridPointInDegrees);

my $set = '';

if ($res > 0)
  {
    # Same domain, new spacing
    my $dlat = $g{latitudeOfFirstGridPointInDegrees} - $g{latitudeOfLastGridPointInDegrees};
    my $dlon = $g{longitudeOfLastGridPointInDegrees} - $g{longitudeOfFirstGridPointInDegrees};
    $g{Ni} = int (abs ($dlon) / $res + 0.5) + 1;
    $g{Nj} = int (abs ($dlat) / $res + 0.5) + 1;
    $set = "set Ni = $g{Ni};\nset Nj = $g{Nj};\n"
         . "set iDirectionIncrementInDegrees = $res;\nset jDirectionIncrementInDegrees = $res;\n";
  }

my @a = (cos ($lat0 * $deg2rad) * cos ($lon0 * $deg2rad),
         cos ($lat0 * $deg2rad) * sin ($lon0 * $deg2rad),
         sin ($lat0 * $deg2rad));

my (@u, @v);

for my $j (0 .. $g{Nj} - 1)
  {
    my $lat = $g{latitudeOfFirstGridPointInDegrees}
            + $j * ($g{latitudeOfLastGridPointInDegrees} - $g{latitudeOfFirstGridPointInDegrees}) / ($g{Nj} - 1);
    for my $i (0 .. $g{Ni} - 1)
      {
        my $lon = $g{longitudeOfFirstGridPointInDegrees}
                + $i * ($g{longitudeOfLastGridPointInDegrees} - $g{longitudeOfFirstGridPointInDegrees}) / ($g{Ni} - 1);
        my ($cf, $sf, $cl, $sl) = (cos ($lat * $deg2rad), sin ($lat * $deg2rad), cos ($lon * $deg2rad), sin ($lon * $deg2rad));
        my @r = ($cf * $cl, $cf * $sl, $sf);
        # Velocity : speed * (a x r)
        my @w = ($a[1] * $r[2] - $a[2] * $r[1], $a[2] * $r[0] - $a[0] * $r[2], $a[0] * $r[1] - $a[1] * $r[0]);
        my @e = (-$sl, $cl, 0.0);
        my @n = (-$sf * $cl, -$sf * $sl, $cf);
        push (@u, $speed * ($w[0] * $e[0] + $w[1] * $e[1] + $w[2] * $e[2]));
        push (@v, $speed * ($w[0] * $n[0] + $w[1] * $n[1] + $w[2] * $n[2]));
      }
  }

my $dir = &tempdir (CLEANUP => 1);

for my $f (['u', \@u], ['v', \@v])
  {
    my ($name, $values) = @$f;
    open (my $fh, '>', "$dir/$name.rules") or die ("Cannot write rules: $!");
    print $fh $set . "set values = {" . join (',', map { sprintf ('%.6f', $_) } @$values) . "};\nwrite;\n";
    close ($fh);
    system ('grib_copy', '-w', "shortName=$name", $template, "$dir/$name.grb") == 0 or die ("grib_copy failed");
    system ('grib_filter', '-o', "$out.$name.grb", "$dir/$name.rules", "$dir/$name.grb") == 0 or die ("grib_filter failed");
  }


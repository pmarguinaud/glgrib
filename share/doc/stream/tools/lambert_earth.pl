#!/usr/bin/env perl

use strict;
use warnings;
use Getopt::Long;
use File::Temp qw (tempdir);

# Convert grid-relative Lambert winds (U and V GRIB files) into Earth-relative winds,
# and set uvRelativeToGrid = 0. The angle of the grid x-axis from the East is
# -n (lon - LoV), with n = sin (Latin1) (tangent cone).
# With --sign -1 the rotation is done the wrong way (to check that it shows).

my ($u_file, $v_file, $out) = ('share/glgrib/testdata/aro2.5/S090WIND.U.PHYS.grb',
                               'share/glgrib/testdata/aro2.5/S090WIND.V.PHYS.grb', 'earth');
my $sign = 1;
my $flag_only = 0;

&GetOptions
(
  'u=s'       => \$u_file,
  'v=s'       => \$v_file,
  'out=s'     => \$out,
  'sign=i'    => \$sign,
  'flag-only' => \$flag_only,
);

my $deg2rad = atan2 (1, 1) / 45;

sub gribGet
{
  my ($file, $key) = @_;
  my $value = `grib_get -p $key $file`;
  chomp ($value);
  return $value;
}

sub gribData
{
  my ($file) = @_;
  my (@lon, @val);
  open (my $fh, '-|', 'grib_get_data', '-F', '%.10e', $file) or die ("Cannot run grib_get_data: $!");
  <$fh>;
  while (my $line = <$fh>)
    {
      my ($lat, $lon, $val) = split (' ', $line);
      push (@lon, $lon);
      push (@val, $val);
    }
  close ($fh);
  return (\@lon, \@val);
}

my $lov = &gribGet ($u_file, 'LoVInDegrees');
my $n = sin (&gribGet ($u_file, 'Latin1InDegrees') * $deg2rad);

my ($lon, $u) = &gribData ($u_file);
my (undef, $v) = &gribData ($v_file);

my (@ue, @ve);

for my $i (0 .. $#$u)
  {
    my $dl = $lon->[$i] - $lov;
    $dl -= 360 while ($dl > 180);
    $dl += 360 while ($dl < -180);
    my $alpha = $flag_only ? 0 : - $sign * $n * $dl * $deg2rad;
    my ($c, $s) = (cos ($alpha), sin ($alpha));
    # Earth-relative = rotation of the grid-relative vector by alpha
    push (@ue, $c * $u->[$i] - $s * $v->[$i]);
    push (@ve, $s * $u->[$i] + $c * $v->[$i]);
  }

my $dir = &tempdir (CLEANUP => 1);

for my $f (['U', $u_file, \@ue], ['V', $v_file, \@ve])
  {
    my ($name, $file, $values) = @$f;
    open (my $fh, '>', "$dir/$name.rules") or die ("Cannot write rules: $!");
    print $fh "set uvRelativeToGrid = 0;\nset values = {" . join (',', map { sprintf ('%.6f', $_) } @$values) . "};\nwrite;\n";
    close ($fh);
    system ('grib_filter', '-o', "$out.$name.grb", "$dir/$name.rules", $file) == 0 or die ("grib_filter failed");
  }


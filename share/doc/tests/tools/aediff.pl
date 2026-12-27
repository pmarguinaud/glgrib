#!/usr/bin/env perl

use strict;
use warnings;
use File::Basename qw (basename);

# Compare two directories of rendered tests (DIR/<test>/TEST_*.png, as
# written by renderall.sh, or share/doc/glgrib/samples).
# Usage: aediff.pl DIR1 DIR2 [TEST...]
# One line per test: name, frames in DIR1, frames in DIR2, frames that
# differ, AE summed over the frames, largest AE of one frame, pixels of
# one frame. Tests missing on one side are printed with "missing".

my ($d1, $d2, @t) = @ARGV;

die ("Usage: $0 DIR1 DIR2 [TEST...]\n") unless ($d1 && $d2);

sub ae
{
  my ($a, $b) = @_;
  my $pid = open (my $fh, '-|') // die ("Cannot fork: $!");
  unless ($pid)
    {
      open (STDERR, '>&STDOUT');
      exec ('compare', '-metric', 'AE', $a, $b, 'null:') or die ("Cannot exec compare: $!");
    }
  local $/;
  my $txt = <$fh> // '';
  close ($fh);
  return ($txt =~ m/^(\d+)\s*$/o) ? $1 : -1;
}

sub pixels
{
  my ($f) = @_;
  my $s = `identify -format '%w %h' '$f'`;
  my ($w, $h) = split (m/\s+/o, $s);
  return $w * $h;
}

@t = map { &basename ($_) } grep { -d $_ } glob ("$d1/*") unless (@t);

for my $t (@t)
  {
    unless ((-d "$d1/$t") && (-d "$d2/$t"))
      {
        print "$t missing\n";
        next;
      }
    my @f1 = map { &basename ($_) } glob ("$d1/$t/TEST_*.png");
    my @f2 = map { &basename ($_) } glob ("$d2/$t/TEST_*.png");
    my ($nf, $tot, $max) = (0, 0, 0);
    for my $f (@f1)
      {
        next unless (-f "$d2/$t/$f");
        my $ae = &ae ("$d1/$t/$f", "$d2/$t/$f");
        next if ($ae == 0);
        $nf++;
        if ($ae < 0)
          {
            $max = -1;
            next;
          }
        $tot += $ae;
        $max = $ae if (($max >= 0) && ($ae > $max));
      }
    my $pix = @f1 ? &pixels ("$d1/$t/$f1[0]") : 0;
    printf ("%-22s %3d %3d %3d %10d %9d %8d\n", $t, scalar (@f1), scalar (@f2), $nf, $tot, $max, $pix);
  }

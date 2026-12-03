#!/usr/bin/env perl

use strict;
use warnings;
use FindBin qw ($Bin);
use Getopt::Long;
use Text::ParseWords qw (shellwords);
use File::Path qw (make_path);

# Run the stream test cases of scripts/runtest.pl with the current algorithm and with
# evenly-spaced streamlines, and make side-by-side images.
# Statistics are printed when glgrib is built with the STREAMSTATS output (temporary).

my $top = "$Bin/../../../..";
my $out = 'compare';
my $even = '';
my $tests = 'stream_t1198c22,stream_glob025,stream_eurat01,stream_lambert,latlonstream';

&GetOptions
(
  'out=s'   => \$out,
  'even=s'  => \$even,
  'tests=s' => \$tests,
);

sub testArgs
{
  my ($name) = @_;
  open (my $fh, '<', "$top/scripts/runtest.pl") or die ("Cannot open runtest.pl: $!");
  while (my $line = <$fh>)
    {
      next unless ($line =~ m/\b\Q$name\E\s+=>\s+'(.*)',\s*$/);
      (my $args = $1) =~ s/\\'/'/g;
      return [&shellwords ($args)];
    }
  die ("Unknown test $name");
}

sub run
{
  my ($args, $png) = @_;
  my @cmd = ("$top/bin/glgrib-egl", @$args, '--render.offscreen.on', '--render.offscreen.format', $png);
  s/%N/0000/ for (my $file = $png);
  unlink ($file);
  open (my $fh, '-|', @cmd) or die ("Cannot run glgrib: $!");
  my %stats;
  while (my $line = <$fh>)
    {
      next unless ($line =~ m/^STREAMSTATS (.*)/);
      %stats = map { split (m/=/, $_) } split (m/\s+/, $1);
    }
  close ($fh);
  -f $file or die ("No image for @cmd\n");
  return ($file, \%stats);
}

&make_path ($out);

chdir ($top) or die ("Cannot chdir to $top: $!");

my $fmt = "%-16s %8s %10s %8s   %8s %10s %8s\n";

printf ($fmt, 'test', 'lines', 'points', 'time', 'lines', 'points', 'time');

for my $name (split (m/,/, $tests))
  {
    my $args = &testArgs ($name);
    my ($old, $sold) = &run ($args, "$out/$name-old_%N.png");
    my ($new, $snew) = &run ([@$args, '--field[0].stream.even.on', &shellwords ($even)], "$out/$name-even_%N.png");

    my @row = ($name, map { $_ // '-' } (@{$sold}{qw (lines points t_lines)}, @{$snew}{qw (lines points t_lines)}));
    printf ($fmt, @row);

    system ('montage', '-label', 'current', $old, '-label', 'evenly-spaced', $new,
            '-tile', '2x1', '-geometry', '+6+6', '-pointsize', '28', "$out/$name.png") == 0
      or die ("montage failed");
  }


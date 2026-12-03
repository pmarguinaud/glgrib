#!/usr/bin/env perl

use strict;
use warnings;
use FindBin qw ($Bin);
use Getopt::Long;
use Text::ParseWords qw (shellwords);
use File::Path qw (make_path);

# Run the stream test cases of scripts/runtest.pl with several variants of the options
# (by default : the current algorithm and evenly-spaced streamlines), and make side-by-side images.
# Statistics are printed when glgrib is built with the STREAMSTATS output (temporary).

my $top = "$Bin/../../../..";
my $out = 'compare';
my @variant;
my $tests = 'stream_t1198c22,stream_glob025,stream_eurat01,stream_lambert,latlonstream';

&GetOptions
(
  'out=s'   => \$out,
  'variant=s' => \@variant,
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

# Variant : label=options
@variant = ('current=', 'evenly-spaced=--field[0].stream.even.on') unless (@variant);
@variant = map { [split (m/=/, $_, 2)] } @variant;

&make_path ($out);

chdir ($top) or die ("Cannot chdir to $top: $!");

printf ("%-16s", 'test');
printf (" | %-28s", $_->[0]) for (@variant);
print "\n";

for my $name (split (m/,/, $tests))
  {
    my $args = &testArgs ($name);
    my @image;
    printf ("%-16s", $name);
    for my $v (@variant)
      {
        my ($label, $opts) = @$v;
        (my $tag = $label) =~ s/\W+/-/g;
        my ($file, $stats) = &run ([@$args, &shellwords ($opts)], "$out/$name-${tag}_%N.png");
        printf (" | %7s %9s %10s", map { $_ // '-' } @{$stats}{qw (lines points t_lines)});
        push (@image, '-label', $label, $file);
      }
    print "\n";

    my $tile = @variant == 4 ? '2x2' : scalar (@variant) . 'x1';
    system ('montage', @image, '-tile', $tile, '-geometry', '+6+6', '-pointsize', '28', "$out/$name.png") == 0
      or die ("montage failed");
  }


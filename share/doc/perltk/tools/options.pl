#!/usr/bin/env perl

# Options seen by glgrib-tk: types of the JSON of glgrib, Tk class of each type,
# blocks of the main window. Run with the Perl module and the Tk modules of the tree:
#   perl -I$T/src/perl5/glfw/blib/lib -I$T/src/perl5/glfw/blib/arch -I$T/src/glGribTk/lib options.pl

use strict;
use warnings;
use JSON;
use Tk;
use Tk::glGrib;
use glGrib::glfw;

'glGrib::glfw'->start ('--render.offscreen.on');

my $list = &decode_json (scalar ('glGrib::glfw'->json ('+base', '--')));

my (%count, %example);

for my $opt (@$list)
  {
    my ($name, $type) = @$opt;
    $count{$type}++;
    $example{$type} //= $name;
  }

printf ("%-24s %5s  %-32s %s\n", 'TYPE', 'COUNT', 'TK CLASS', 'EXAMPLE');

for my $type (sort (keys (%count)))
  {
    (my $t = $type) =~ s/[^A-Z]//go;
    my $class = &Tk::glGrib::exists ("Tk::glGrib$t") ? "Tk::glGrib$t" : 'NONE';
    $class = '(block)' if ($type eq 'BLOCK');
    printf ("%-24s %5d  %-32s %s\n", $type, $count{$type}, $class, $example{$type});
  }

printf ("options: %d\n", scalar (@$list));

my $tree = &Tk::glGrib::json2tree ($list);
my @top = map { $tree->[2 * $_] } (0 .. (scalar (@$tree) / 2) - 1);

printf ("main window buttons: %d (+ Select, Quit)\n%s\n", scalar (@top), join (' ', @top));

# Options (not blocks) per panel
my %panel;
for my $opt (@$list)
  {
    next if ($opt->[1] eq 'BLOCK');
    my ($top) = ($opt->[0] =~ m/^--([^.]+)/o);
    $panel{$top}++;
  }
print join (' ', map { "$_=$panel{$_}" } @top), "\n";

'glGrib::glfw'->stop ();

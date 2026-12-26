#!/usr/bin/env perl

# Checks of KD2 for the Perl modules glGrib::shell and glGrib::glfw (deprecated alias),
# offscreen; one line per check: "ok     WHAT" or "FAILED WHAT : details".
#   perl -I.../blib/lib -I.../blib/arch kd2.pl

use strict;
use warnings;
use utf8;
use glGrib::shell;
use glGrib::glfw;

binmode (STDOUT, ':encoding(UTF-8)');

sub check
{
  my ($what, $ok, $details) = @_;
  if ($ok)
    {
      print "ok     $what\n";
    }
  else
    {
      print "FAILED $what : " . ($details // '') . "\n";
    }
}

'glGrib::shell'->start ('--render.offscreen.on');

# The commands of the table of glgrib (help without argument lists them)
my $help = 'glGrib::shell'->help ();
my @cmd = map { /^  (\w+)/ ? ($1) : () } split (m/\n/o, $help);
my @missing = grep { ! 'glGrib::shell'->can ($_) } (@cmd, 'start', 'stop');
&check ('KD2 Perl: every shell command is a method of glGrib::shell (' . scalar (@cmd) . ' commands)', 
        (scalar (@cmd) >= 14) && (! @missing), "missing: @missing");
&check ('KD2 Perl: commands () lists the commands, start and stop', 
        join (' ', sort (@cmd, 'start', 'stop')) eq join (' ', 'glGrib::shell'->commands ()), 
        join (' ', 'glGrib::shell'->commands ()));
&check ('KD2 Perl: help returns the text', ($help =~ m/^Commands/o) && ($help =~ m/\n.*\n/o), $help);

my @json = 'glGrib::shell'->json ('--view.fov', '--grid');
&check ('KD2 Perl: json returns decoded data, one per prefix', 
        (scalar (@json) == 2) && (ref ($json[0]) eq 'ARRAY') && ($json[0][0][0] eq '--view.fov'), 
        scalar (@json) . ' ' . ref ($json[0]));

my $ok = eval { 'glGrib::shell'->set ('--view.fov', '12'); 1 };
my @get = 'glGrib::shell'->get ('--view.fov');
&check ('KD2 Perl: set of a good value works', $ok && ("@get" eq '--view.fov 12'), "$@ @get");

eval { 'glGrib::shell'->set ('--view.fov', 'abc') };
&check ('KD2 Perl: set of a bad value dies with the message of glgrib', 
        $@ eq "Option --view.fov : `abc' is not a valid ANGLE (not a number, or out of the range of floats)\n", $@);
@get = 'glGrib::shell'->get ('--view.fov');
&check ('KD2 Perl: nothing changed after a refused set', "@get" eq '--view.fov 12', "@get");

eval { 'glGrib::shell'->goto ('max') };
&check ('KD2 Perl: other errors die with the message of glgrib', $@ eq "goto: no field\n", $@);

my $title = 'Température à 850 hPa, 3°C';
'glGrib::shell'->set ('--scene.title.on', '--scene.title.text', $title);
@get = 'glGrib::shell'->get ('--scene.title.text');
&check ('KD2 Perl: UTF-8 round trip of a title with set/get', 
        (scalar (@get) == 2) && ($get[1] eq $title) && utf8::is_utf8 ($get[1]), "@get");
my ($j) = 'glGrib::shell'->json ('--scene.title.text');
&check ('KD2 Perl: UTF-8 in json', $j->[0][3] eq $title, $j->[0][3]);

# The alias : former behaviour
my @r = 'glGrib::glfw'->set ('--view.fov', 'abc');
&check ('KD2 Perl alias: glGrib::glfw set returns the message', 
        (scalar (@r) == 1) && ($r[0] =~ m/^Option --view\.fov : `abc'/o), "@r");
@r = 'glGrib::glfw'->set ('--view.fov', '13');
&check ('KD2 Perl alias: glGrib::glfw set returns nothing when accepted', scalar (@r) == 0, "@r");
@r = 'glGrib::glfw'->json ('--view.fov');
&check ('KD2 Perl alias: glGrib::glfw json returns a string', 
        (scalar (@r) == 1) && (! ref ($r[0])) && ($r[0] =~ m/^\[\["--view.fov"/o), "@r");
@r = 'glGrib::glfw'->get ('--scene.title.text');
&check ('KD2 Perl alias: glGrib::glfw returns bytes', 
        (! utf8::is_utf8 ($r[1])) && ($r[1] eq do { my $t = $title; utf8::encode ($t); $t }), $r[1]);
my @method = grep { 'glGrib::glfw'->can ($_) } qw (start stop set get json snapshot window clone list resolve help sleep close clear goto pick);
&check ('KD2 Perl alias: glGrib::glfw keeps the former methods only', 
        "@method" eq 'start stop set get json snapshot window clone list resolve', "@method");

'glGrib::shell'->stop ();

#!/usr/bin/env perl

# Drives glgrib-tk from inside: builds the main window of glgrib-tk, then runs a list of steps
# with Tk's 'after', between which the Tk event loop runs as in glgrib-tk. Each step opens a
# panel, changes values through the widgets, presses Apply..., then the glgrib window is saved
# with the shell command snapshot and the screen of Xvfb with import.
#
#   tkdrive.pl OUTDIR SCENARIO [glgrib options]
#
# SCENARIO: panels (open the 38 panels), values (change values of each type), errors (wrong
# values, missing file, closed glgrib window), quit (Quit button), clicks (real clicks with
# xdotool).
# Run with -I for glGrib::glfw and Tk::glGrib*, DISPLAY on a private Xvfb (see run.sh).

use strict;
use warnings;
use Time::HiRes qw (time sleep);
use JSON;
use Tk;
use Tk::glGribMainWindow;

my ($out, $scenario, @opts) = @ARGV;

-d $out or mkdir ($out) or die ("Cannot create $out: $!");

my $log = 'FileHandle'->new (">$out/log.txt") or die ("Cannot open $out/log.txt: $!");
$log->autoflush (1);

my ($mw, @steps, $nstep);

sub logMsg
{
  my $msg = join ('', @_);
  $log->print ("$msg\n");
  print STDERR "tkdrive: $msg\n";
}

# Tk errors in callbacks (bindings, after)
sub Tk::Error
{
  my ($w, $error, @where) = @_;
  chomp ($error);
  &logMsg ("TK ERROR: $error");
}

sub shot
{
  my ($name) = @_;
  my $t0 = time ();
  my @r = eval { 'glGrib::glfw'->snapshot ("$out/$name.glgrib.png") };
  &logMsg ("snapshot $name: " . ($@ ? "ERROR $@" : sprintf ('%.2f s', time () - $t0)));
  system ("import -window root $out/$name.screen.png");
}

sub get
{
  my $opt = shift;
  my @r = eval { 'glGrib::glfw'->get ($opt) };
  return $@ ? "ERROR $@" : join (' ', @r);
}

sub widget
{
  my $opt = shift;
  my $w = &Tk::glGrib::getWidgetByOption ($opt);
  &logMsg ("no widget for $opt") unless ($w);
  return $w;
}

sub panel
{
  my $name = shift;
  my $t0 = time ();
  $mw->createPanel ($name);
  my $p = $mw->{glGrib}{panels}{$name};
  $p->geometry ('+820+0');
  $p->update ();
  &logMsg (sprintf ("panel %s: %.2f s, requested %dx%d", $name, time () - $t0, $p->reqwidth (), $p->reqheight ()));
  return $p;
}

# Run a step inside eval, then the next one after $delay ms
sub step
{
  my ($name, $code, $delay) = @_;
  push (@steps, [$name, $code, $delay // 1500]);
}

sub next_
{
  my $s = shift (@steps);
  unless ($s)
    {
      &logMsg ('end of steps');
      $mw->quit () if ($scenario =~ m/^(panels|values|lists|field|leak|pickers|format)$/o);
      return;
    }
  my ($name, $code, $delay) = @$s;
  $nstep++;
  &logMsg ("--- step $nstep $name");
  my $t0 = time ();
  eval { $code->() };
  # exit called by the GUI (Quit) : Tk's exit is a die, let it go
  if ($@ =~ m/^_TK_EXIT_\((\d+)\)/o)
    {
      &logMsg ("exit $1");
      die ($@);
    }
  &logMsg ("STEP ERROR $name: $@") if ($@);
  &logMsg (sprintf ("step %s: %.2f s", $name, time () - $t0));
  $mw->after ($delay, \&next_);
}

sub click
{
  my ($w) = @_;
  $w->update ();
  my ($x, $y) = ($w->rootx () + int ($w->width () / 2), $w->rooty () + int ($w->height () / 2));
  &logMsg ("click at $x,$y on " . ($w->can ('cget') ? (eval { $w->cget ('-text') } // ref ($w)) : ref ($w)));
  system ("xdotool mousemove $x $y click 1");
}

# State of the tabs of a Field panel, and the choices of its type
sub tabs
{
  my ($p) = @_;
  my $n = $p->{glGrib}{notebook} or return &logMsg ('tabs: no notebook, class ' . ref ($p));
  &logMsg ('tabs: ' . join (' ', map { "$_=" . $n->pagecget ($_, '-state') } ('general', @Tk::glGribField::TYPE)));
  my $w = &widget ('--field[0].type');
  &logMsg ('types: ' . join (' ', map { $_->cget ('-value') } grep { $_->isa ('Tk::Radiobutton') } $w->children ()));
}

# All the toplevel windows
sub toplevels
{
  my @w = &Tk::MainWindow::Existing ();
  my @top;
  while (my $w = shift (@w))
    {
      push (@top, $w) if ($w->isa ('Tk::Toplevel'));
      push (@w, $w->children ());
    }
  return @top;
}

# A dialog waits in a nested event loop : find it from a timer, log its text, save the screen, press a button
sub answer
{
  my ($button, $shot) = @_;
  $mw->after (2500, sub
    {
      my ($d) = grep { $_->isa ('Tk::Dialog') && $_->ismapped () } &toplevels ();
      unless ($d)
        {
          &logMsg ('no dialog');
          return;
        }
      (my $text = $d->Subwidget ('message')->cget ('-text')) =~ s/\n+/ /go;
      &logMsg ("DIALOG: $text [" . join (' ', map { $_->cget ('-text') } grep { $_->isa ('Tk::Button') } &descendants ($d)) . "] -> $button");
      if ($shot)
        {
          $d->update ();
          system ("import -window root $out/$shot.screen.png");
        }
      $d->Subwidget ("B_$button")->invoke ();
    });
}

sub descendants
{
  my @w = @_;
  my @d;
  while (my $w = shift (@w))
    {
      push (@d, $w);
      push (@w, $w->children ());
    }
  return @d;
}

# Escape in the glgrib window : closes it
sub escape
{
  system ('xdotool search --name "Window #[0-9]+" windowactivate --sync key Escape 2>&1');
  system ('xdotool search --name "Window #[0-9]+" key --window %1 Escape 2>&1');
}

sub findButton
{
  my ($top, $text) = @_;
  my @w = ($top);
  while (my $w = shift (@w))
    {
      return $w if ($w->isa ('Tk::Button') && ((eval { $w->cget ('-text') } // '') eq $text));
      push (@w, $w->children ());
    }
  return;
}

my $T = $ENV{GLGRIB_PREFIX};
my $testdata = "$T/share/glgrib/testdata";

if ($scenario eq 'panels')
  {
    my @names;
    &step ('names', sub { my @b = @{ $mw->{glGrib}{base} }; @names = map { $b[2 * $_] } (0 .. $#b / 2);
                          &logMsg ('buttons: ' . join (' ', @names)); &shot ('00_main'); }, 500);
    for my $i (0 .. 37)
      {
        &step ("open$i", sub
          {
            my $name = $names[$i];
            my $p = &panel ($name);
            (my $n = $name) =~ s/\W//go;
            &shot (sprintf ('p%02d_%s', $i, $n)) if ($name =~ m/^(field\[0\]|geopoints\[0\]|grid|view|scene|colorbar|render|review|landscape)$/o);
            my $t0 = time ();
            $p->Apply ();
            &logMsg (sprintf ("apply without change %s: %.2f s", $name, time () - $t0));
            $p->destroy ();
          }, 300);
      }
  }
elsif ($scenario eq 'values')
  {
    my $p;
    &step ('start', sub { &shot ('v00_start'); });
    &step ('grid BOOLEAN COLOR INTEGER FLOAT', sub
      {
        $p = &panel ('grid');
        &widget ('--grid.on')->set (1);
        &widget ('--grid.color')->set ('#ff0000ff');
        &widget ('--grid.resolution')->set (6);
        &widget ('--grid.scale')->set (1.02);
        $p->Apply ();
        &logMsg ('get --grid.on --grid.color --grid.resolution --grid.scale: ', &get ('--grid.on'), ' ',
                 &get ('--grid.color'), ' ', &get ('--grid.resolution'), ' ', &get ('--grid.scale'));
      });
    &step ('grid shot', sub { &shot ('v01_grid'); $p->destroy (); });
    &step ('view PROJECTION FLOAT ANGLE', sub
      {
        $p = &panel ('view');
        &widget ('--view.projection')->set ('LATLON');
        &widget ('--view.fov')->set (12);
        &widget ('--view.lon')->set (20);
        $p->Apply ();
        &logMsg ('get: ', &get ('--view.projection'), ' ', &get ('--view.fov'), ' ', &get ('--view.lon'));
      });
    &step ('view shot', sub { &shot ('v02_view'); });
    &step ('view TRANSFORMATION back to XYZ', sub
      {
        &widget ('--view.projection')->set ('XYZ');
        &widget ('--view.fov')->set (20);
        &widget ('--view.lon')->set (0);
        $p->Apply ();
        $p->destroy ();
      });
    &step ('field[0] PALETTE-NAME colorbar', sub
      {
        $p = &panel ('field[0]');
        &widget ('--field[0].palette.name')->set ('Blues');
        $p->Apply ();
        &logMsg ('get: ', &get ('--field[0].palette.name'));
        my $c = &panel ('colorbar');
        &widget ('--colorbar.on')->set (1);
        $c->Apply ();
        &logMsg ('get: ', &get ('--colorbar.on'));
        $c->destroy ();
      });
    &step ('field[0] shot', sub { &shot ('v03_palette'); });
    &step ('field[0] FIELD-TYPE CONTOUR FLOAT-LIST', sub
      {
        &widget ('--field[0].type')->set ('CONTOUR');
        &widget ('--field[0].contour.levels')->set ([0, 500, 1000, 2000, 3000, 4000]);
        $p->Apply ();
        &logMsg ('get: ', &get ('--field[0].type'), ' | ', &get ('--field[0].contour.levels'));
      }, 3000);
    &step ('contour shot', sub { &shot ('v04_contour'); });
    &step ('field[0] back to SCALAR', sub
      {
        &widget ('--field[0].type')->set ('SCALAR');
        $p->Apply ();
        &logMsg ('get: ', &get ('--field[0].type'));
      }, 3000);
    &step ('field[0] type PARTICLE (not in the GUI list)', sub
      {
        &widget ('--field[0].type')->set ('PARTICLE');
      });
    &step ('field[0] shot tabs', sub { &shot ('v05_particle_tab'); $p->destroy (); });
    &step ('field[1] FIELD-REF-LIST', sub
      {
        $p = &panel ('field[1]');
        &widget ('--field[1].path')->set (["$testdata/t1798/SURFNEBUL.TOTALE.grb"]);
        &widget ('--field[1].palette.name')->set ('Greys');
        $p->Apply ();
        &logMsg ('get: ', &get ('--field[1].path'));
      }, 4000);
    &step ('field[1] shot', sub { &shot ('v06_field1'); });
    &step ('field[1] Text button', sub
      {
        $p->Text_ ();
      });
    &step ('field[1] Text shot', sub { &shot ('v07_text'); });
    &step ('field[1] Clear', sub
      {
        $p->Clear ();
        &logMsg ('widget after Clear: ', join (' ', @{ ${ &widget ('--field[1].path')->{glGrib}{opts} }[3] // [] }));
        $p->Apply ();
        &logMsg ('get after Clear+Apply: ', &get ('--field[1].path'));
      }, 3000);
    &step ('field[1] Clear shot', sub { &shot ('v08_clear'); });
    &step ('scene STRING DATE', sub
      {
        $p = &panel ('scene');
        &widget ('--scene.title.on')->set (1);
        &widget ('--scene.title.text')->set ('Perl/Tk');
        $p->Apply ();
        &logMsg ('get: ', &get ('--scene.title.text'));
      });
    &step ('scene shot', sub { &shot ('v09_title'); $p->destroy (); });
    &step ('render (cannot change)', sub
      {
        $p = &panel ('render');
        &widget ('--render.width')->set (400);
        $p->Apply ();
        &logMsg ('get: ', &get ('--render.width'));
        $p->destroy ();
      });
    &step ('select menu', sub
      {
        $mw->select ();
      }, 800);
    &step ('select shot', sub { &shot ('v10_select'); $mw->selectPost (0); });
  }
elsif ($scenario eq 'errors')
  {
    my $p;
    &step ('bad float', sub
      {
        $p = &panel ('view');
        &answer ('OK', 'e00_dialog');
        &widget ('--view.fov')->set ('abc');
        $p->Apply ();
        &logMsg ('get --view.fov: ', &get ('--view.fov'), ' widget: ', ${ &widget ('--view.fov')->getVariable () });
      }, 3000);
    &step ('bad float shot', sub { &shot ('e01_badfloat'); $p->destroy (); });
    &step ('bad float and a good change in the same Apply', sub
      {
        $p = &panel ('grid');
        &answer ('OK');
        &widget ('--grid.on')->set (1);
        &widget ('--grid.resolution')->set ('x');
        $p->Apply ();
        &logMsg ('get: ', &get ('--grid.on'), ' ', &get ('--grid.resolution'), ' widgets: ', &widget ('--grid.on')->getValue (), ' ',
                 ${ &widget ('--grid.resolution')->getVariable () });
        $p->destroy ();
      }, 3000);
    &step ('missing file', sub
      {
        $p = &panel ('field[1]');
        &widget ('--field[1].path')->set (['/nonexistent.grb']);
        $p->Apply ();
        &logMsg ('get: ', &get ('--field[1].path'));
      }, 3000);
    &step ('missing file shot', sub { &shot ('e02_missing'); $p->destroy (); });
    &step ('palette not in the database', sub
      {
        $p = &panel ('field[0]');
        &answer ('OK');
        &widget ('--field[0].palette.name')->set ('nopalette');
        $p->Apply ();
        &logMsg ('get: ', &get ('--field[0].palette.name'), ' widget: ', ${ &widget ('--field[0].palette.name')->getVariable () });
        $p->destroy ();
      }, 3000);
    &step ('wrong option in the Text window', sub
      {
        $p = &panel ('grid');
        &answer ('OK');
        $p->Text_ ();
        my ($t) = grep { $_->isa ('Tk::glGribTextOptions') } &toplevels ();
        $t->{text}->Contents ("--grid.on --grid.nosuch 1\n");
        $t->Apply ();
        &logMsg ('get: ', &get ('--grid.on'));
        $t->destroy ();
        $p->destroy ();
      }, 3000);
    &step ('Escape in the glgrib window', \&escape, 3000);
    &step ('after Escape: open a panel, Restart', sub
      {
        &answer ('Restart', 'e03_closed');
        $mw->createPanel ('grid');
        &logMsg ('windows after Restart: ', join (' ', eval { 'glGrib::glfw'->window () }));
      }, 4000);
    &step ('after Restart: grid on', sub
      {
        $p = &panel ('grid');
        &widget ('--grid.on')->set (1);
        $p->Apply ();
        &logMsg ('get: ', &get ('--grid.on'));
      }, 2000);
    &step ('after Restart shot', sub { &shot ('e04_restart'); });
    &step ('Escape again', \&escape, 3000);
    &step ('after Escape: Apply, Quit', sub
      {
        &answer ('Quit');
        &widget ('--grid.on')->set (0);
        $p->Apply ();
        &logMsg ('still running after Quit');
      }, 3000);
    &step ('quit', sub { $mw->quit (); });
  }
elsif ($scenario eq 'lists')
  {
    my ($p, $q);
    &step ('missing file typed in the path list', sub
      {
        $p = &panel ('field[1]');
        my $w = &widget ('--field[1].path');
        $w->append ();
        $w->{glGrib}{opts}[3][0] = '/nonexistent.grb';
        $p->Apply ();
        &logMsg ('get: ', &get ('--field[1].path'));
      }, 3000);
    &step ('missing file shot', sub { &shot ('l01_missing'); });
    &step ('existing file typed in the path list', sub
      {
        my $w = &widget ('--field[1].path');
        $w->{glGrib}{opts}[3][0] = "$testdata/t1798/SURFNEBUL.TOTALE.grb";
        $p->Apply ();
        &logMsg ('get: ', &get ('--field[1].path'));
      }, 4000);
    &step ('existing file shot', sub { &shot ('l02_field1'); });
    &step ('list changed by Text, then Reload', sub
      {
        $q = &panel ('field[0]');
        'glGrib::glfw'->set ('--field[0].palette.values', 0, 1000, 2000, 4000, 8000);
        $q->Reload ();
        my $w = &widget ('--field[0].palette.values');
        &logMsg ('widget after Reload: [' . join ('|', @{ $w->{glGrib}{opts}[3] }) . ']');
      });
    &step ('then another change and Apply', sub
      {
        &widget ('--field[0].palette.name')->set ('Greens');
        $q->Apply ();
        &logMsg ('get: ', &get ('--field[0].palette.name'), ' | ', &get ('--field[0].palette.values'));
      }, 3000);
    &step ('lost change shot', sub { &shot ('l03_lost'); });
  }
elsif ($scenario eq 'field')
  {
    my $p;
    &step ('open field[0]', sub { $p = &panel ('field[0]'); &logMsg ('class ' . ref ($p)); }, 1000);
    &step ('field[0] shot', sub { &shot ('f01_notebook'); });
    &step ('type CONTOUR', sub
      {
        &widget ('--field[0].type')->set ('CONTOUR');
        &widget ('--field[0].contour.levels')->append () for (1 .. 3);
        @{ &widget ('--field[0].contour.levels')->{glGrib}{opts}[3] } = (1000, 2000, 4000);
        $p->Apply ();
        &logMsg ('get: ', &get ('--field[0].type'), ' | ', &get ('--field[0].contour.levels'));
      }, 3000);
    &step ('contour shot', sub { $p->{glGrib}{notebook}->raise ('contour'); $p->update (); &shot ('f02_contour'); });
    &step ('type PARTICLE', sub { &widget ('--field[0].type')->set ('PARTICLE'); &tabs ($p); });
    &step ('particle shot', sub { &shot ('f03_particle'); });
    &step ('type VERTICAL', sub { &widget ('--field[0].type')->set ('VERTICAL'); &tabs ($p); });
  }
elsif ($scenario eq 'format')
  {
    # An option type unknown to the GUI (FORMAT of palette-fixes) : a string entry
    my $p;
    &step ('colorbar panel', sub
      {
        $p = &panel ('colorbar');
        my $w = &widget ('--colorbar.format');
        &logMsg ('colorbar.format widget: ' . ($w ? ref ($w) : 'none'));
        &widget ('--colorbar.on')->set (1);
        $w->set ('%.1f') if ($w);
        $p->Apply ();
        &logMsg ('get: ', &get ('--colorbar.on'), ' ', &get ('--colorbar.format'));
      }, 2000);
    &step ('colorbar shot', sub
      {
        # The format is at the bottom of the panel
        $_->yview (moveto => 1) for (grep { $_->can ('yview') } &descendants ($p));
        $p->update ();
        &shot ('t01_format');
      });
  }
elsif ($scenario eq 'leak')
  {
    my $rss = sub { my $s = do { local $/; my $fh = 'FileHandle'->new ("</proc/$$/status"); <$fh> }; 
                    my ($r) = ($s =~ m/VmRSS:\s+(\d+)/o); my ($t) = ($s =~ m/Threads:\s+(\d+)/o); return "rss $r kB, threads $t"; };
    &step ('timings', sub
      {
        for my $cmd (['json', '--grid.'], ['json', '--field[0].'], ['get', '--grid.on'], ['set'], ['set', '--grid.off'], ['json', '+base', '--'])
          {
            my ($m, @a) = @$cmd;
            my $t0 = time ();
            my @r = 'glGrib::glfw'->$m (@a) for (1 .. 5);
            &logMsg (sprintf ("%s %s: %.3f s per call", $m, join (' ', @a), (time () - $t0) / 5));
          }
      });
    for my $i (1 .. 20)
      {
        &step ("open/close field[0] $i", sub
          {
            my $p = &panel ('field[0]');
            $p->destroy ();
            &logMsg ($rss->()) if (($i == 1) || ($i % 5 == 0));
          }, 200);
      }
  }
elsif ($scenario eq 'wmclose')
  {
    # What the window manager does when the user closes the main window: destroy it
    &step ('destroy the main window', sub { $mw->destroy (); });
  }
elsif ($scenario eq 'pickers')
  {
    my $p;
    # A picker waits in a nested event loop (waitVariable): find it from a timer and answer it
    my $answer = sub
      {
        my ($class, $name, $code) = @_;
        $mw->after (8000, sub
          {
            my ($top) = grep { $_->isa ($class) } ($mw->children (), &Tk::MainWindow::Existing ());
            unless ($top)
              {
                &logMsg ("no $class");
                return;
              }
            $top->geometry ('+820+450');
            $top->update ();
            &shot ($name);
            $code->($top);
          });
      };
    &step ('palette picker', sub
      {
        $p = &panel ('field[0]');
        $answer->('Tk::glGribPalettePickerDB', 'k01_palette', sub { $_[0]{palette} = 'Reds'; });
        &widget ('--field[0].palette.name')->choosePalette ();
        &logMsg ('palette widget: ', ${ &widget ('--field[0].palette.name')->getVariable () });
        $p->Apply ();
        &logMsg ('get: ', &get ('--field[0].palette.name'));
      }, 2000);
    &step ('colour picker', sub
      {
        my $g = &panel ('grid');
        &widget ('--grid.on')->set (1);
        $answer->('Tk::glGribColorPicker', 'k02_colour', sub { @{$_[0]}{qw (r g b)} = (255, 255, 0); $_[0]->setColorRGB (); $_[0]{done}++; });
        &widget ('--grid.color')->chooseRGB (0);
        &logMsg ('colour widget: ', ${ &widget ('--grid.color')->{variable} });
        $answer->('Tk::glGribColorPicker', 'k03_colour_bg', sub { $_[0]{done}++; });
        &widget ('--grid.labels.font.color.background')->chooseRGB (0);
        &logMsg ('background widget (was #00000000): ', ${ &widget ('--grid.labels.font.color.background')->{variable} });
        $g->Apply ();
        &logMsg ('get: ', &get ('--grid.color'), ' ', &get ('--grid.labels.font.color.background'));
      }, 2000);
    &step ('colour shot', sub { &shot ('k04_after'); });
    &step ('colour picker: alpha', sub
      {
        my $g = &panel ('grid');
        $answer->('Tk::glGribColorPicker', 'k05_alpha', sub { $_[0]{a} = 128; $_[0]{done}++; });
        &widget ('--grid.color')->chooseRGB (0);
        &logMsg ('colour widget with alpha 128: ', ${ &widget ('--grid.color')->{variable} });
        $g->Apply ();
        &logMsg ('get: ', &get ('--grid.color'));
        &widget ('--grid.color')->set ('#00FF00FF');
        &logMsg ('button of #00FF00FF: ', &widget ('--grid.color')->{button}->cget ('-background'));
      }, 2000);
  }
elsif ($scenario eq 'clicks')
  {
    my ($p, $main);
    &step ('click Grid', sub { $main = $mw; &click (&findButton ($mw, 'Grid')); }, 2000);
    &step ('click on', sub
      {
        $p = $mw->{glGrib}{panels}{grid};
        &logMsg ('panel grid ' . ($p ? 'open' : 'NOT open'));
        $p->geometry ('+820+0');
        $p->update ();
        my $cb = &widget ('--grid.on')->{glGrib}{button};
        &click ($cb);
      }, 1000);
    &step ('click Apply', sub { &click (&findButton ($p, 'Apply')); }, 2000);
    &step ('clicks shot', sub
      {
        &logMsg ('get --grid.on: ', &get ('--grid.on'));
        &shot ('c01_grid');
      });
    &step ('click Close', sub { &click (&findButton ($p, 'Close')); }, 1000);
    &step ('click Quit', sub { &logMsg ('panels left: ' . scalar (grep { &Exists ($_) } values (%{ $mw->{glGrib}{panels} })));
                               &click (&findButton ($mw, 'Quit')); }, 5000);
  }
elsif ($scenario eq 'quit')
  {
    &step ('open grid and field[0]', sub { &panel ('grid'); &panel ('field[0]'); });
    &step ('quit', sub { &logMsg ('quit at ' . time ()); $mw->quit (); });
  }
else
  {
    die ("Unknown scenario $scenario\n");
  }

my $t0 = time ();
$mw = 'Tk::glGribMainWindow'->new (-opts => \@opts);
$mw->geometry ('+0+0');
&logMsg (sprintf ('main window: %.2f s, requested %dx%d', time () - $t0, $mw->reqwidth (), $mw->reqheight ()));

$mw->after (3000, \&next_);

&MainLoop ();

&logMsg ('MainLoop returned');

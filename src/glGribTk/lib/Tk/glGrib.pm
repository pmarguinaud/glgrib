package Tk::glGrib;

our $VERSION = 1.0;

use strict;
use JSON;
use Storable;
use Data::Dumper;
use FileHandle;
use Tk;
use Tk::Pane;
use Tk::Dialog;
use Tk::Balloon;

use Tk::glGrib_Frame;
use Tk::glGrib_Entry;
use Tk::glGrib_Popup;

use Tk::glGribField;

use Tk::glGribBOOLEAN;
use Tk::glGribCOLOR;
use Tk::glGribDATE;
use Tk::glGribFIELDREF;
use Tk::glGribFIELDTYPE;
use Tk::glGribFLOAT;
use Tk::glGribANGLE;
use Tk::glGribINTEGER;
use Tk::glGribLANDSCAPEPROJECTION;
use Tk::glGribLATITUDE;
use Tk::glGribLIST;
use Tk::glGribLONGITUDE;
use Tk::glGribPALETTENAME;
use Tk::glGribPATH;
use Tk::glGribPROJECTION;
use Tk::glGribSCALE;
use Tk::glGribSTRING;
use Tk::glGribTRANSFORMATION;

sub h1
{
  my ($win, $text) = @_;
  my $lab =
  $win->Label (-text => $text, -relief => 'groove')
    ->pack (-fill => 'both', -side => 'top', -ipady => 5);

  my $font = $lab->cget ('-font');
  $font =~ s{(\d+)}{int (2.0 * $1)}eo;
  $lab->configure (-font => $font);
  
  return $lab;
}

sub h2
{
  my ($win, $text) = @_;
  my $lab =
  $win->Label (-text => $text)
    ->pack (-fill => 'both', -side => 'top', -ipady => 5);

  my $font = $lab->cget ('-font');
  $font =~ s{(\d+)}{int (1.5 * $1)}eo;
  $lab->configure (-font => $font);
  
  return $lab;
}

sub optionsToList
{
  my $opts = shift;

  if ((scalar (@$opts) == 4) 
   && (! ref ($opts->[0]))
   && (! ref ($opts->[1]))
   && (! ref ($opts->[2])))
    {
      return $opts;
    }

  my @list;
  my @opts = @$opts;
  
  my $bloc = ($opts[0] =~ m/^--/o) && ($opts[1] eq 'BLOCK');
  if ($bloc)
    {
      shift (@opts) for (1 .. 4);
    }

  while (my ($key, $val) = splice (@opts, 0, 2))
    {
      push @list, &optionsToList ($val);
    }

  return @list;
}

# Class of the widget of an option type the GUI does not know (type without its non-letters)
sub unknownType
{
  my $type = shift;
  return ($type =~ m/LIST$/o) ? 'glGribSTRINGLIST' : 'glGribSTRING';
}

sub eqOptions
{
  my ($o1, $o2) = @_;
  
  die &Data::Dumper::Dumper ([$o1, $o2]) 
    unless ($o1->[0] eq $o2->[0]);
  die &Data::Dumper::Dumper ([$o1, $o2]) 
    unless ($o1->[1] eq $o2->[1]);

  my $type = $o1->[1];
  $type =~ s/[^A-Z]//go;

  my $v1 = $o1->[3];
  my $v2 = $o2->[3];

  my $class = "Tk::glGrib$type";
  # A type unknown to the GUI : compared as a string, or a list of strings
  $class = 'Tk::' . &unknownType ($type) unless (&exists ($class));

  return $class->eq ($v1, $v2);
}

sub optionToString
{
  my $o = shift;
  if (ref ($o->[3]))
    {
      return ($o->[0], @{$o->[3]});
    }
  elsif ($o->[0] =~ m/\.on$/o)
    {
      my $opt = $o->[0];
      $opt =~ s/\.on$/.off/o unless ($o->[3]);
      return ($opt);
    }
  else
    {
      return ($o->[0], $o->[3]);
    }
}

sub diffOptions
{
  my ($opts1, $opts2) = @_;

  my @o1 = &optionsToList ($opts1);
  my @o2 = &optionsToList ($opts2);

  my @diff;

  for my $i (0 .. $#o1)
    {
      next if (&eqOptions ($o1[$i], $o2[$i]));
      push @diff, &optionToString ($o2[$i]);
    }

  return @diff;
}

sub isList
{
  my $w = shift;
  return $w->isa ('Tk::glGribLIST');
}

sub json2tree
{
  my $list = shift;

  my $v = [];

  for (@$list)  
    {
      my ($name, $type, $desc, $vals) = @$_;

      $name =~ s/^--//o;
      my @name = split (m/\./o, $name);
      
      if (ref ($vals) =~ m/Boolean/o)
        {
          $vals = $vals ? 1 : 0;
        } 

      my $c = \$v;
      for my $n (@name)
        {
          unless ((scalar (@{${$c}}) > 0) && (${$c}->[-2] eq $n))
            {
              push @{${$c}}, ($n, []);
            }
          $c = \${$c}->[-1];
        }

      $$c = ["--$name", $type, $desc, $vals];

    }

  return $v;
}

# Blocks of the top level declared with a group (INCLUDE_G in Options.h) : [name, group, description],
# in the order of Options.h; filled by base
our @BLOCKS;

sub base
{
  my $list = &decode_json ('glGrib::glfw'->json ('+base', $_[0]));
  @BLOCKS = map { [substr ($_->[0], 2), $_->[4], $_->[2]] }
            grep { ($_->[1] eq 'BLOCK') && (scalar (@$_) > 4) } @$list;
  my $tree = &json2tree ($list);
# 'FileHandle'->new ('>glgrib.pl')->print (&Data::Dumper::Dumper ($tree));
  return $tree;
}

my ($main, @start);

# Show an error in a dialog
sub error
{
  my ($w, $message) = @_;
  $w = $main unless ($w && &Exists ($w));
  my $d = $w->Dialog (-title => 'glgrib', -bitmap => 'error', -text => $message, 
                      -buttons => ['OK'], -wraplength => '5i');
  $d->Show ();
  $d->destroy () if (&Exists ($d));
}

# Send options to glgrib (shell command set); when glgrib refuses them, nothing
# is changed : show its message and return false
sub set
{
  my ($w, @opts) = @_;
  my ($error) = 'glGrib::glfw'->set (@opts);
  # The main window shows the files of the fields and geopoints
  $main->refresh () if ($main && &Exists ($main) && $main->can ('refresh'));
  return 1 unless (defined ($error));
  &error ($w, "glgrib refused the options, nothing was changed:\n\n$error");
  return 0;
}

# The main window and the options of glgrib, to start it again
sub setMain
{
  ($main, @start) = @_;
}

# The glgrib window was closed (Escape, window manager) : the user chooses
# between starting it again (the panels are closed) and quitting
sub closed
{
  my ($w) = @_;
  $w = $main unless ($w && &Exists ($w));
  my $d = $w->Dialog (-title => 'glgrib', -bitmap => 'warning', 
                      -text => 'The glgrib window was closed.', 
                      -buttons => ['Restart', 'Quit'], -default_button => 'Restart');
  my $answer = $d->Show () // '';
  $d->destroy () if (&Exists ($d));

  if ($answer eq 'Quit')
    {
      $main->quit ();
    }
  elsif ($answer eq 'Restart')
    {
      &destroyToplevel ();
      eval { 'glGrib::glfw'->start (@start) };
      &error ($main, "glgrib could not start again:\n\n$@") if ($@);
    }

  return;
}

# Options from glgrib (shell command json), decoded; nothing when the glgrib window was closed
sub getJson
{
  my ($w, @args) = @_;
  my ($json) = 'glGrib::glfw'->json (@args);
  return &decode_json ($json) if (defined ($json) && length ($json));
  return &closed ($w);
}

sub exists 
{
  my $class = shift;
  no strict 'refs';
  return scalar (@{"$class\::ISA"});
}

sub isToplevel
{
  my $class = shift;
  return $class->isa ('Tk::Toplevel');
}

my %map;


sub getWidgetByOption
{
  my ($opt) = @_;
  return unless (my $w = $map{$opt});
  unless (&Exists ($w))
    {
      delete $map{$opt};
    }
  return $map{$opt};
}

my @top;

sub createToplevel
{
  my $class = shift;
  my $top = $class->new (@_);

  @top = grep { &Exists ($_) } @top;
  push @top, $top;

  return $top;
}

sub destroyToplevel
{
  for my $top (@top)
    {
      next unless (&Exists ($top));
      $top->destroy ();
    }
}

sub create
{
  my ($win, $name, $opts, $default, @args) = @_;

  my $class = 'glGrib' . ucfirst ($name);
  $class =~ s/[^a-z]+$//io;
  $class =~ s{_(\w)}{uc ($1)}egoms;

  # terminal option

  my $term = ($opts->[0] =~ m/^--/o) && ($opts->[1] ne 'BLOCK');

  if ($term)
    {
      my $type = $opts->[1];
      $type =~ s/[^A-Z]//go;
      # A type unknown to the GUI : a string entry, or a list of strings
      $default = &exists ("Tk::glGrib$type") ? "glGrib$type" : &unknownType ($type);
    }

  # Only a panel (createPanel) has a class named after its block (Tk::glGribField for
  # field[i]); not a leaf or a sub-block with the same name (--geopoints[i].field)
  my $panel = defined ($default) && ($default eq 'glGrib_Panel');

  $class = $default 
    unless ($panel && &exists ("Tk::$class"));

  $class ||= 'glGrib_Frame';

  my $main = &isToplevel ("Tk::$class");

  my $w = $main
       ? &createToplevel ("Tk::$class", glGrib => {name => $name, opts => $opts}, 
                          -title => ucfirst ($name), @args)
       : $win->$class (glGrib => {name => $name, opts => $opts}, @args);

  # Record widget

  if ($term)
    {
      $map{$opts->[0]} = $w;
    }

  # The option name (or the block name) as a tooltip of the label of the widget
  if ((! $main) && ($opts->[0] =~ m/^--/o))
    {
      my ($label) = grep { $_->isa ('Tk::Label') } &descendants ($w);
      &tooltip ($label, $opts->[0]) if ($label);
    }

  return $w;
}

# A widget and all the widgets inside it, breadth first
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

# The wheel in the widgets added to a pane (list elements)
sub wheelIn
{
  my ($w) = @_;
  for (my $p = $w->parent (); $p; $p = $p->parent ())
    {
      return &wheel ($w, $p) if ($p->isa ('Tk::Pane'));
    }
}

our $balloon;

# Tooltip of a widget; one balloon for the whole application
sub tooltip
{
  my ($w, $text) = @_;
  $balloon = $main->Balloon (-initwait => 300) unless ($balloon && &Exists ($balloon));
  $balloon->attach ($w, -balloonmsg => $text);
}

# Bind the mouse wheel (X11 buttons 4 and 5, MouseWheel elsewhere) to the vertical scroll of
# a pane, in all the widgets of a window except the sliders, which use the wheel for their value;
# called again when widgets are added (list elements)
sub wheel
{
  my ($top, $pane) = @_;
  for my $w (&descendants ($top))
    {
      next if ($w->isa ('Tk::Scale') || $w->isa ('Tk::Scrollbar'));
      $w->bind ('<4>'          => sub { $pane->yview (scroll => -3, 'units') });
      $w->bind ('<5>'          => sub { $pane->yview (scroll =>  3, 'units') });
      $w->bind ('<MouseWheel>' => [sub { $pane->yview (scroll => - $_[1] / 40, 'units') }, &Ev ('D')]);
    }
}

# Size the scrolled area of a panel to its contents, within the height of the screen
# (room left for the buttons and the title), and bind the wheel to it
sub fitPane
{
  my ($top, $scrolled, $minwidth) = @_;
  my $pane = $scrolled->Subwidget ('scrolled');
  $top->idletasks ();
  my $frame = $pane->Subwidget ('frame');
  my $w = &max ($frame->reqwidth () + 4, $minwidth // 450);
  my $h = &min ($frame->reqheight () + 4, $top->screenheight () - 160);
  $scrolled->configure (-width => $w, -height => $h);
  &wheel ($top, $pane);
  return $pane;
}

sub min
{
  return $_[0] < $_[1] ? $_[0] : $_[1];
}

sub max
{
  return $_[0] > $_[1] ? $_[0] : $_[1];
}

# Show a widget of a panel : bring the panel to the front, scroll its pane to the widget,
# light the widget for a moment; false when the widget is hidden (block off, other type)
sub showWidget
{
  my ($w) = @_;
  my $top = $w->toplevel ();
  $top->deiconify ();
  $top->raise ();
  $top->idletasks ();
  return 0 unless ($w->viewable ());
  for (my $p = $w->parent (); $p; $p = $p->parent ())
    {
      if ($p->isa ('Tk::Pane'))
        {
          $p->see ($w);
          last;
        }
    }
  my @w = grep { $_->isa ('Tk::Label') || $_->isa ('Tk::Frame') } &descendants ($w);
  my @bg = map { $_->cget ('-background') } @w;
  $_->configure (-background => 'yellow') for (@w);
  $w->after (2000, sub { for my $i (0 .. $#w) { $w[$i]->configure (-background => $bg[$i]) if (&Exists ($w[$i])); } });
  return 1;
}

sub Tk::Separator
{
  my ($self, %args) = @_;
  my $direction = delete $args{'-orient'} // 'horizontal';
  my $width = delete $args{'-width'};
  $self->Frame (-bg => 'black', $direction eq 'vertical' ? '-width' : '-height' => $width, %args);
}

1;



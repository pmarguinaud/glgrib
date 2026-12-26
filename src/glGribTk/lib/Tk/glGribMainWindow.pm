package Tk::glGribMainWindow;

use Tk;
use Tk::glGribBase qw (Tk::MainWindow);
use strict;

use File::Basename;
use Tk::LabFrame;
use Tk::Spinbox;

use glGrib::shell;
use Tk::glGrib;
use Tk::glGrib_Panel;

# The groups of panels of the main window, their order and the order of their buttons come from
# glgrib (INCLUDE_G in Options.h, fifth element of the blocks in the JSON); a block without a group
# goes to the group 'Other'. Blocks with an index (field[0] to field[9]) get one row with an index
# selector. The group 'Advanced' is shown on demand.

# Most results shown by the search box
our $MAXRESULTS = 300;

sub populate
{
  my ($self, $args) = @_;

  my $opts = delete $args->{'-opts'};

  'glGrib::shell'->start (@$opts);
  # To start glgrib again if its window is closed
  &Tk::glGrib::setMain ($self, @$opts);

  $self->{glGrib}{base} = my $base = &Tk::glGrib::base ('--');

  $self->{glGrib}{panels} = {};

  $self->title ('glgrib-tk');

  # Blocks of glgrib : plain ones, and the indices of the indexed ones (field[0] ...)
  my (@plain, %index, @stem);
  my @base = @$base;
  while (my ($name, $o) = splice (@base, 0, 2))
    {
      if ($name =~ m/^(\w+)\[(\d+)\]$/o)
        {
          push (@stem, $1) unless ($index{$1});
          push (@{ $index{$1} }, $2);
        }
      else
        {
          push (@plain, $name);
        }
    }
  $self->{glGrib}{stems} = \@stem;

  # The options, for the search box; one entry for all the indices of a block (field[i].path)
  my %seen;
  $self->{glGrib}{options} =
  [
    grep { ! $seen{$_->[0]}++ }
    map
    {
      (my $name = $_->[0]) =~ s/^--//o;
      $name =~ s/^(\w+)\[\d+\]/$1\[i\]/o;
      [$name, $_->[2]]
    }
    grep { $_->[1] ne 'BLOCK' } &Tk::glGrib::optionsToList ($base)
  ];

  # Search box
  my $sf = $self->{glGrib}{searchframe} =
    $self->Frame ()->pack (-side => 'top', -fill => 'x', -padx => 4, -pady => 4);
  $sf->Label (-text => 'Find option:')->pack (-side => 'left');
  my $entry = $self->{glGrib}{entry} =
    $sf->Entry (-textvariable => \$self->{glGrib}{query}, -width => 20)
      ->pack (-side => 'left', -expand => 1, -fill => 'x');
  &Tk::glGrib::tooltip ($entry, "Words of the name or of the description of an option;\n"
                              . "double-click a result (or Return) to open its panel");
  $entry->bind ('<KeyRelease>' => sub { $self->search () });
  $entry->bind ('<Return>'     => sub { $self->openResult () });
  $entry->bind ('<Escape>'     => sub { $self->{glGrib}{query} = ''; $self->search () });

  my $results = $self->{glGrib}{results} =
    $self->Scrolled ('Listbox', -scrollbars => 'osoe', -height => 10, -width => 40);
  $results->bind ('<Double-Button-1>' => sub { $self->openResult () });
  $results->bind ('<Return>'          => sub { $self->openResult () });

  # Groups of panels
  my $gf = $self->{glGrib}{groups} = $self->Frame ()->pack (-side => 'top', -fill => 'both', -expand => 1);

  # Group, rank and description of each block, from glgrib
  my (%group, %rank, %desc, @title);
  for my $b (@Tk::glGrib::BLOCKS)
    {
      my ($name, $title, $desc) = @$b;
      $name =~ s/\[\d+\]$//o;
      next if (exists ($group{$name}));
      push (@title, $title) unless (grep { $_ eq $title } @title);
      ($group{$name}, $rank{$name}, $desc{$name}) = ($title, scalar (keys (%rank)), $desc);
    }
  # Advanced last, after Other
  @title = ((grep { $_ ne 'Advanced' } @title), 'Other', (grep { $_ eq 'Advanced' } @title));

  my %member;
  for my $name (@stem, @plain)
    {
      push (@{ $member{$group{$name} // 'Other'} }, $name);
    }

  for my $title (@title)
    {
      next unless ($member{$title});
      my $f = $self->{glGrib}{group}{$title} =
        $gf->LabFrame (-label => $title, -labelside => 'acrosstop');
      $f->pack (-side => 'top', -fill => 'x', -padx => 4) unless ($title eq 'Advanced');

      # Order of Options.h within a group
      my @name = sort { ($rank{$a} // 999) <=> ($rank{$b} // 999) } @{ $member{$title} };

      my ($row, $col) = (0, 0);
      for my $name (@name)
        {
          if ($index{$name})
            {
              $self->indexRow ($f, $row++, $name, $index{$name});
              next;
            }
          my $b = $f->Button (-text => ucfirst ($name), -command => sub { $self->createPanel ($name); })
            ->grid (-row => $row, -column => $col, -sticky => 'nswe');
          &Tk::glGrib::tooltip ($b, $desc{$name} ? "--$name: $desc{$name}" : "--$name");
          $col++;
          ($row, $col) = ($row + 1, 0) if ($col == 2);
        }
      # Two columns of the same width (-uniform), so that the buttons line up from group to group;
      # the rows of indexed blocks have their own four columns
      if (grep { $index{$_} } @name)
        {
          $f->gridColumnconfigure ($_, -weight => 1) for (0 .. 3);
        }
      else
        {
          $f->gridColumnconfigure ($_, -weight => 1, -uniform => 'button') for (0 .. 1);
        }
    }

  # Advanced panels : options read when glgrib starts (render), or other modes
  if ($self->{glGrib}{group}{Advanced})
    {
      $self->{glGrib}{advanced} = 0;
      my $cb = $gf->Checkbutton (-text => 'Advanced panels', -variable => \$self->{glGrib}{advanced},
                                 -command => sub { $self->showAdvanced () })
        ->pack (-side => 'top', -anchor => 'w', -padx => 4);
      &Tk::glGrib::tooltip ($cb, 'Render, Shell, Review, Diff: options read when glgrib starts, or other modes');
    }

  # Windows of glgrib
  my $wf = $self->LabFrame (-label => 'glgrib window', -labelside => 'acrosstop')
    ->pack (-side => 'top', -fill => 'x', -padx => 4);
  my $clone =
  $wf->Button (-text => 'Clone', -command => sub { $self->clone (); })
    ->grid (-row => 0, -column => 0, -sticky => 'nswe');
  &Tk::glGrib::tooltip ($clone, 'Open a copy of the glgrib window; the panels then act on the copy');
  $self->{glGrib}{select} =
  $wf->Button (-text => 'Select', -command => sub { $self->select (); })
    ->grid (-row => 0, -column => 1, -sticky => 'nswe');
  &Tk::glGrib::tooltip ($self->{glGrib}{select}, 'Choose the glgrib window the panels act on');
  my $quit =
  $wf->Button (-text => 'Quit', -command => sub { $self->quit (); })
    ->grid (-row => 1, -column => 0, -sticky => 'nswe');
  # Two buttons per row, as in the groups above
  $wf->gridColumnconfigure ($_, -weight => 1, -uniform => 'button') for (0 .. 1);

  $self->{glGrib}{window} = 0;
  $self->Label (-textvariable => \$self->{glGrib}{status}, -anchor => 'w', -justify => 'left',
                -wraplength => 300, -foreground => 'gray30')
    ->pack (-side => 'top', -fill => 'x', -padx => 4);

  $self->refresh ();

  $self->ConfigSpecs
  (
    -width => [[$quit], qw//],
  );

}

# One row for a block with an index : name, index selector, Open, file of the block
sub indexRow
{
  my ($self, $f, $row, $stem, $index) = @_;

  $self->{glGrib}{index}{$stem} = $index->[0];

  $f->Label (-text => ucfirst ($stem), -anchor => 'w')
    ->grid (-row => $row, -column => 0, -sticky => 'w');
  my $sb =
  $f->Spinbox (-values => $index, -width => 3, -state => 'readonly',
               -textvariable => \$self->{glGrib}{index}{$stem},
               -command => sub { $self->refresh () })
    ->grid (-row => $row, -column => 1, -sticky => 'w');
  &Tk::glGrib::tooltip ($sb, "Index of --$stem\[i\]");
  $f->Button (-text => 'Open', -command => sub { $self->createPanel ($self->indexed ($stem)); })
    ->grid (-row => $row, -column => 2, -sticky => 'nswe');
  $f->Label (-textvariable => \$self->{glGrib}{file}{$stem}, -anchor => 'w', -width => 14,
             -foreground => 'gray30')
    ->grid (-row => $row, -column => 3, -sticky => 'w');
}

# Name of the block of the index selected : field[3]
sub indexed
{
  my ($self, $stem) = @_;
  return "$stem\[$self->{glGrib}{index}{$stem}\]";
}

# The files of the blocks selected ('(empty)' when nothing is loaded)
sub refresh
{
  my ($self) = @_;
  for my $stem (@{ $self->{glGrib}{stems} })
    {
      my $name = $self->indexed ($stem);
      my (undef, @path) = eval { 'glGrib::shell'->get ("--$name.path") };
      @path = grep { defined ($_) && length ($_) } @path;
      $self->{glGrib}{file}{$stem} = @path ? &basename ($path[0]) . ((@path > 1) ? ' ...' : '') : '(empty)';
    }
}

sub showAdvanced
{
  my ($self) = @_;
  my $adv = $self->{glGrib}{group}{Advanced};
  if ($self->{glGrib}{advanced})
    {
      $adv->pack (-side => 'top', -fill => 'x', -padx => 4);
    }
  else
    {
      $adv->packForget ();
    }
}

# Options whose name or description has all the words typed
sub search
{
  my ($self) = @_;
  my $results = $self->{glGrib}{results};
  my @word = map { lc ($_) } split (' ', $self->{glGrib}{query} // '');

  unless (@word)
    {
      $results->packForget ();
      $self->{glGrib}{found} = [];
      $self->{glGrib}{status} = '';
      return;
    }

  my @found;
  OPTION: for my $o (@{ $self->{glGrib}{options} })
    {
      my $text = lc ("$o->[0] $o->[1]");
      for my $word (@word)
        {
          next OPTION if (index ($text, $word) < 0);
        }
      push (@found, $o);
    }

  my $n = scalar (@found);
  splice (@found, $MAXRESULTS) if ($n > $MAXRESULTS);
  $self->{glGrib}{found} = \@found;
  $results->delete (0, 'end');
  $results->insert ('end', map { "$_->[0]  ($_->[1])" } @found);
  $results->selectionSet (0) if (@found);
  $results->pack (-side => 'top', -fill => 'both', -expand => 1, -padx => 4, -after => $self->{glGrib}{searchframe})
    unless ($results->ismapped ());
  $self->{glGrib}{status} = $n ? (($n > $MAXRESULTS) ? "$n options, $MAXRESULTS shown" : "$n option(s)") : 'No option found';
}

# Open the panel of the option selected in the results (the first one by default)
sub openResult
{
  my ($self) = @_;
  my $found = $self->{glGrib}{found} or return;
  return unless (@$found);
  my ($i) = $self->{glGrib}{results}->curselection ();
  $self->openOption ($found->[$i // 0][0]);
}

# Open the panel of an option (field[i].palette.name : with the index selected), show its widget
sub openOption
{
  my ($self, $name) = @_;

  for my $stem (@{ $self->{glGrib}{stems} })
    {
      my $block = $self->indexed ($stem);
      $name =~ s/^\Q$stem\E\[i\]/$block/;
    }

  my ($block) = ($name =~ m/^([^.]+)/o);
  my $p = $self->createPanel ($block) or return;
  my $opt = "--$name";

  # Field panel : the tab of the option, if its type is selected
  if ($p->can ('tabOf'))
    {
      my $tab = $p->tabOf ($opt);
      my $nb = $p->{glGrib}{notebook};
      if ($nb->pagecget ($tab, '-state') ne 'normal')
        {
          $self->{glGrib}{status} = "$opt is used when --$block.type is " . uc ($tab) . '; choose this type in the panel first.';
          return $p;
        }
      $nb->raise ($tab);
    }

  my $w = &Tk::glGrib::getWidgetByOption ($opt);
  unless ($w)
    {
      $self->{glGrib}{status} = "No widget for $opt";
      return $p;
    }

  $self->{glGrib}{status} = &Tk::glGrib::showWidget ($w)
    ? $opt
    : "$opt is in a block switched off: tick its 'on' box in the panel to see it.";

  return $p;
}

sub select : method
{
  my ($self) = @_;

  my $button = $self->{glGrib}{select};

  my @w = 'glGrib::shell'->window ();

  # No window : the glgrib window was closed
  return &Tk::glGrib::closed ($self) unless (@w);

  my ($x, $y) = $button->pointerxy ();
  my $menu = $button->Menu
  (
    -tearoff => 0,
    -menuitems =>
    [
      map
      {
        my $p = $_;
        [command => "Window #$p" . (($p == $self->{glGrib}{window}) ? ' (selected)' : ''),
         -command => sub { $self->selectPost ($p) }]
      } @w
    ],
  );
  $menu->post ($x, $y);

}

sub selectPost
{
  my ($self, $rank) = @_;

  'glGrib::shell'->window ($rank);
  $self->{glGrib}{window} = $rank;
  $self->title ("glgrib-tk (window #$rank)");

  for my $name (keys (%{ $self->{glGrib}{panels} }))
    {
      my $pane = $self->{glGrib}{panels}{$name};
      if (&Exists ($pane))
        {
          $pane->Reload ();
	}
      else
        {
          delete $self->{glGrib}{panels}{$name};
        }
    }

  $self->refresh ();
}

# A copy of the glgrib window, which the panels then act on
sub clone
{
  my ($self) = @_;

  my @before = 'glGrib::shell'->window ();

  # No window : the glgrib window was closed
  return &Tk::glGrib::closed ($self) unless (@before);

  'glGrib::shell'->clone ();

  my %before = map { ($_, 1) } @before;
  my ($new) = grep { ! $before{$_} } 'glGrib::shell'->window ();

  return unless (defined ($new));

  $self->selectPost ($new);
  $self->{glGrib}{status} = "Window #$new opened; the panels act on it (Select to go back).";
}

sub createPanel
{
  my ($self, $name) = @_;
  my $p = $self->{glGrib}{panels}{$name};

  # Already open : to the front
  if ($p && &Exists ($p))
    {
      $p->deiconify ();
      $p->raise ();
      return $p;
    }

  my $opts;

  for (my $i = 0; $i < scalar (@{ $self->{glGrib}{base} }); $i += 2)
    {
      if ($self->{glGrib}{base}[$i] eq $name)
        {
          # Nothing when the glgrib window was closed
          my $json = &Tk::glGrib::getJson ($self, "--$name.") or return;
          $opts = &Tk::glGrib::json2tree ($json);
          $opts = $opts->[1];
	  $self->{glGrib}{base}[$i+1] = $opts;
          last;
        }
    }

  return unless ($opts);

  return $self->{glGrib}{panels}{$name} =
    &Tk::glGrib::create ($self, $name, $opts, 'glGrib_Panel');
}

sub quit
{
  my $self = shift;

  &Tk::glGrib::destroyToplevel ();

  $self->destroy ();

  'glGrib::shell'->stop ();

  exit (0);
}

1;

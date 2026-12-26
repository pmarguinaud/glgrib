package Tk::glGribField;

use Tk::glGribBase qw (Tk::Toplevel);
use base qw (Tk::glGrib_Entity);
use strict;

use Tk::NoteBook;

our @TYPE = qw (scalar vector contour stream isofill particle vertical);

sub populate 
{
  my ($self, $args) = @_;
  
  $self->{glGrib} = delete $args->{glGrib};

  my $opts = $self->{glGrib}{opts};
  $self->saveOpts ();

  &Tk::glGrib::h1 ($self, ucfirst ($self->{glGrib}{name}));
  
  my $n = $self->{glGrib}{notebook} = 
  $self->NoteBook ()->pack (-expand => 1, -fill => 'both', -side => 'top');

  my $g = $self->{glGrib}{general} = $n->add ('general', -label => 'General');
  my $scrolled = 
  $g = $g->Scrolled ('Frame', -width => 500, -height => 600, -scrollbars => 'e', -sticky => 'nswe')->pack (-side => 'top', -expand => 1, -fill => 'both');

  my @opts = @$opts;


  my $selector;

  while (my ($key, $opt) = splice (@opts, 0, 2))
    {
      next if (grep { $_ eq $key } @TYPE);
      my $w = &Tk::glGrib::create ($g, $key, $opt);
      $w->pack (-side => 'top', -fill => 'both')
        unless ($w->isa ('Tk::MainWindow'));
      $w->Separator (-width => 2)->pack (-side => 'top', -fill => 'x')
        if (@opts);
      if ($key eq 'type')
        {
          $selector = $w;
        }
    }

  for my $type (@TYPE)
    {
      $self->{glGrib}{$type} =
      my $p = $n->add ($type, -label => ucfirst ($type));
 
      my $opt;
  
      my @opts = @$opts;

      while ((my $key, $opt) = splice (@opts, 0, 2))
        {
          last if ($key eq $type);
        }

      # Each tab scrolled, as the General tab
      my $sp = $self->{glGrib}{scrolled}{$type} = 
        $p->Scrolled ('Frame', -width => 500, -height => 600, -scrollbars => 'e', -sticky => 'nswe')
          ->pack (-side => 'top', -expand => 1, -fill => 'both');
      my $w = &Tk::glGrib::create ($sp, $type, $opt);
      $w->pack (-side => 'top', -fill => 'both');

    }
  
  $self->createButtons ();

  $selector->setCommand (sub { $self->enableTab (@_) });

  $self->enableTab (lc ($selector->getValue ()));

  # Sized to the largest tab and the screen, with the mouse wheel
  $self->idletasks ();
  my ($w, $h) = (500, 0);
  for my $s ($scrolled, values (%{ $self->{glGrib}{scrolled} }))
    {
      my $frame = $s->Subwidget ('scrolled')->Subwidget ('frame');
      $w = &Tk::glGrib::max ($w, $frame->reqwidth () + 4);
      $h = &Tk::glGrib::max ($h, $frame->reqheight () + 4);
    }
  $h = &Tk::glGrib::min ($h, $self->screenheight () - 200);
  for my $s ($scrolled, values (%{ $self->{glGrib}{scrolled} }))
    {
      $s->configure (-width => $w, -height => $h);
      &Tk::glGrib::wheel ($s, $s->Subwidget ('scrolled'));
    }
}

# The tab of an option of the panel (general, or the type it belongs to)
sub tabOf
{
  my ($self, $opt) = @_;
  my ($type) = ($opt =~ m/^--\w+\[\d+\]\.(\w+)/o);
  $type //= '';
  return (grep { $_ eq $type } @TYPE) ? $type : 'general';
}

sub enableTab
{
  my ($self, $type) = @_;

  $type = lc ($type);

  my @type = grep { $_ ne $type } @TYPE;

  $self->{glGrib}{notebook}->pageconfigure ($type, -state => 'normal');

  for my $type (@type)
    {
      $self->{glGrib}{notebook}->pageconfigure ($type, -state => 'disabled');
    }
  
}

1;


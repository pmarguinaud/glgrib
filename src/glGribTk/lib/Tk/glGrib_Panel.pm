package Tk::glGrib_Panel;

use Tk;

use Tk::glGribBase qw (Tk::Toplevel);
use base qw (Tk::glGrib_Entity);
use strict;

sub populate 
{
  my ($self, $args) = @_;

  $self->{glGrib} = delete $args->{glGrib};
  
  my $opts = $self->{glGrib}{opts};

  $self->saveOpts ();

  my $scrolled = 
  my $frame = $self->Scrolled ('Frame', -width => 400, -height => 400, -scrollbars => 'e', -sticky => 'nswe')->pack (-expand => 1, -fill => 'both');

  &Tk::glGrib::h1 ($frame, ucfirst ($self->{glGrib}{name}));

  $frame = $frame->Frame ()->pack (-expand => 1, -fill => 'both', -side => 'top');

  my (@sep, $on);
  my @opts = @$opts;

  if (@opts && ($opts[0] eq 'on'))
    {
      $on = &Tk::glGrib::create ($frame, 'on', $opts[1]);
      splice (@opts, 0, 2);
   
      $on->setCommand (sub { $on->getValue ()
                      ? $self->Enable () 
                      : $self->Disable (); });
      $on->pack (-side => 'top', -fill => 'both', -side => 'top');
      $on->Separator (-width => 2)->pack (-side => 'top', -fill => 'x')
        if (@opts);
    }

  $frame = $self->{glGrib}{frame} = $frame->Frame ();


  while (my ($key, $opt) = splice (@opts, 0, 2))
    {
      my $w = &Tk::glGrib::create ($frame, $key, $opt);
      $w->pack (-side => 'top', -fill => 'both', -side => 'top');
      $w->Separator (-width => 2)->pack (-side => 'top', -fill => 'x')
        if (@opts);
    }


  $self->createButtons ();

  $self->Enable () if ((! $on) || $on->getValue ());

  # Sized to its contents and the screen, with the mouse wheel
  $self->{glGrib}{scrolled} = $scrolled;
  $self->{glGrib}{pane} = &Tk::glGrib::fitPane ($self, $scrolled);
}

sub Enable
{
  my $self = shift;
  $self->{glGrib}{frame}->pack (-expand => 1, -fill => 'both', -side => 'top');
  # The panel grows with the options shown
  &Tk::glGrib::fitPane ($self, $self->{glGrib}{scrolled}) if ($self->{glGrib}{scrolled});
}

sub Disable
{
  my $self = shift;
  $self->{glGrib}{frame}->packForget ();
  &Tk::glGrib::fitPane ($self, $self->{glGrib}{scrolled}) if ($self->{glGrib}{scrolled});
}

1;



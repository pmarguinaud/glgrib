package Tk::glGribMainWindow;

use Tk;
use Tk::glGribBase qw (Tk::MainWindow);
use strict;

use glGrib::glfw;
use Tk::glGrib;
use Tk::glGrib_Panel;

sub populate 
{
  my ($self, $args) = @_;

  my $opts = delete $args->{'-opts'};

  'glGrib::glfw'->start (@$opts);
  # To start glgrib again if its window is closed
  &Tk::glGrib::setMain ($self, @$opts);

  $self->{glGrib}{base} = my $base = &Tk::glGrib::base ('--');

  $self->{glGrib}{panels} = {};

  
  my $frame = $self->Frame ()->pack (-expand => 1, -fill => 'both');
  
  my @base = @$base;
  while (my ($name, $opts) = splice (@base, 0, 2))
    {
      $frame->Button 
       (-text => ucfirst ($name), 
        -command => sub { $self->createPanel ($name); })
        ->pack (-expand => 1, -fill => 'both', -side => 'top');
    }
  

  $self->{glGrib}{select} = 
  $frame->Button (-relief => 'raised', -text => 'Select', 
                  -command => sub { $self->select (); })
  ->pack (-side => 'top', -fill => 'x');

  my $quit = 
  $frame->Button (-relief => 'raised', -text => 'Quit', 
                  -command => sub { $self->quit (); })
  ->pack (-side => 'top', -fill => 'x');


  $self->ConfigSpecs
  (
    -width => [[$quit], qw//],
  );


}

sub select : method
{
  my ($self) = @_;

  my $button = $self->{glGrib}{select};

  my @w = 'glGrib::glfw'->window ();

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
        [command => "Window #$p", -command => sub { $self->selectPost ($p) }]  
      } @w
    ],  
  );  
  $menu->post ($x, $y);

}

sub selectPost
{
  my ($self, $rank) = @_;

  'glGrib::glfw'->window ($rank);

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

}

sub createPanel
{
  my ($self, $name) = @_;
  my $p = $self->{glGrib}{panels}{$name};
  
  return if ($p && &Exists ($p));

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

  $self->{glGrib}{panels}{$name} = 
    &Tk::glGrib::create ($self, $name, $opts, 'glGrib_Panel');
}

sub quit
{
  my $self = shift;

  &Tk::glGrib::destroyToplevel ();

  $self->destroy ();

  'glGrib::glfw'->stop ();

  exit (0);
}

1;




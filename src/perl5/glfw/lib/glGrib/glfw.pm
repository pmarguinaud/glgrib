package glGrib::glfw;

use 5.016000;
use strict;
use warnings;

our $VERSION = '0.02';

# Deprecated : the former name of glGrib::shell, kept for one release with its
# former behaviour (methods, byte strings, results)

use glGrib::shell ();

# 1 : the method returns the result of the command (set : the error when glgrib refuses the options)
my %method = qw (start 0 snapshot 0 get 1 set 1 stop 0 json 1 window 1 list 1 resolve 1 clone 0);

while (my ($method, $return) = each (%method))
  {
    no strict 'refs';
    *{"glGrib::glfw::$method"} = $return
      ? sub { shift; return &glGrib::shell::_execute_ (0, $method, @_); }
      : sub { shift; &glGrib::shell::_execute_ (0, $method, @_); return; };
  }

1;

__END__

=head1 NAME

glGrib::glfw - deprecated name of glGrib::shell, with its former behaviour

=head1 SYNOPSIS

  use glGrib::glfw;

  'glGrib::glfw'->start ('--grid.on', '--landscape.on');
  'glGrib::glfw'->set ('--grid.off');
  print join (' ', 'glGrib::glfw'->get ('--view')), "\n";
  'glGrib::glfw'->stop ();

=head1 DESCRIPTION

B<Deprecated.> This module is kept for one release so that existing scripts keep
working; new scripts use L<glGrib::shell>, which has all the commands of the shell
of glgrib, decoded results and errors that die. C<glGrib::glfw> keeps the
behaviour of former versions:

=over 4

=item *

the methods C<start>, C<stop>, C<set>, C<get>, C<json>, C<snapshot>, C<window>,
C<clone>, C<list> and C<resolve> only;

=item *

C<get>, C<window>, C<list> and C<resolve> return a list of strings; C<json>
returns a list of JSON strings (to decode by the caller);

=item *

C<set> returns nothing when glgrib accepts the options. When glgrib refuses
them (unknown option, wrong value), nothing is changed, the message is printed
on stderr, and C<set> returns it:

  my ($error) = 'glGrib::glfw'->set ('--view.fov', 'abc');
  warn ($error) if (defined ($error));

=item *

arguments and results are byte strings (UTF-8 bytes are passed as they are);

=item *

the other errors die with the message of glgrib, as in L<glGrib::shell>.

=back

The methods are defined when the module is loaded (formerly in C<import>, so
that C<require glGrib::glfw> gave no method).

=head2 Moving to glGrib::shell

  glGrib::glfw                               glGrib::shell
  my ($e) = 'glGrib::glfw'->set (@o);        eval { 'glGrib::shell'->set (@o) }; my $e = $@;
  decode_json ('glGrib::glfw'->json ($p))    my ($data) = 'glGrib::shell'->json ($p);
  byte strings                               characters (use utf8)

=head1 SEE ALSO

L<glGrib::shell>

=head1 AUTHOR

Philippe Marguinaud, pmarguinaud@hotmail.com

=cut

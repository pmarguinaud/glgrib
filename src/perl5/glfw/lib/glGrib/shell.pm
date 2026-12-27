package glGrib::shell;

use 5.016000;
use strict;
use warnings;

our $VERSION = '0.02';

use XSLoader;
use JSON::PP;

&XSLoader::load ('glGrib::shell', $VERSION);

# JSON::XS when installed (100 times faster on the 300 kB of json +base --), JSON::PP otherwise
my $json = (eval { require JSON::XS; 'JSON::XS'->new () } // 'JSON::PP'->new ())->allow_nonref ();

# The methods, defined when the module is loaded : one per command of the shell
# of glgrib (Shell::getCommands), with start and stop. A command with a result
# returns it as a list; json decodes it, help joins it, set dies with the message
# of glgrib when it refuses the options.

sub makeMethod
{
  my ($name, $result) = @_;

  return sub { shift; &_execute_ (1, $name, @_); return; } unless ($result);

  return sub { shift; return &_execute_ (1, $name, @_); };
}

my %method = (&_commands_ (), start => 0, stop => 0);

for my $name (sort (keys (%method)))
  {
    no strict 'refs';
    *{"glGrib::shell::$name"} = &makeMethod ($name, $method{$name});
  }

{
  no strict 'refs';
  no warnings 'redefine';

  *{'glGrib::shell::set'} = sub
  {
    shift;
    my ($error) = &_execute_ (1, 'set', @_);
    die ("$error\n") if (defined ($error));
    return;
  };

  *{'glGrib::shell::json'} = sub
  {
    shift;
    return map { $json->decode ($_) } &_execute_ (1, 'json', @_);
  };

  *{'glGrib::shell::help'} = sub
  {
    shift;
    return join ('', &_execute_ (1, 'help', @_));
  };
}

# The names of the commands of the shell, start and stop
sub commands
{
  return sort (keys (%method));
}

1;

__END__

=encoding utf8

=head1 NAME

glGrib::shell - Perl interface to glgrib: the commands of its shell

=head1 SYNOPSIS

  use glGrib::shell;

  'glGrib::shell'->start ('--render.offscreen.on', '--grid.on');
  'glGrib::shell'->set ('--field[0].path', 'share/glgrib/testdata/t850.grb', '--colorbar.on');
  'glGrib::shell'->snapshot ('t850_%N.png');

  my @grid = 'glGrib::shell'->get ('--grid');
  my ($view) = 'glGrib::shell'->json ('--view');     # decoded JSON
  print 'glGrib::shell'->help ('set');

  eval { 'glGrib::shell'->set ('--view.fov', 'abc') };
  print "refused: $@" if ($@);

  'glGrib::shell'->stop ();

=head1 DESCRIPTION

C<glGrib::shell> runs the commands of the shell of glgrib (C<glgrib --help>, section
SHELL COMMANDS, or C<< 'glGrib::shell'->help () >>). There is one class method per
command, defined when the module is loaded (C<require glGrib::shell> is enough),
from the table of the commands of glgrib: a new command of the shell becomes a
method without a change of this module. Two methods are not commands of the shell:

=over 4

=item C<start OPTIONS...>

Start glgrib with the options of its command line. With C<--render.offscreen.on>
nothing renders but C<snapshot>; otherwise a thread opens the window and renders
it. Once the window is closed (Escape), the commands return nothing, and C<start>
opens a new window.

=item C<stop>

Close the windows and wait for the end of glgrib.

=back

=head2 Results

=over 4

=item *

The commands with a result (C<get>, C<window>, C<list>, C<resolve>, C<pick>...)
return it as a list of strings (in scalar context, the number of strings). The
others return nothing.

=item *

C<json> returns the decoded JSON, one reference per prefix given:
C<< my ($opts) = 'glGrib::shell'->json ('--grid') >>. It is decoded with
L<JSON::XS> when it is installed, L<JSON::PP> (a core module) otherwise.

=item *

C<help> returns the text of the help, one string.

=item *

C<set> returns nothing when glgrib accepts the options. When glgrib refuses them
(unknown option, wrong value), nothing is changed and C<set> dies with the
message of glgrib, ending with a newline (no location):

  Option --view.fov : `abc' is not a valid ANGLE (not a number, or out of the range of floats)

=item *

Any other error (unknown command, wrong number of arguments, glgrib not
started, a command that fails) dies with the message of glgrib, ending with a
newline.

=back

=head2 Characters

The arguments are characters, encoded as UTF-8 for glgrib; the results are
decoded from UTF-8 (C<use utf8> for accented strings in the source of a script):

  use utf8;
  'glGrib::shell'->set ('--scene.title.on', '--scene.title.text', 'Température');

=head2 Other functions

C<< 'glGrib::shell'->commands () >> returns the names of the methods (the
commands of the shell, C<start> and C<stop>).

=head1 SEE ALSO

L<glGrib::glfw>, the former name of this module, kept for one release with its
former behaviour. L<glgrib(1)>, L<glgrib-tk(1)>.

=head1 AUTHOR

Philippe Marguinaud, pmarguinaud@hotmail.com

=cut

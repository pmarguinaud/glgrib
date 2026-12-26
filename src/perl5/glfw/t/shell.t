use strict;
use warnings;
use utf8;
use FindBin qw ($Bin);
$ENV{GLGRIB_PREFIX} = "$Bin/../../../..";

use Test::More tests => 9;
BEGIN { use_ok ('glGrib::shell') };

'glGrib::shell'->start ('--render.offscreen.on');

my @missing = grep { ! 'glGrib::shell'->can ($_) } qw (set get json help snapshot window clone close clear goto pick list resolve sleep start stop);
is ("@missing", '', 'one method per command');

is (eval { 'glGrib::shell'->set ('--view.fov', '12'); 1 }, 1, 'set of a good value');
is (join (' ', 'glGrib::shell'->get ('--view.fov')), '--view.fov 12', 'get');

eval { 'glGrib::shell'->set ('--view.fov', 'abc') };
like ($@, qr/^Option --view\.fov : `abc' is not a valid ANGLE.*\n\z/, 'set of a bad value dies');

my ($json) = 'glGrib::shell'->json ('--view.fov');
is (ref ($json), 'ARRAY', 'json returns decoded data');

like (scalar ('glGrib::shell'->help ('set')), qr/^set OPTIONS/, 'help returns the text');

'glGrib::shell'->set ('--scene.title.text', 'Température');
is (join (' ', 'glGrib::shell'->get ('--scene.title.text')), '--scene.title.text Température', 'UTF-8 round trip');

eval { 'glGrib::shell'->nosuch () };
ok ($@, 'unknown method');

'glGrib::shell'->stop ();

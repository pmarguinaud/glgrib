#!/usr/bin/env perl

use strict;
use warnings;
use FileHandle;

# Print the command lines of the tests of scripts/runtest.pl, one per line :
# the name of the test, then the arguments, separated by \x01 (input of parsetests.cc)

my $file = shift (@ARGV) // 'scripts/runtest.pl';

my $code = do { local $/; 'FileHandle'->new ("<$file")->getline () };

# Keep the declaration of the tests only
$code =~ s/^my \$help = \$ENV\{HELP\};.*//ms;
$code =~ s/^my \(%test, \@test\);/our (%test, \@test);/m;

package T;

our (%test, @test);

eval ($code);
die ($@) if ($@);

my @t = @T::test;

while (my ($kind, $desc, $name, $opts) = splice (@t, 0, 4))
  {
    for my $argl (@$opts)
      {
        print join ("\x01", $name, @$argl), "\n";
      }
  }

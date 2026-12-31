#!/usr/bin/env perl

# Lists the parameters of ecCodes definitions of FA fields (faFieldName.def) which have no style in 
# styles.json; the level and the accumulation are not looked at :
#
#   scripts/misc/styles.pl .../grib2/localConcepts/lfpw/faFieldName.def

use strict;
use warnings;

use FileHandle;
use FindBin qw ($Bin);
use Getopt::Long;
use JSON::PP qw (decode_json);

my ($styles_file, $all) = ("$Bin/../../share/glgrib/styles.json", 0);

&GetOptions
(
  'styles=s' => \$styles_file,
  'all'      => \$all,
) && @ARGV or die ("Usage: $0 [--styles styles.json] [--all] faFieldName.def ...\n");

sub slurp
{
  my $file = shift;
  my $fh = 'FileHandle'->new ("<$file") or die ("Cannot open $file: $!");
  local $/ = undef;
  return scalar (<$fh>);
}

my $styles = &decode_json (&slurp ($styles_file));

# Styles of each FA name and of each GRIB2 parameter

my %style;

for my $rule (@{ $styles->{rules} })
  {
    for my $key (@{ $rule->{fa} || [] }, @{ $rule->{grib2} || [] })
      {
        push (@{ $style{$key} }, $rule->{style}) 
          unless (grep { $_ eq $rule->{style} } @{ $style{$key} || [] });
      }
  }

my ($with, $without) = (0, 0);

for my $file (@ARGV)
  {
    my $text = &slurp ($file);

    while ($text =~ m/["']([^"']+)["']\s*=\s*\{(.*?)\}/goms)
      {
        my ($name, $body) = ($1, $2);
        my %key = ($body =~ m/(\w+)\s*=\s*(-?\w+)/goms);
        my $grib2 = join ('/', map { $key{$_} // '?' } qw (discipline parameterCategory parameterNumber));

        # NAME* in the rules : first characters
        my ($prefix) = grep { m/\*$/o && (index ($name, substr ($_, 0, -1)) == 0) } sort (keys (%style));
        my $list = $style{$name} || $style{$prefix // ''} || $style{$grib2};
        $list ? $with++ : $without++;

        next if ($list && (! $all));
        printf ("%-20s %-10s %s\n", $name, $grib2, $list ? join (' ', @$list) : '-');
      }
  }

print "$with with a style, $without without\n";

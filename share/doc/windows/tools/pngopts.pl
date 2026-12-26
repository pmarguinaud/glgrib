#!/usr/bin/env perl

# pngopts.pl FILE.png [PATTERN] : the options that glgrib stores in the tEXt chunk
# "Options" of its snapshots; with PATTERN, only the options matching it

use strict;
use warnings;

sub readOptions
{
  my ($file) = @_;

  open (my $fh, '<:raw', $file) or die ("Cannot open $file: $!");
  local $/;
  my $data = <$fh>;
  close ($fh);

  my $pos = 8;
  while ($pos + 8 <= length ($data))
    {
      my ($len, $type) = unpack ('Na4', substr ($data, $pos, 8));
      if ($type eq 'tEXt')
        {
          my ($key, $text) = split (m/\0/o, substr ($data, $pos + 8, $len), 2);
          return $text if ($key eq 'Options');
        }
      $pos += 12 + $len;
    }

  return '';
}

my ($file, $pattern) = @ARGV;

die ("Usage: $0 FILE.png [PATTERN]\n") unless (defined ($file));

my $options = &readOptions ($file);

if (defined ($pattern))
  {
    # One option and its values per item
    my @opt = grep { m/$pattern/ } ($options =~ m/(--\S+(?:\s+"(?:[^"\\]|\\.)*")*)/go);
    print join (' ', @opt), "\n";
  }
else
  {
    print "$options\n";
  }

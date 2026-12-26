#!/usr/bin/env perl

# Expand the #include directives of the shaders of shaders/src into
# TOP/share/glgrib/shaders (GLSL has no #include) :
# - an include is looked for in shaders/include, then in shaders/src;
# - a header already expanded in a shader is skipped (an implicit guard), and
#   an include cycle is an error;
# - #line directives give the line numbers of the sources in the messages of
#   the compiler : the shader starts with the list of the files, one per source
#   string number ("// source N : FILE"), which Shader.cc adds to the messages;
# - files whose content does not change are not written again, and installed
#   files that no longer have a source are removed.
# Usage : run from src/glGrib : ./shaders/expand.pl TOP

use strict;
use warnings FATAL => 'all';
use FileHandle;
use File::Basename;
use File::Path qw (make_path);

sub resolve
{
  my ($file) = @_;

  for my $dir (qw (include src))
    {
      return "$dir/$file" if (-f "shaders/$dir/$file");
    }

  return undef;
}

sub slurp
{
  my ($file) = @_;

  my $fh = 'FileHandle'->new ("<shaders/$file") or die ("Cannot open shaders/$file: $!\n");
  my @text = <$fh>;
  $fh->close ();

  # Every line ends with a new line, so that the next comment or directive
  # starts a line
  $text[-1] .= "\n" if (@text && ($text[-1] !~ m/\n$/o));

  return @text;
}

# Expand file (path relative to shaders/), whose source string number is $num;
# $state : files being expanded (the stack), files already expanded, files of
# the source string numbers
sub expand
{
  my ($file, $num, $state) = @_;

  my @text = &slurp ($file);
  my @code;

  push (@{ $state->{stack} }, $file);

  for my $i (0 .. $#text)
    {
      my $text = $text[$i];

      if ($text !~ m/^\s*#include\s+"([^"]+)"\s*$/o)
        {
          push (@code, $text);
          next;
        }

      my $name = $1;
      my $h = &resolve ($name);

      die ("Cannot find $name, included by shaders/$file\n") unless (defined ($h));

      if (grep { $_ eq $h } @{ $state->{stack} })
        {
          die ("Include cycle : " . join (' -> ', @{ $state->{stack} }, $h) . "\n");
        }

      if ($state->{done}{$h})
        {
          push (@code, "// skip include $name (already included)\n");
          next;
        }

      $state->{done}{$h} = 1;

      push (@{ $state->{files} }, $h);
      my $n = $#{ $state->{files} };

      push (@code, "// start include $name\n", "#line 1 $n\n", &expand ($h, $n, $state), 
            "// end include $name\n", "#line " . ($i + 2) . " $num\n");
    }

  pop (@{ $state->{stack} });

  return @code;
}

sub writeFile
{
  my ($file, $code) = @_;

  if (-f $file)
    {
      my $fh = 'FileHandle'->new ("<$file") or die ("Cannot open $file: $!\n");
      local $/ = undef;
      my $old = <$fh>;
      $fh->close ();
      return if ($old eq $code);
    }

  my $tmp = "$file.tmp";
  my $fh = 'FileHandle'->new (">$tmp") or die ("Cannot write $tmp: $!\n");
  $fh->print ($code) or die ("Cannot write $tmp: $!\n");
  $fh->close () or die ("Cannot write $tmp: $!\n");
  rename ($tmp, $file) or die ("Cannot rename $tmp: $!\n");
}

my $TOP = shift (@ARGV) || '.';

my $dir = "$TOP/share/glgrib/shaders";

&make_path ($dir);
die ("Cannot create $dir\n") unless (-d $dir);

my %installed;

for my $f (<shaders/src/*.vs>, <shaders/src/*.fs>, <shaders/src/*.gs>, <shaders/src/*.cs>)
  {
    my $name = &basename ($f);
    my $src = "src/$name";

    my $state = {stack => [], done => {}, files => [$src]};
    my @code = &expand ($src, 0, $state);

    # #version must come before anything but comments : it goes to the top, and
    # a comment keeps its line
    my ($version) = grep { $code[$_] =~ m/^\s*#version\b/o } (0 .. $#code);
    my @version;
    if (defined ($version))
      {
        @version = ($code[$version]);
        $code[$version] = "// #version, moved to the top\n";
      }

    my @table = map { "// source $_ : $state->{files}[$_]\n" } (0 .. $#{ $state->{files} });

    &writeFile ("$dir/$name", join ('', @table, @version, @code));

    $installed{$name} = 1;
  }

# Installed shaders without source
for my $f (<$dir/*>)
  {
    next if ($installed{&basename ($f)});
    unlink ($f) or die ("Cannot remove $f: $!\n");
  }

#!/usr/bin/env perl

use strict;
use warnings;
use FileHandle;
use File::Basename;

# Compare the uniforms looked up by the C++ code (LOC records of gltrace.so)
# with those of the shaders (ACTIVE records, and declarations in the sources)
# Usage : uniforms.pl SHADERDIR trace.out...

my $shaders = shift (@ARGV);

my (%loc, %active, %prog, %declared, %errors);

sub declaredUniforms
{
  my ($name) = @_;
  my %decl;
  for my $file (<$shaders/$name.*>)
    {
      my $fh = 'FileHandle'->new ("<$file") or die ("Cannot open $file: $!");
      local $/ = undef;
      my $text = <$fh>;
      $text =~ s{//[^\n]*}{}go;
      $text =~ s{/\*.*?\*/}{}gos;
      while ($text =~ m/\buniform\s+(?:(?:lowp|mediump|highp)\s+)?\w+\s+([^;{]+);/go)
        {
          for my $v (split (m/\s*,\s*/o, $1))
            {
              $v =~ s/\s*\[.*//o;
              $v =~ s/\s*=.*//o;
              $decl{$v} = 1;
            }
        }
    }
  return \%decl;
}

for my $trace (@ARGV)
  {
    my $test = &basename (&dirname ($trace));
    my $fh = 'FileHandle'->new ("<$trace") or next;
    while (my $line = <$fh>)
      {
        chomp ($line);
        my @f = split (m/\t/o, $line);
        if ($f[0] eq 'PROG')
          {
            $prog{$f[2]} = 1;
          }
        elsif ($f[0] eq 'LOC')
          {
            $loc{$f[1]}{$f[2]}{$f[3]}{$test} = 1;
          }
        elsif ($f[0] eq 'ACTIVE')
          {
            $active{$f[1]}{$f[2]} = $f[3];
          }
        elsif ($f[0] eq 'ERROR')
          {
            $errors{"$f[1] | $f[2] | $f[3]"}{$test} = 1;
          }
      }
  }

for my $p (sort keys (%prog))
  {
    $declared{$p} = &declaredUniforms ($p);
  }

print "# Uniforms looked up by C++ and not found in the program (location -1)\n";
print "# program | uniform | declared in the source ? | number of tests | example test\n";
for my $p (sort keys (%loc))
  {
    for my $u (sort keys (%{ $loc{$p} }))
      {
        next unless (exists ($loc{$p}{$u}{-1}));
        my @t = sort keys (%{ $loc{$p}{$u}{-1} });
        my $decl = $declared{$p}{$u} ? 'declared, not active' : 'not declared';
        printf ("%-16s | %-20s | %-20s | %3d | %s\n", $p, $u, $decl, scalar (@t), $t[0]);
      }
  }

print "\n# Active uniforms of the program never looked up by C++\n";
print "# program | uniform | type\n";
for my $p (sort keys (%active))
  {
    for my $u (sort keys (%{ $active{$p} }))
      {
        next if (exists ($loc{$p}{$u}));
        printf ("%-16s | %-20s | %s\n", $p, $u, $active{$p}{$u});
      }
  }

print "\n# Programs used by the tests\n";
print join (' ', sort keys (%prog)), "\n";

print "\n# GL errors (debug output)\n";
print "# program | last call | message | number of tests | example test\n";
for my $e (sort keys (%errors))
  {
    my @t = sort keys (%{ $errors{$e} });
    printf ("%s | %3d | %s\n", $e, scalar (@t), $t[0]);
  }

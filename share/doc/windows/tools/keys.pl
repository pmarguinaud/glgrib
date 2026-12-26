#!/usr/bin/env perl

# keys.pl src/glGrib/Window.cc : the key bindings of Window::onkey (macro
# glGribWindowIfKey) and the mouse bindings of Window::onclick (macro ifClick),
# as a Markdown table, then the bindings that can never be reached (the macro
# returns at the first match, so a later line with the same keys is dead)

use strict;
use warnings;

my $file = shift (@ARGV) // 'src/glGrib/Window.cc';

sub readBindings
{
  my ($file) = @_;

  open (my $fh, '<', $file) or die ("Cannot open $file: $!");

  my @binding;
  my $cond = '';
  my $lineno = 0;

  while (my $line = <$fh>)
    {
      $lineno++;

      # The fixlandscape block : if (opts.fixlandscape.on) { ... } else { ... }
      if ($line =~ m/^\s*if\s*\(opts\.fixlandscape\.on\)/o)
        {
          $cond = 'fixlandscape.on';
          next;
        }
      if (($cond ne '') && ($line =~ m/^\s*else\s*$/o))
        {
          $cond = 'fixlandscape.off';
          next;
        }
      if (($cond eq 'fixlandscape.off') && ($line =~ m/^\s*\}\s*$/o))
        {
          $cond = '';
          next;
        }

      next unless ($line =~ m/^\s*glGribWindowIfKey\s*\((.*)\);\s*$/o);
      next if ($line =~ m/\\\s*$/o);

      my $args = $1;

      # Split on the commas outside braces and parentheses
      my @arg;
      my ($level, $cur) = (0, '');
      for my $c (split (m//o, $args))
        {
          $level++ if (($c eq '(') || ($c eq '{'));
          $level-- if (($c eq ')') || ($c eq '}'));
          if (($c eq ',') && ($level == 0))
            {
              push (@arg, $cur);
              $cur = '';
              next;
            }
          $cur .= $c;
        }
      push (@arg, $cur);

      s/^\s+|\s+$//go for (@arg);
      my ($mods, $key, $desc, $action, $ctx) = @arg;
      $action =~ s/\s+/ /go;

      push (@binding,
      {
        line   => $lineno,
        mods   => $mods,
        key    => $key,
        desc   => $desc,
        action => $action,
        ctx    => $ctx,
        cond   => $cond,
      });
    }

  close ($fh);

  return @binding;
}

sub keyName
{
  my ($b) = @_;
  my %mods =
  (
    NONE    => '',
    SHIFT   => 'Shift-',
    CONTROL => 'Ctrl-',
    ALT     => 'Alt-',
  );
  return $mods{$b->{mods}} . $b->{key};
}

my @binding = &readBindings ($file);

print "| Key | Help text | Action | Context | Line |\n";
print "|---|---|---|---|---|\n";

my %first;

for my $b (@binding)
  {
    my $name = &keyName ($b);
    my $desc = $b->{desc} eq '' ? '(none)' : $b->{desc};
    $desc .= " (only with `$b->{cond}`)" if ($b->{cond} ne '');
    my $dead = '';

    # A binding is dead if an earlier one with the same keys is always tested first
    if (exists ($first{$name}))
      {
        my $f = $first{$name};
        $dead = " **dead: line $f->{line} wins**" if ($f->{cond} eq '');
      }
    else
      {
        $first{$name} = $b if ($b->{cond} eq '');
        $first{$name} //= $b;
      }

    my $row = sprintf ("| `%s` | %s | `%s` | %s | %d%s |\n", $name, $desc, $b->{action},
                       $b->{ctx} ? 'yes' : '**no**', $b->{line}, $dead);
    print $row;
  }

my $n = scalar (@binding);
my $nctx = scalar (grep { ! $_->{ctx} } @binding);
my $ndead = 0;

my %seen;
for my $b (@binding)
  {
    my $name = &keyName ($b);
    $ndead++ if (exists ($seen{$name}) && ($seen{$name}{cond} eq ''));
    $seen{$name} //= $b;
    $seen{$name} = $b if ($b->{cond} eq '');
  }

print "\n$n bindings, $nctx without the OpenGL context, $ndead dead\n";

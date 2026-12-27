#!/usr/bin/env perl

use strict;
use warnings;
use FileHandle;
use Getopt::Long;
use File::Path qw (mkpath);
use File::Basename qw (basename);

# Compare the frames rendered by renderall.sh before (--base) and after
# (--new) a merge, and write a LaTeX report in --out (merge.tex + fig/).
#
# --list           : only print the tests that differ (to be rendered a
#                    second time on the base side, for --base2)
# --base2 DIR      : second rendering of the base, for the differing tests;
#                    gives the run-to-run noise of each test
# --title TEXT     : title of the report
# --intro FILE     : LaTeX paragraph(s) put after the title
# --desc FILE      : lines "test<TAB>description"

my ($base, $new, $base2, $out, $title, $intro, $desc, $list) = ('', '', '', '', 'Merge', '', '', 0);

&GetOptions
(
  'base=s'  => \$base,
  'new=s'   => \$new,
  'base2=s' => \$base2,
  'out=s'   => \$out,
  'title=s' => \$title,
  'intro=s' => \$intro,
  'desc=s'  => \$desc,
  'list'    => \$list,
);

die ("Usage: $0 --base DIR --new DIR [--base2 DIR] --out DIR [--title T] [--intro F] [--desc F] [--list]\n")
  unless ($base && $new && ($out || $list));

sub run
{
  my @cmd = @_;
  my $pid = open (my $fh, '-|') // die ("Cannot fork: $!");
  unless ($pid)
    {
      open (STDERR, '>&STDOUT');
      exec (@cmd) or die ("Cannot exec $cmd[0]: $!");
    }
  local $/;
  my $txt = <$fh> // '';
  close ($fh);
  chomp ($txt);
  return $txt;
}

sub ae
{
  my ($a, $b) = @_;
  my $ae = &run ('compare', '-metric', 'AE', $a, $b, 'null:');
  return ($ae =~ m/^\d+$/o) ? $ae : -1;
}

sub size
{
  my ($f) = @_;
  return split (m/x/o, &run ('identify', '-format', '%wx%h', $f));
}

sub tex
{
  my ($s) = @_;
  $s =~ s/([_#%&])/\\$1/go;
  return $s;
}

# Bounding box of the differing pixels, or undef
sub diffBox
{
  my ($a, $b) = @_;
  my $g = &run ('convert', $a, $b, '-compose', 'difference', '-composite',
                '-colorspace', 'gray', '-threshold', '0', '-format', '%@', 'info:');
  return undef unless ($g =~ m/^(\d+)x(\d+)\+(\d+)\+(\d+)$/o);
  return undef if (($1 == 0) || ($2 == 0));
  return [$1, $2, $3, $4];
}

# Box around the densest cluster of differing pixels
sub clusterBox
{
  my ($f1, $f2) = @_;
  my (%n, %p);
  for (split (m/\n/o, &run ('convert', $f1, $f2, '-compose', 'difference', '-composite',
                            '-colorspace', 'gray', '-threshold', '0', 'txt:-')))
    {
      next unless (m/^(\d+),(\d+):.*(?:white|#FFFFFF)/o);
      my $k = int ($1 / 100) . ',' . int ($2 / 100);
      $n{$k}++;
      push (@{ $p{$k} }, [$1, $2]);
    }
  my ($k) = sort { $n{$b} <=> $n{$a} } keys (%n);
  my @q = @{ $p{$k} };
  my ($x0, $y0, $x1, $y1) = ($q[0][0], $q[0][1], $q[0][0], $q[0][1]);
  for (@q)
    {
      $x0 = $_->[0] if ($_->[0] < $x0);
      $y0 = $_->[1] if ($_->[1] < $y0);
      $x1 = $_->[0] if ($_->[0] > $x1);
      $y1 = $_->[1] if ($_->[1] > $y1);
    }
  return [$x1 - $x0 + 1, $y1 - $y0 + 1, $x0, $y0];
}

# Square crop around the box, padded, at least 120 pixels, within the image
sub cropBox
{
  my ($box, $W, $H, $min) = @_;
  my ($w, $h, $x, $y) = @$box;
  my $s = ($w > $h ? $w : $h) + 40;
  $min //= 120;
  $s = $min if ($s < $min);
  $s = $W if ($s > $W);
  $s = $H if ($s > $H);
  my $x0 = int ($x + $w / 2 - $s / 2);
  my $y0 = int ($y + $h / 2 - $s / 2);
  $x0 = 0 if ($x0 < 0);
  $y0 = 0 if ($y0 < 0);
  $x0 = $W - $s if ($x0 + $s > $W);
  $y0 = $H - $s if ($y0 + $s > $H);
  return "${s}x${s}+${x0}+${y0}";
}

sub tests
{
  my ($dir) = @_;
  return map { &basename ($_) } grep { -d $_ } glob ("$dir/*");
}

sub frames
{
  my ($dir) = @_;
  return map { &basename ($_) } glob ("$dir/TEST_*.png");
}

my %desc;
if ($desc)
  {
    my $fh = 'FileHandle'->new ("<$desc") or die ("Cannot open $desc: $!");
    while (my $line = <$fh>)
      {
        chomp ($line);
        my ($t, $d) = split (m/\t/o, $line, 2);
        $desc{$t} = $d if ($d);
      }
  }

my %all = map { ($_, 1) } (&tests ($base), &tests ($new));

my (@changed, @noise, @added, @removed, %failed);

for my $f ('base', 'new')
  {
    my $dir = $f eq 'base' ? $base : $new;
    next unless (-f "$dir/FAILED");
    for (split (m/\n/o, &run ('cat', "$dir/FAILED")))
      {
        $failed{$_}{$f} = 1 if ($_);
      }
  }

for my $t (sort keys (%all))
  {
    if (! -d "$base/$t")
      {
        push (@added, { name => $t });
        next;
      }
    if (! -d "$new/$t")
      {
        push (@removed, { name => $t });
        next;
      }

    my @f = &frames ("$base/$t");
    my %f = map { ($_, 1) } @f;
    my ($tot, $max, $fmax, $nf) = (0, 0, undef, 0);
    # Frames on one side only (crash, change of the number of frames) : all their pixels differ
    for my $f (@f, grep { ! $f{$_} } &frames ("$new/$t"))
      {
        my ($a, $b) = ("$base/$t/$f", "$new/$t/$f");
        my $ae = ((-f $a) && (-f $b)) ? &ae ($a, $b) : -1;
        # compare fails, or compares the common part only, on frames of different sizes :
        # count every pixel of the new frame
        $ae = -1 if (($ae == 0) && (join ('x', &size ($a)) ne join ('x', &size ($b))));
        next if ($ae == 0);
        if ($ae < 0)
          {
            my ($w, $h) = &size (-f $b ? $b : $a);
            $ae = $w * $h;
          }
        $nf++;
        $tot += $ae;
        ($max, $fmax) = ($ae, $f) if ($ae > $max);
      }
    next unless ($nf);

    if ($list)
      {
        print "$t\n";
        next;
      }

    my $r = { name => $t, frames => scalar (@f), nf => $nf, ae => $tot, max => $max, frame => $fmax // $f[0] };

    # Run-to-run noise of the base
    my $noise = 0;
    if ($base2 && (-d "$base2/$t"))
      {
        for my $f (@f)
          {
            next unless (-f "$base2/$t/$f");
            my $ae = &ae ("$base/$t/$f", "$base2/$t/$f");
            $noise += $ae if ($ae > 0);
          }
        $r->{noise} = $noise;
      }

    # Tests described in --desc are changes announced by the branch: always shown
    my $small = ($tot <= 10 * $nf) || ((defined ($r->{noise})) && ($noise > 0) && ($tot <= 2 * $noise));
    if ($small && (! $desc{$t}))
      {
        push (@noise, $r);
      }
    else
      {
        push (@changed, $r);
      }
  }

exit (0) if ($list);

&mkpath ("$out/fig");

# Figures for the changed tests: the frame with the largest difference
for my $r (@changed)
  {
    my ($t, $f) = ($r->{name}, $r->{frame});
    my ($a, $b) = ("$base/$t/$f", "$new/$t/$f");
    next unless ((-f $a) && (-f $b));
    my ($W, $H) = &size ($a);
    $r->{size} = "${W}x${H}";

    &mkpath ("$out/fig/$t");
    &run ('cp', $a, "$out/fig/$t/base.png");
    &run ('cp', $b, "$out/fig/$t/new.png");

    my $box = &diffBox ($a, $b);
    $r->{box} = $box;

    # More than 2% of the pixels changed: no thickening, larger zoom
    my $large = $r->{max} > 0.02 * $W * $H;

    # Changed pixels in red (thickened) over the faded new image
    &run ('convert', $a, $b, '-compose', 'difference', '-composite', '-colorspace', 'gray',
          '-threshold', '0', ($large ? () : ('-morphology', 'Dilate', 'Disk:4')),
          '(', $b, '-fill', 'white', '-colorize', '75%', ')', '+swap',
          '(', '-clone', '1', '-fill', 'red', '-colorize', '100%', ')', '+swap',
          '-compose', 'over', '-composite', "$out/fig/$t/diff.png");

    next unless ($box);
    my $zbox = (($box->[0] > 300) || ($box->[1] > 300)) ? &clusterBox ($a, $b) : $box;
    my $crop = &cropBox ($zbox, $W, $H, $large ? 320 : 120);
    $r->{crop} = $crop;
    &run ('compare', $a, $b, '-highlight-color', 'red', '-lowlight-color', 'white', "$out/fig/$t/cmp.png");
    for (['base', $a], ['new', $b], ['diff', "$out/fig/$t/cmp.png"])
      {
        my ($k, $img) = @$_;
        &run ('convert', $img, '-crop', $crop, '+repage', '-filter', 'point', '-resize', '600x600',
              "$out/fig/$t/zoom-$k.png");
      }
    unlink ("$out/fig/$t/cmp.png");
  }

# Figures for the added tests
for my $r (@added)
  {
    my $t = $r->{name};
    my @f = &frames ("$new/$t");
    next unless (@f);
    &mkpath ("$out/fig/$t");
    # One frame, or 4 frames spread over the animation
    my @k = (scalar (@f) < 4) ? (0) : map { int ($_ * (scalar (@f) - 1) / 3 + 0.5) } (0 .. 3);
    $r->{show} = [map { $f[$_] } @k];
    $r->{nframes} = scalar (@f);
    &run ('cp', "$new/$t/$_", "$out/fig/$t/$_") for (@{ $r->{show} });
    $r->{fig} = 1;
  }

my $fh = 'FileHandle'->new (">$out/merge.tex") or die ("Cannot open $out/merge.tex: $!");

my $intro_tex = $intro ? &run ('cat', $intro) : '';

$fh->print (<< "TEX");
\\documentclass[a4paper,10pt]{article}
\\usepackage[margin=1.5cm]{geometry}
\\usepackage{graphicx}
\\usepackage{booktabs}
\\usepackage{longtable}
\\usepackage[hidelinks]{hyperref}
\\usepackage[T1]{fontenc}
\\graphicspath{{fig/}}
\\setlength{\\parindent}{0pt}
\\setlength{\\parskip}{0.5em}
\\title{$title\\\\[0.3em]\\large Differences in the rendered test cases}
\\date{\\today}
\\author{}
\\begin{document}
\\maketitle

$intro_tex

Every test of \\texttt{scripts/runtest.pl} is rendered with
\\texttt{glgrib-egl} (\\texttt{AUTO=1}) before and after the merge, and
every frame is compared. AE is the number of differing pixels, summed
over the frames. Tests that differ are rendered a second time before the
merge: when the difference after the merge is not larger than twice this
run-to-run noise, or not larger than 10 pixels per frame, the test is
listed as noise and not shown, unless the branch announces a change for
it (then its noise is given in the table).

For each changed test (frame with the largest difference): before,
after, and the changed pixels in red (thickened when few pixels changed); then a zoom
(nearest-neighbour enlargement) on the changed pixels, or on their
densest cluster when they are spread over the image.
TEX

my $ntest = scalar (keys (%all));
$fh->print ("\n$ntest tests: " . scalar (@changed) . ' changed, ' . scalar (@noise) . ' noise only, '
          . scalar (@added) . ' added, ' . scalar (@removed) . " removed; the others are identical.\n");

if (%failed)
  {
    $fh->print ("\nFailed: " . join (', ', map
      {
        my $s = join ('+', sort keys (%{ $failed{$_} }));
        '\\texttt{' . &tex ($_) . "} ($s)"
      } sort keys (%failed)) . ".\n");
  }

if (@changed)
  {
    $fh->print (<< 'TEX');

\begin{longtable}{lp{8cm}rrr}
\toprule
Test & Change & frames & AE & noise \\
\midrule
TEX
    for my $r (@changed)
      {
        my $n = &tex ($r->{name});
        my $d = &tex ($desc{$r->{name}} // '');
        my $noise = defined ($r->{noise}) ? $r->{noise} : '--';
        $fh->print ("\\hyperref[$r->{name}]{\\texttt{$n}} & $d & $r->{nf}/$r->{frames} & $r->{ae} & $noise \\\\\n");
      }
    $fh->print ("\\bottomrule\n\\end{longtable}\n");
  }

if (@noise)
  {
    $fh->print (<< 'TEX');

Noise only (difference after the merge not larger than twice the
difference between two renderings before the merge, or than 10 pixels
per frame):

\begin{longtable}{lrrr}
\toprule
Test & frames & AE & noise \\
\midrule
TEX
    for my $r (@noise)
      {
        $fh->print ('\\texttt{' . &tex ($r->{name}) . "} & $r->{nf}/$r->{frames} & $r->{ae} & $r->{noise} \\\\\n");
      }
    $fh->print ("\\bottomrule\n\\end{longtable}\n");
  }

for my $k (['Added', \@added], ['Removed', \@removed])
  {
    my ($what, $l) = @$k;
    next unless (@$l);
    $fh->print ("\n$what tests: " . join (', ', map { '\\texttt{' . &tex ($_->{name}) . '}' } @$l) . ".\n");
  }

for my $r (@changed)
  {
    my $t = $r->{name};
    my $n = &tex ($t);
    $fh->print ("\\clearpage\n\\section*{\\texttt{$n}}\\label{$t}\n");
    $fh->print (&tex ($desc{$t}) . "\n\n") if ($desc{$t});
    $fh->print ("AE = $r->{ae} pixels in $r->{nf} of $r->{frames} frame(s); shown: " . &tex ($r->{frame})
              . ($r->{size} ? ", $r->{size}" : '') . ".\n\n");
    $fh->print ("Run-to-run noise before the merge: $r->{noise} pixels.\n\n")
      if ($r->{noise});
    next unless (-f "$out/fig/$t/base.png");
    $fh->print (<< "TEX");
\\begin{center}
\\begin{tabular}{ccc}
before & after & difference \\\\
\\includegraphics[width=0.31\\textwidth]{$t/base.png} &
\\includegraphics[width=0.31\\textwidth]{$t/new.png} &
\\includegraphics[width=0.31\\textwidth]{$t/diff.png} \\\\
TEX
    if ($r->{crop})
      {
        $fh->print (<< "TEX");
\\multicolumn{3}{c}{\\small zoom on $r->{crop}} \\\\
\\includegraphics[width=0.31\\textwidth]{$t/zoom-base.png} &
\\includegraphics[width=0.31\\textwidth]{$t/zoom-new.png} &
\\includegraphics[width=0.31\\textwidth]{$t/zoom-diff.png} \\\\
TEX
      }
    $fh->print ("\\end{tabular}\n\\end{center}\n");
  }

for my $r (grep { $_->{fig} } @added)
  {
    my $t = $r->{name};
    my $n = &tex ($t);
    $fh->print ("\\clearpage\n\\section*{\\texttt{$n} (new test)}\\label{$t}\n");
    $fh->print (&tex ($desc{$t}) . "\n\n") if ($desc{$t});
    my @s = @{ $r->{show} };
    if (scalar (@s) == 1)
      {
        $fh->print ("\\begin{center}\n\\includegraphics[width=0.8\\textwidth]{$t/$s[0]}\n\\end{center}\n");
        next;
      }
    $fh->print ("$r->{nframes} frames; shown: " . join (', ', map { &tex ($_) } @s) . ".\n\n");
    $fh->print ("\\begin{center}\n\\begin{tabular}{cc}\n");
    for my $i (0 .. $#s)
      {
        $fh->print ("\\includegraphics[width=0.47\\textwidth]{$t/$s[$i]}" . (($i % 2) ? " \\\\\n" : " &\n"));
      }
    $fh->print ("\\end{tabular}\n\\end{center}\n");
  }

$fh->print ("\\end{document}\n");
$fh->close ();

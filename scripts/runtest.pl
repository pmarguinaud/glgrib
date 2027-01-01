#!/usr/bin/perl -w
#
use strict;
use File::Path;
use Data::Dumper;
use Text::ParseWords;
use FileHandle;
use FindBin qw ($Bin);
use File::Spec;
use File::Basename qw (basename);
use File::Copy qw (copy);
use Cwd qw (getcwd);


my (%test, @test, %check);

# Check mode (CHECK=1) : frames that differ from the baseline, and tests without baseline
my (@differ, @nobase);

sub help
{
  print << 'HELP';
Usage: NAME=<test>|all [AUTO=1] [COMP=1] [CHECK=1 [BASE=<dir>]] [SAVE=<dir>] perl scripts/runtest.pl
  AUTO=1     offscreen, the frames are written in test.run/<test>/TEST_*.png
  COMP=1     mean absolute error against share/doc/glgrib/samples, in test.run/test.log
  CHECK=1    check mode : AUTO=1 with --render.antialiasing.off (reproducible frames)
  BASE=<dir> with CHECK=1 : compare each frame exactly (names, sizes, AE 0) with
             <dir>/<test>/TEST_*.png, a baseline rendered with CHECK=1; exit status 1
             if a frame differs
  SAVE=<dir> copy the frames to <dir>/<test>/ (CHECK=1 SAVE=<dir> makes a baseline)
  GLGRIB_BIN glgrib to run (default bin/glgrib); NOMOVIE=1 no TEST.png (animated PNG); GDB=1 under gdb
  HELP=1     this list; README=1 regenerate README.md and share/doc/glgrib/*.md
See share/doc/glgrib/TESTING.md. The tests :

HELP
  my @t = @test;
  while (my ($kind, $desc, $name, $opts) = splice (@t, 0, 4))
    {
      print "* $name\n";
      print "   $desc\n";
      my @o = @{ $test{$name}[1][0] };
      my @l = ('');
      while (defined (my $o = shift (@o)))
        {
          push (@l, '') if ((length ($l[-1]) + length ($o)) > 70);
          $l[-1] .= "$o ";
        }
      for (@l)
        {
          print "    $_\n";
        }
      print "\n";
    }
  exit (0);
}

sub readme
{
  my $doc = './share/doc/glgrib';
  my @t = @test;

  my ($fh, $fg, %fh) = ('FileHandle'->new (">README.md"), 'FileHandle'->new (">$doc/GLGRIB.md"));

  # The list of tested GPUs is kept in a file, so that it can be edited by hand
  my $gpus = do { my $fh = 'FileHandle'->new ("<$doc/gpus.md") or die ("Cannot open $doc/gpus.md: $!"); local $/ = undef; <$fh> };

  for ($fh, $fg)
    {
      $_->print ("
Display GRIB2 fields with OpenGL. Raster, contour, vector, colorbar, mapscale, coastlines, borders. Lat/lon, rotated lat/lon, Mercator, polar stereographic, lambert, gaussian grid.
GLFW backend for interactive display, EGL backend for batch processing without X11 display. Backends are plugins, chosen at run time (`--render.backend`; `glgrib --backends` lists those installed).
Requires OpenGL 4.5 (core profile).

Perl/Tk interface.

Tested on :

$gpus
  ");
     }

  $fh->print ("
Manual (user manual, algorithms, technical aspects) : [./share/doc/manual/README.md](./share/doc/manual/README.md).

Running the tests : [$doc/TESTING.md]($doc/TESTING.md).

![]($doc/perltk/tk1.png)
![]($doc/perltk/tk2.png)

  ");

  $fg->print ("
Running the tests : [TESTING.md](TESTING.md).

![](./perltk/tk1.png)
![](./perltk/tk2.png)

  ");


  while (my ($kind, $desc, $name, $opts) = splice (@t, 0, 4))
    {

      $opts = join (' ', @{ $opts->[0] });

      next unless ($opts =~ m/^--/o);

      # Expected failures make no image
      next if ($check{$name}{fail});

      my $title = "## $desc -- $name\n";
 
      my ($link1, $link2);

      my ($png) = map { &basename ($_) } glob ("$doc/samples/$name/TEST_0000*.png");
      $png //= 'TEST_0000.png';

      if (-f "$doc/samples/$name/TEST.png")
        {
          $link1 = "![]($doc/samples/$name/TEST.png)\n";
          $link2 = "![](samples/$name/TEST.png)\n";
        }
      else
        {
          $link1 .= "![]($doc/samples/$name/$png)\n";
          $link2 .= "![](samples/$name/$png)\n";
        }

      my $opts = "\n";

      my @o = @{ $test{$name}[1][0] };

      my @l = ('');
      while (defined (my $o = shift (@o)))
        {
          push @l, '' if (length ($l[-1]) + length ($o) > 70);
          $l[-1] .= "$o ";
        }

      $opts .= "```\n";
      for (@l)
        {
          $opts .= "    $_\n";
        }
      $opts .= "```\n";

      # Tests made of several commands : only the first one is shown
      my $ncmd = scalar (@{ $test{$name}[1] });
      $opts .= "\nFirst of $ncmd commands.\n" if ($ncmd > 1);

      my $text1 = "$title$link1$opts";
      my $text2 = "$title$link2$opts";

      unless ($fh{$kind})
        {
          my $Kind = ucfirst (lc ($kind));
          $fh{$kind} = 'FileHandle'->new (">$doc/$kind.md");

          $fh->print ("# [$Kind ...]($doc/$kind.md)\n");
          $fh->print ($text1);

          $fg->print ("# [$Kind ...]($kind.md)\n");
          $fg->print ($text2);

        }

      $fh{$kind}->print ($text2);

    }
  exit (0);
}


@test =
(
 'CLOUD'        , "Clouds, 3 layers, t1198c2.2                                      " ,  t1198_3l            => '--landscape.on --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path share/glgrib/testdata/t1198c2.2/SURFNEBUL.BASSE.grb --field[1].path share/glgrib/testdata/t1198c2.2/SURFNEBUL.MOYENN.grb --field[2].path share/glgrib/testdata/t1198c2.2/SURFNEBUL.HAUTE.grb --field[0].scale 1.03 --field[1].scale 1.04 --field[2].scale 1.05 --field[0].palette.name cloud_auto --field[1].palette.name cloud_auto --field[2].palette.name cloud_auto',
 'CLOUD'        , "Clouds, 3 layers, t1798c2.2                                      " ,  t1798_3l            => '--landscape.on --landscape.grid.path share/glgrib/testdata/t1798/Z.grb --field[0].path share/glgrib/testdata/t1798/SURFNEBUL.BASSE.grb --field[1].path share/glgrib/testdata/t1798/SURFNEBUL.MOYENN.grb --field[2].path share/glgrib/testdata/t1798/SURFNEBUL.HAUTE.grb --field[0].scale 1.03 --field[1].scale 1.04 --field[2].scale 1.05 --field[0].palette.name cloud_auto --field[1].palette.name cloud_auto --field[2].palette.name cloud_auto',
 'LAMBERT'      , "AROME 1.3km                                                      " ,  arome13             => '--field[0].path share/glgrib/testdata/aro1.3/CLSVENT.ZONAL.grb share/glgrib/testdata/aro1.3/CLSVENT.MERIDIEN.grb --field[0].type VECTOR  --view-{ --lon 2 --lat 46.2 --fov 3 }- --field[0].palette.colors black green --field[0].palette.values 0.  20.  --field[0].vector.arrow.color red --coast.lines.color cyan --coast.on',
 'LAMBERT'      , "AROME, Lambert geometry                                          " ,  aro                 => '--field[0].path share/glgrib/testdata/aro2.5/SURFIND.TERREMER.grb --field[0].palette.name cold_hot --field[0].scale 1.00 --view.lat 46.2 --view.lon 2.0 --view.fov 5 --coast.on --grid.on',
 'LAMBERT'      , "AROME, Lambert geometry, polar stereo                            " ,  aro_polar           => '--field[0].path share/glgrib/testdata/aro2.5/SURFIND.TERREMER.grb --field[0].palette.name cold_hot --field[0].scale 1.00 --view.lat 46.2 --view.lon 2.0  --coast.on --grid.on --view.projection POLAR_NORTH --view.lat 70 --view.fov 27.5',
 'STRING'       , "Contour with labels                                              " ,  contourlabels2      => '--landscape.on --field[0].path share/glgrib/testdata/z500.grb --field[0].scale 1.01 --field[0].type CONTOUR --view.lat 56 --view.lon 20 --field[0].contour.labels.on --grid.on --grid.color black --field[0].palette.colors red  --field[0].contour.levels 48000 48500 49000 49500 50000 50500 51000 51500 52000 52500 53000 53500 54000 54500 55000 55500 56000 56500 57000 57500 --field[0].contour.labels-{ --font.color.foreground white --font.color.background black --font.bitmap.scale 0.04 --format \'%.0f\' }- --coast.on --coast.lines.color pink',
 'STRING'       , "Font background color                                            " ,  background          => '--landscape.on --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 --scene.date.on --scene.date.font.bitmap.scale 0.03 --scene.date.font.color.foreground red --scene.date.font.color.background white',
 'MISC'         , "Cities                                                           " ,  cities              => '--landscape.on --cities.on --cities.points.scale 1.01 --cities.points.size.value 1 --cities.points.size.variable.on --view.lat 46.7 --view.lon 2 --view.fov 2 --cities.points.size.value 2 --cities.labels.on --cities.labels.font.color.foreground red --cities.labels.font.bitmap.scale 0.025',
 'MISC'         , "Enable debug mode                                                " ,  debug               => '--landscape.on --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 --render.debug.on',
 'PALETTE'      , "Display field with palette gradient color                        " ,  palette_values_grad => '--landscape.on --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 --field[0].palette-{ --colors "#00000000" "#008bff" "#01f8e9" "#05cf66" "#34c00c" "#b6e904" "#ffe600" "#ffb500" "#ff6900" "#ff0f00" "#b3003e" "#570088" --values 0 2 6 10 14 18 22 26 30 34 38 42 --min 0 --max 46 }- --colorbar.on --render.width 1200',
 'PALETTE'      , "Select palette automatically                                     " ,  bw                  => '--landscape.on --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03',
 'PALETTE'      , "Stored palette of classes (blue_red_12), transparent middle      " ,  palette_classes     => '--field[0].path share/glgrib/testdata/t850.grb --field[0].palette.name blue_red_12 --colorbar.on --coast.on --view.lon 10 --view.lat 45 --view.fov 30',
 'MISC'         , "Colorbar                                                         " ,  colorbar            => '--landscape.on --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 --colorbar.on --colorbar.font.color.foreground green --render.width 1000',
 'CONTOUR'      , "Medium-res contour and raster, global geometry                   " ,  contour_latlon4     => '--render.width 1024 --render.height 1024 --field[0].scale 1.0 --field[0].path share/glgrib/testdata/glob025/lfpw_0_0_0_pl_1000_t.grib2 --field[1].path share/glgrib/testdata/glob025/lfpw_0_0_0_pl_1000_t.grib2 --field[1].palette.colors black --field[1].type CONTOUR --field[1].scale 1.001',
 'CONTOUR'      , "Low-res contour                                                  " ,  contour1            => '--render.width 1024 --render.height 1024 --landscape.on --landscape.path landscape/black.bmp --field[0].path share/glgrib/testdata/contour/t0049.grb --field[0].scale 1.03 --field[0].type CONTOUR',
 'CONTOUR'      , "Medium-res contour                                               " ,  contour2            => '--render.width 1024 --render.height 1024 --landscape.on --landscape.path landscape/black.bmp --field[0].path share/glgrib/testdata/contour/t0479.grb --field[0].scale 1.03 --field[0].type CONTOUR',
 'CONTOUR'      , "High-res contour                                                 " ,  contour3            => '--render.width 1024 --render.height 1024 --landscape.on --landscape.path landscape/black.bmp --field[0].path share/glgrib/testdata/contour/t1798.grb --field[0].scale 1.03 --field[0].type CONTOUR',
 'CONTOUR'      , "Contour & raster, Lambert geometry                               " ,  contour_aro1        => '--field[0].path share/glgrib/testdata/aro_small/S041WIND.U.PHYS.grb --field[0].scale 1.00 --field[0].palette.name cold_hot --field[1].path share/glgrib/testdata/aro_small/S041WIND.U.PHYS.grb --field[1].scale 1.03 --field[1].type CONTOUR --view.lon 26.64 --view.lat 67.36 --view.fov 0.5 --coast.on --grid.on',
 'CONTOUR'      , "Contour & raster, Lambert geometry                               " ,  contour_aro2        => '--field[0].path share/glgrib/testdata/aro2.5/S090WIND.U.PHYS.grb --field[0].scale 1.00 --field[0].palette.name cold_hot --field[1].path share/glgrib/testdata/aro2.5/S090WIND.U.PHYS.grb --field[1].scale 1.03 --field[1].type CONTOUR --view.lat 46.2 --view.lon 2.0 --view.fov 5 --coast.on --grid.on',
 'DIFF'         , "Contour in diff mode, global lat/lon geometry                    " ,  contour_diff        => '--field[0].diff.on --field[0].type CONTOUR --field[0].path share/glgrib/testdata/glob01/lfpw_0_3_1_sfc_0_prmsl+0000.grib2 share/glgrib/testdata/glob01/lfpw_0_3_1_sfc_0_prmsl+0102.grib2 --field[0].scale 1.01 --landscape.on --landscape.color white  --field[0].user_pref.off',
 'CONTOUR'      , "Low-res simple contour, limited area lat/lon geometry            " ,  contour_latlon1     => '--render.width 1024 --render.height 1024 --landscape.on --landscape.path landscape/black.bmp --field[0].path share/glgrib/testdata/contour/latlon9x6.grb --field[0].scale 1.03 --field[0].type CONTOUR',
 'CONTOUR'      , "Low-res simple contour, limited area lat/lon geometry            " ,  contour_latlon2     => '--render.width 1024 --render.height 1024 --landscape.on --landscape.path landscape/black.bmp --field[0].path share/glgrib/testdata/contour/latlon18x13.grb --field[0].scale 1.03 --field[0].type CONTOUR',
 'CONTOUR'      , "Medium-res contour, limited area lat/lon geometry                " ,  contour_latlon3     => '--render.width 1024 --render.height 1024 --landscape.on --landscape.path landscape/black.bmp --field[0].path share/glgrib/testdata/eurat01/lfpw_0_0_0_pl_1000_t.grib2 --field[0].scale 1.03 --field[0].type CONTOUR',
 'CONTOUR'      , "Contour on stretched/rotated gaussian geometry                   " ,  contour_stretched   => '--render.width 1024 --render.height 1024 --field[0].path share/glgrib/testdata/t1198c2.2/Z.grb --field[0].scale 1.03 --field[0].type CONTOUR',
 'CONTOUR'      , "Contour of a field with missing values (sea surface temperature) " ,  contour_missing     => '--render.width 1024 --render.height 1024 --landscape.on --field[0].path share/glgrib/testdata/sst.grib --field[0].scale 1.01 --field[0].type CONTOUR --field[0].contour.number 20 --field[0].palette.colors \'#ffd000\' --field[0].contour.widths 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 2 --coast.on --coast.lines.color white --view.lat 44 --view.lon 0 --view.fov 4',
 'CONTOUR'      , "Contour lines reaching the boundary of a limited area domain     " ,  contour_boundary    => '--render.width 1024 --render.height 1024 --field[0].path share/glgrib/testdata/contour/latlon9x6.grb --field[0].scale 1.00 --field[0].scalar.wireframe.on --field[1].path share/glgrib/testdata/contour/latlon9x6.grb --field[1].scale 1.01 --field[1].type CONTOUR --field[1].palette.colors white --field[1].contour.widths 3 3 3 3 3 3 3 3 3 3 --view.lat 45.65 --view.lon 6.39 --view.fov 10',
 'CONTOUR'      , "Contour with dashed lines, gaussian geometry                     " ,  dashed1             => '--landscape.on --landscape.wireframe.on --landscape.grid.path share/glgrib/testdata/contour/t0479.grb --render.width 1024 --render.height 1024 --field[0].palette.colors white --field[0].path share/glgrib/testdata/contour/t0479.grb --field[0].scale 1.00 --field[0].type CONTOUR --field[0].contour.lengths 100 --field[0].contour.patterns X- --view.fov 5',
 'CONTOUR'      , "Contour with dashed thick lines, gaussian geometry               " ,  dashed2             => '--landscape.on --landscape.wireframe.on --landscape.grid.path share/glgrib/testdata/contour/t0479.grb --render.width 1024 --render.height 1024 --field[0].palette.colors white --field[0].path share/glgrib/testdata/contour/t0479.grb --field[0].scale 1.01 --field[0].type CONTOUR --field[0].contour.lengths 100 --field[0].contour.patterns XXXXXXXXX-X- --view.fov 5 --field[0].contour.widths 5',
 'CONTOUR'      , "Contour with dashed thick colored lines, gaussian geometry       " ,  dashed3             => '--landscape.on --landscape.wireframe.on --landscape.grid.path share/glgrib/testdata/contour/t0479.grb --render.width 1024 --render.height 1024 --field[0].path share/glgrib/testdata/contour/t0479.grb --field[0].scale 1.01 --field[0].type CONTOUR --field[0].contour.lengths 100 --field[0].contour.patterns XXXXXXXXX-X- --view.fov 5 --field[0].contour.widths 5 --field[0].palette.colors red green blue',
 'MISC'         , "Display French departements                                      " ,  departements        => '--departements.on --departements.lines.color blue --departements.lines.selector "code_insee = 23 or code_insee = 19 or code_insee = 87" --view.lon 2 --view.lat 46.7 --view.fov 5 --coast.on',
 'CLOUD'        , "Temperature field on Europe, over global cloud fields            " ,  eurat01             => '--landscape.on --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[1].path share/glgrib/testdata/eurat01/lfpw_0_0_0_pl_1000_t.grib2 --field[0].scale 1.02 --field[1].scale 1.03 --field[0].palette.name cloud_auto --field[1].palette.name cold_hot',
 'MISC'         , "Test FA format, display sea fraction                             " ,  fa                  => '--field[0].path share/glgrib/testdata/fa/PGD.t479.fa%SFX.FRAC_SEA --field[0].scale 1.03',
 'SCALAR'       , "Surface temperature, global lat/lon field                        " ,  glob01              => '--field[0].path share/glgrib/testdata/glob01/lfpw_0_0_0_sfc_0_t.grib2 --field[0].scale 1.00 --field[0].palette.name cold_hot --coast.on --grid.on',
 'SCALAR'       , "Lambert geometry, French Guyana                                  " ,  guyane              => '--landscape.on --field[0].user_pref.off --field[0].path share/glgrib/testdata/aro_guyane/SURFTEMPERATURE.grb --field[0].palette.name cold_hot --field[0].scale 1.01 --view.lat 5 --view.lon -51 --view.fov 3 --coast.on --grid.on',
 'MISC'         , "Image on top of cloud fields                                     " ,  image               => '--landscape.on --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 --scene.image.on --scene.image.path share/glgrib/testdata/image/B.bmp --scene.image.x0 0. --scene.image.y0 0. --scene.image.x1 0.1 --scene.image.y1 0.1',
 'MISC'         , "Interpolate field over time                                      " ,  interpolation       => '--field[0].path share/glgrib/testdata/interp/01.grb share/glgrib/testdata/interp/36.grb --field[0].scale 1.03 --field[0].palette.name cold_hot --view.lon 2 --view.lat 46.7 --view.fov 5 --scene.interpolation.on --scene.interpolation.frames 71 --render.width 1000 --render.height 1000 --scene.date.font.bitmap.scale 0.03 --scene.date.font.color.foreground red --scene.date.on --coast.on --grid.on  --render.offscreen.on --render.offscreen.frames 72',
 'LANDSCAPE'    , "Landscape over Europe only                                       " ,  landscape_eurat01   => '--landscape.on --landscape.grid.path share/glgrib/testdata/eurat01/lfpw_0_0_0_pl_1000_t.grib2 --coast.on --grid.on',
 'MISC'         , "Display mapscale                                                 " ,  mapscale            => '--landscape.on --mapscale.on',
 'PROJECTION'   , "Display contour field using Mercator projection                  " ,  mercator            => '--field[0].diff.on --field[0].user_pref.off --field[0].type CONTOUR --field[0].path share/glgrib/testdata/glob01/lfpw_0_3_1_sfc_0_prmsl+0000.grib2 share/glgrib/testdata/glob01/lfpw_0_3_1_sfc_0_prmsl+0102.grib2 --field[0].scale 1.01 --view.projection MERCATOR --landscape.on --view.fov 67.2',
 'PROJECTION'   , "Display contour field using different origin                     " ,  mercator_origin     => '--field[0].path ./share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb  --grid.on --coast.on --coast.lines.color black --view.projection MERCATOR --view.transformation PERSPECTIVE --view.lon 0 --view.lat -45 --view.roll 0 --view.pitch 0 --view.yaw 0 --view.fov 67.2 --view.distance 6 --view.center.on --view.clip  --view.clip.on --view.clip.dlat 5 --view.clip.xmin 0 --view.clip.xmax 1 --view.clip.ymin 0 --view.clip.ymax 1 --view.zoom  --view.zoom.off --view.zoom.lon 2 --view.zoom.lat 46.7 --view.zoom.stretch 0.5 --view.trans.on --view.trans.matrix 0.707106781186548 0 0.707106781186548 0 1 0 -0.707106781186548 0 0.707106781186548',
 'PROJECTION'   , "Display contour field using different origin                     " ,  polar_origin        => '--field[0].path ./share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb  --grid.on --coast.on --coast.lines.color black --render.width 1200 --render.height 800  --view.projection POLAR_NORTH --view.transformation PERSPECTIVE --view.lon -73.4742 --view.lat 43.9614 --view.roll 0 --view.pitch 0 --view.yaw -2 --view.fov 40 --view.distance 6 --view.center.on --view.clip  --view.clip.on --view.clip.dlat 5 --view.clip.xmin 0 --view.clip.xmax 1 --view.clip.ymin 0 --view.clip.ymax 1 --view.zoom  --view.zoom.off --view.zoom.lon 2 --view.zoom.lat 46.7 --view.zoom.stretch 0.5 --view.trans.on --view.trans.matrix 0.707106781186548 0 0.707106781186548 0 1 0 -0.707106781186548 0 0.707106781186548',
 'MISC'         , "Display field with missing values                                " ,  missingvalue        => '--field[0].path share/glgrib/testdata/t49/SFX.CLAY.grb --coast.on --grid.on --field[0].user_pref.off',
 'MISC'         , "Display field with keeping field values in RAM                   " ,  novalue             => '--landscape.on --landscape.grid.path share/glgrib/testdata/t1798/Z.grb --field[0].path share/glgrib/testdata/t1798/SURFNEBUL.BASSE.grb --field[0].scale 1.03 --field[0].palette.name cloud_auto --field[0].no_value_pointer.on',
 'MISC'         , "Display field in offscreen mode                                  " ,  offscreen           => '--landscape.on --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb --render.offscreen.on --render.offscreen.frames 36 --scene.light.rotate.on --scene.light.on --field[0].path share/glgrib/testdata/t1198c2.2/SURFNEBUL.BASSE.grb --field[0].scale 1.03 --field[0].palette.name cloud_auto --scene.light.rotate.rate 10',
 'MISC'         , "Display field with options in file                               " ,  optionsfile         => '--{share/glgrib/testdata/options.list}',
 'PALETTE'      , "Display field with discrete palette                              " ,  palette_values      => '--landscape.on --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 --field[0].palette-{ --colors "#00000000" "#008bff" "#01f8e9" "#05cf66" "#34c00c" "#b6e904" "#ffe600" "#ffb500" "#ff6900" "#ff0f00" "#b3003e" "#570088" --values 0 2 6 10 14 18 22 26 30 34 38 42 46 --min 0 --max 46 }- --colorbar.on --render.width 1200',
 'DIFF'         , "Display field difference                                         " ,  scalar_diff         => '--field[0].diff.on --field[0].path share/glgrib/testdata/interp/01.grb share/glgrib/testdata/interp/36.grb --field[0].scale 1.01 --view.lon 2 --view.lat 46.7 --view.fov 5 --field[0].palette-{ --name cold_hot --min -10 --max +10 }-',
 'MISC'         , "Select field from GRIB file                                      " ,  select_grib         => '--landscape.on --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path share/glgrib/testdata/t1198c2.2/N.grb%"parameterCategory=6,year=2019" --field[0].scale 1.03',
 'SHELL'        , "Read commands from a file                                        " ,  shell_batch         => '--shell.on --shell.script scripts/tests/shell_batch.in',
 'SHELL'        , "Test interactive shell                                           " ,  shell               => '--landscape.on --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 --shell.on --shell.script scripts/tests/shell.in',
 'VECTOR'       , "Wind Australia                                                   " ,  windaustralia3      => '--field[0].path share/glgrib/testdata/uv200.grib%paramId=131 share/glgrib/testdata/uv200.grib%paramId=132 --field[0].type VECTOR --coast.on  --view.lat -37 --view.lon 140 --view.fov 11.3 --field[0].vector.norm.off --land.on  --landscape.on --landscape.color "#333333" --landscape.scale 0.999 --coast.on --coast.lines.color black --coast.lines.path "share/glgrib/coastlines/gshhg/GSHHS_bin/gshhs_i.b"  --field[0].vector.scale 1  --render.width 1200 --field[0].scale 1.001 --view.projection LATLON   --field[0].palette.colors "#1cb8a6" "#19c25c" "#24cb15" "#80d511" "#e0d50d" "#ea7209" "#f50408" "#ff007f" --field[0].palette.values 20 30 40 50 60 70 80 90 100 --field[0].vector.arrow.color "#00000000" --field[0].vector.arrow.fixed.on  --field[0].vector.arrow.min 10  --land.layers[0].color black --coast.on --coast.lines.color "#555555" --colorbar.on --field[0].vector.density 75.3 --field[0].vector.scale 2',
 'VECTOR'       , "Wind on small AROME domain (raster & vector)                     " ,  small_aro           => '--field[0].type VECTOR --field[0].path share/glgrib/testdata/aro_small/S041WIND.U.PHYS.grb share/glgrib/testdata/aro_small/S041WIND.V.PHYS.grb --field[0].scale 1.00 --view.lon 26.64 --view.lat 67.36 --view.fov 0.5 --coast.on --grid.on',
 'MISC'         , "Low-res ARPEGE resolution                                        " ,  small               => '--landscape.on --landscape.grid.path share/glgrib/testdata/t49/Z.grb --field[0].scale 1.01 --field[0].path share/glgrib/testdata/t49/SFX.CLAY.grb --coast.on --grid.on --field[0].user_pref.off',
 'STRING'       , "Display text                                                     " ,  text                => '--landscape.on --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 --scene.text.on --scene.text.s "coucou" --scene.text.x 0.0 --scene.text.y 1.0 --scene.text.a NW --scene.text.font.bitmap.scale 0.03 --scene.text.font.color.foreground black --scene.text.font.color.background white',
 'STRING'       , "Display title (field name)                                       " ,  title               => '--landscape.on --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 --scene.title.on',
 'STRING'       , "Overlapping strings (white text and city labels)                 " ,  text_overlap        => '--landscape.on --cities.on --cities.points.scale 1.01 --cities.points.size.value 1 --cities.points.size.variable.on --cities.labels.on --cities.labels.font.color.foreground white --cities.labels.font.bitmap.scale 0.025 --view.lat 51.3 --view.lon 6.5 --view.fov 1.5 --scene.text.on --scene.text.s OVERLAP XXXXXXX --scene.text.x 0.05 0.12 --scene.text.y 0.88 0.9 --scene.text.a W W --scene.text.side LEFT --scene.text.font.bitmap.scale 0.08 --scene.text.font.color.foreground white',
 'STRING'       , "Unicode text (UTF-8), missing characters drawn as boxes          " ,  text_unicode        => '--render.width 900 --render.height 260 --scene.text.on --scene.text.s "ASCII : Meteo-France, 25 C" "UTF-8 : Météo-France, 25°C, Łódź, Δp" --scene.text.x 0.05 0.05 --scene.text.y 0.7 0.3 --scene.text.a W W --scene.text.side LEFT --scene.text.font.bitmap.scale 0.15 --scene.text.font.color.foreground black --scene.text.font.color.background white',
 'STRING'       , "Proportional font (DejaVu Sans), alignments, kerning             " ,  text_proportional   => '--render.width 900 --render.height 300 --scene.text.on --scene.text.s "+" "AVATAR Wy (SW)" "+" "Météo 25°C (S)" "+" "Δp=−3 hPa (SE)" "+" "Москва (NW)" "+" "Αθήνα (C)" "+" "m s⁻¹ (NE)" --scene.text.x 0.1 0.1 1.5 1.5 2.9 2.9 0.1 0.1 1.5 1.5 2.9 2.9 --scene.text.y 0.75 0.75 0.75 0.75 0.75 0.75 0.3 0.3 0.3 0.3 0.3 0.3 --scene.text.a C SW C S C SE C NW C C C NE --scene.text.side LEFT --scene.text.font.bitmap.path fonts/dejavu-sans.txt --scene.text.font.bitmap.scale 0.12 --scene.text.font.color.foreground black --scene.text.font.color.background white',
 'STRING'       , "City labels with a proportional font (DejaVu Sans)               " ,  cities_proportional => '--landscape.on --cities.on --cities.points.scale 1.01 --cities.points.size.value 1 --cities.points.size.variable.on --cities.labels.on --cities.labels.font.color.foreground white --cities.labels.font.bitmap.scale 0.025 --cities.labels.font.bitmap.path fonts/dejavu-sans.txt --view.lat 51.3 --view.lon 6.5 --view.fov 1.5',
 'STRING'       , "SDF font (DejaVu Sans) at several sizes, halo                    " ,  text_sdf            => '--render.width 900 --render.height 400 --landscape.on --view.lat 24 --view.lon 10 --view.fov 4 --scene.title.y 0.95 --scene.text.on --scene.text.s "Météo-France 25°C, halo" "Łódź, Москва, Αθήνα" --scene.text.x 0.02 0.02 --scene.text.y 0.12 0.04 --scene.text.a W W --scene.text.side LEFT --scene.text.font.bitmap.path fonts/dejavu-sans.sdf.txt --scene.text.font.bitmap.scale 0.05 --scene.text.font.color.foreground white --scene.text.font.color.background black --scene.text.font.halo.width 0.1 --scene.title.on --scene.title.text "Δp=−3 hPa (box)" --scene.title.font.bitmap.path fonts/dejavu-sans.sdf.txt --scene.title.font.bitmap.scale 0.16 --scene.title.font.color.foreground black --scene.title.font.color.background white',
 'STRING'       , "City labels with an SDF font and a halo                          " ,  cities_sdf          => '--landscape.on --cities.on --cities.points.scale 1.01 --cities.points.size.value 1 --cities.points.size.variable.on --cities.labels.on --cities.labels.font.color.foreground white --cities.labels.font.color.background black --cities.labels.font.halo.width 0.12 --cities.labels.font.bitmap.scale 0.025 --cities.labels.font.bitmap.path fonts/dejavu-sans.sdf.txt --view.lat 51.3 --view.lon 6.5 --view.fov 1.5',
 'STRING'       , "City labels, collision handling (larger cities first)            " ,  cities_collision    => '--landscape.on --cities.on --cities.points.scale 1.01 --cities.points.size.value 1 --cities.points.size.variable.on --cities.labels.on --cities.labels.population_min 300000 --cities.labels.collision.on --cities.labels.font.color.foreground white --cities.labels.font.color.background black --cities.labels.font.halo.width 0.12 --cities.labels.font.bitmap.scale 0.025 --cities.labels.font.bitmap.path fonts/dejavu-sans.sdf.txt --view.lat 48 --view.lon 8 --view.fov 6',
 'MISC'         , "Test travelling option                                           " ,  travelling          => '--scene.travelling.on --scene.travelling.frames 71 --scene.travelling.pos1.lon 0 --scene.travelling.pos1.lat 0 --scene.travelling.pos1.fov 30 --scene.travelling.pos2.lon 90 --scene.travelling.pos2.lat 45 --scene.travelling.pos2.fov 10 --landscape.on --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 --render.offscreen.on --render.offscreen.frames 72',
 'MISC'         , "Light at the position of the sun on a date                       " ,  lightdate           => '--landscape.on --scene.light.on --scene.light.date 2024/11/03_12:00:00 --coast.on --grid.on --view.lat 20',
 'MISC'         , "Light at the position of the sun on the date of the field        " ,  lightgrib           => '--landscape.on --field[0].path share/glgrib/testdata/interp/01.grb share/glgrib/testdata/interp/36.grb --field[0].scale 1.01 --field[0].palette.name cold_hot --scene.light.on --scene.light.date_from_grib.on --scene.date.on --scene.interpolation.on --scene.interpolation.frames 4 --render.offscreen.on --render.offscreen.frames 5 --view.lon 2 --view.lat 46.7 --view.fov 12 --coast.on',
 'MISC'         , "View centred where the local solar time is 9 h                   " ,  lonathour           => '--landscape.on --field[0].path share/glgrib/testdata/interp/36.grb --field[0].scale 1.01 --field[0].palette.name cold_hot --scene.light.on --scene.light.date_from_grib.on --scene.lon_at_hour 9 --scene.date.on --coast.on',
 'VECTOR'       , "Display vector norm & arrow, Lambert geometry                    " ,  vector              => '--field[0].type VECTOR --field[0].path share/glgrib/testdata/aro2.5/S090WIND.U.PHYS.grb share/glgrib/testdata/aro2.5/S090WIND.V.PHYS.grb --field[0].scale 1.00 --field[0].vector.arrow.color green --view.lat 46.2 --view.lon 2.0 --view.fov 5 --coast.on --grid.on',
 'VECTOR'       , "Display vector norm, global lat/lon geometry                     " ,  vector_glob25       => '--landscape.on --landscape.grid.path share/glgrib/testdata/arpt1798_wind/lfpw_0_2_2_sfc_20_u.grib2 --field[0].type VECTOR --field[0].path share/glgrib/testdata/arpt1798_wind/glob25_+1.grb share/glgrib/testdata/arpt1798_wind/glob25_+1.grb --field[0].scale 1.01 --coast.on --grid.on --field[0].vector.norm.off',
 'VECTOR'       , "Vector arrow, stretched/rotated gaussian geometry                " ,  vector_t1798        => '--landscape.on --landscape.grid.path share/glgrib/testdata/arpt1798_wind/+1.grb --field[0].type VECTOR --field[0].path share/glgrib/testdata/arpt1798_wind/+1.grb share/glgrib/testdata/arpt1798_wind/+1.grb --field[0].scale 1.01 --coast.on --grid.on --field[0].vector.norm.off',
 'LANDSCAPE'    , "Display landscape in WebMercator projection                      " ,  webmercator         => '--landscape-{ --on --path ./share/glgrib/landscape/WebMercator_00006_00021_00028_00037_00035.ORTHOIMAGERY.ORTHOPHOTOS.png --projection WEBMERCATOR }- --grid.on',
 'VECTOR'       , "Display wind on stretched/rotated gaussian geometry              " ,  wind_arp            => '--landscape.on --landscape.grid.path share/glgrib/testdata/t31c2.4/Z.grb --field[0].type VECTOR --field[0].path share/glgrib/testdata/t31c2.4/S015WIND.U.PHYS.grb share/glgrib/testdata/t31c2.4/S015WIND.V.PHYS.grb --field[0].scale 1.01 --coast.on --grid.on --field[0].vector.norm.off',
 'VECTOR'       , "Wind on global lat/lon geometry                                  " ,  wind_glob25         => '--landscape.on --landscape.grid.path share/glgrib/testdata/arpt1798_wind/lfpw_0_2_2_sfc_20_u.grib2 --field[0].type VECTOR --field[0].path share/glgrib/testdata/arpt1798_wind/lfpw_0_2_2_sfc_20_u.grib2 share/glgrib/testdata/arpt1798_wind/lfpw_0_2_3_sfc_20_v.grib2 --field[0].scale 1.01 --coast.on --grid.on --field[0].vector.norm.off',
 'VECTOR'       , "Wind with missing values in v only                               " ,  vector_missing_v    => '--field[0].path share/glgrib/testdata/wind+temp/glob15/lfpw_0_2_2_pl_850_u.grib2 share/glgrib/testdata/wind+temp/glob15/lfpw_0_2_3_pl_850_v_box.grib2 --field[0].type VECTOR --field[0].vector.arrow.color black --field[0].palette.name cold_hot --field[0].scale 1.02 --landscape.on --view.lat 35 --view.lon -35 --view.fov 15 --coast.on',
 'VECTOR'       , "Vector norm after a scalar field with a mask                     " ,  vector_norm_mask    => '--field[0].path share/glgrib/testdata/wind+temp/glob025/P900TEMPERATURE.grb --field[0].palette.name cold_hot --field[0].scalar.mask.on --field[0].scalar.mask.frames 10 --field[0].scale 1.02 --field[1].path share/glgrib/testdata/wind+temp/glob025/P900WIND.U.PHYS.grb share/glgrib/testdata/wind+temp/glob025/P900WIND.V.PHYS.grb --field[1].type VECTOR --field[1].vector.arrow.off --field[1].palette.name summer --render.offscreen.on --render.offscreen.frames 6',
 'VECTOR'       , "Wind on stretched/rotated gaussian geometry                      " ,  wind_t1798          => '--landscape.on --landscape.grid.path share/glgrib/testdata/arpt1798_wind/S105WIND.U.PHYS.grb --field[0].type VECTOR --field[0].path share/glgrib/testdata/arpt1798_wind/S105WIND.U.PHYS.grb share/glgrib/testdata/arpt1798_wind/S105WIND.V.PHYS.grb --field[0].scale 1.01 --coast.on --grid.on --field[0].vector.norm.off',
 'STREAM'       , "Streamlines on t1198c2.2 (surface)                               " ,  stream_t1198c22     => '--field[0].scale 1.01 --field[0].path share/glgrib/testdata/wind+temp/t1198c2.2/S105WIND.U.PHYS.grb share/glgrib/testdata/wind+temp/t1198c2.2/S105WIND.V.PHYS.grb --field[0].type STREAM --field[0].palette-{ --colors grey green --min 0. --max 40. --values 0. 40. }- --field[0].stream.width 1.0 --field[0].stream.density 1.0 --field[1].scale 1.01 --field[1].path share/glgrib/testdata/wind+temp/t1198c2.2/S105WIND.U.PHYS.grb share/glgrib/testdata/wind+temp/t1198c2.2/S105WIND.V.PHYS.grb --field[1].type VECTOR --field[1].vector.norm.off --field[1].vector.arrow.color red --grid.on --grid.color red --grid.scale 1.02 --coast.lines.scale 1.02 --coast.on --coast.lines.color red --landscape.on --landscape.path landscape/white.png',
 'STREAM'       , "Streamlines on GLOB025 (high level)                              " ,  stream_glob025      => '--field[0].path share/glgrib/testdata/wind+temp/glob025/P020WIND.U.PHYS.grb share/glgrib/testdata/wind+temp/glob025/P020WIND.V.PHYS.grb --field[0].type STREAM --field[0].palette-{ --colors grey green --min 0. --max 40. --values 0. 40. }- --field[0].stream.width 1.0 --field[1].type VECTOR --field[1].path share/glgrib/testdata/wind+temp/glob025/P020WIND.U.PHYS.grb share/glgrib/testdata/wind+temp/glob025/P020WIND.V.PHYS.grb --field[1].vector.arrow.color red --field[1].vector.scale 5 --field[1].scale 1.01 --grid.on --landscape.on --landscape.path landscape/white.bmp --field[0].scale 1.01 --grid.color pink --coast.on --coast.lines.color pink --field[1].vector.norm.off',
 'STREAM'       , "Streamlines on EURAT01 (surface)                                 " ,  stream_eurat01      => '--field[0].path share/glgrib/testdata/wind+temp/eurat01/H020WIND.U.PHYS.grb share/glgrib/testdata/wind+temp/eurat01/H020WIND.V.PHYS.grb --field[0].type STREAM --field[0].palette-{ --colors grey green --min 0. --max 40. --values 0. 40. }- --field[0].stream.width 1.0 --field[1].type VECTOR --field[1].path share/glgrib/testdata/wind+temp/eurat01/H020WIND.U.PHYS.grb share/glgrib/testdata/wind+temp/eurat01/H020WIND.V.PHYS.grb --field[1].vector.arrow.color red --field[1].vector.scale 5 --field[1].scale 1.01 --grid.on --landscape.on --landscape.path landscape/white.bmp --field[0].scale 1.01 --grid.color pink --coast.on --coast.lines.color pink --view.lat 45 --view.lon 5 --view.fov 10 --field[1].vector.norm.off',
 'STREAM'       , "Streamlines on AROME 2.5km (surface)                             " ,  stream_lambert      => '--field[0].path share/glgrib/testdata/aro2.5/S090WIND.U.PHYS.grb share/glgrib/testdata/aro2.5/S090WIND.V.PHYS.grb --field[0].type STREAM --field[0].palette-{ --colors grey green --min 0. --max 40. --values 0. 40. }- --field[0].stream.width 0.0 --field[0].stream.density 0.5 --field[0].stream.width 0.5 --field[1].type VECTOR --field[1].path share/glgrib/testdata/aro2.5/S090WIND.U.PHYS.grb share/glgrib/testdata/aro2.5/S090WIND.V.PHYS.grb --field[1].vector.arrow.color red --field[1].vector.scale 1 --field[1].scale 1.01 --grid.on --landscape.on --landscape.path landscape/white.bmp --field[0].scale 1.01 --grid.color pink --coast.on --coast.lines.color pink --view.lon 2 --view.lat 46.7 --view.fov 4 --field[1].vector.norm.off',
 'POINTS'       , "Gaussian grid wireframe                                          " ,  gauss_wireframe     => '--field[0]-{ --path share/glgrib/testdata/wind+temp/t0149c2.2/S105TEMPERATURE.grb --scalar.wireframe.on }-  --coast.on --view.lon 2 --view.lat 46.7 --view.fov 5',
 'POINTS'       , "Gaussian grid wireframe, stretching pole on Greenwich meridian   " ,  gauss_greenwich     => '--field[0]-{ --path share/glgrib/testdata/wind+temp/t0149c2.2_greenwich/S105TEMPERATURE.grb --scalar.wireframe.on }-  --coast.on --view.lon 0 --view.lat 46.47 --view.fov 25',
 'POINTS'       , "Scalar field displayed using points                              " ,  points_scalar       => '--field[0]-{ --path share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --scalar.points-{ --on --size.value 0.5 --size.variable.on --size.factor.off }-  }-  --coast.on --coast.lines.color green',
 'POINTS'       , "Scalar field with points (stretched/rotated grid)                " ,  points_scalar_rot   => '--field[0]-{ --scale 1.01 --path share/glgrib/testdata/wind+temp/t0149c2.2/S105TEMPERATURE.grb --scalar.points-{ --on --size.value 0.2 --size.variable.on --size.factor.on }-  }-  --coast.on --coast.lines.color green --landscape.on',
 'SCALAR'       , "Scalar field on octahedral grid                                  " ,  gauss_octahedral    => '--field[0].path ./share/glgrib/testdata/ecmwf/ecmf_0_1_0_ml_137_q.grib2  --field[0].palette.colors gray cyan blue  --field[0].palette.values 0 0.005 0.03  --colorbar.on --render.width 1200',
 'LANDSCAPE'    , "Landscape with orography (T479)                                  " ,  land_orography      => '--landscape.on --landscape.grid.path ./share/glgrib/testdata/t479/Z.grb  --landscape.geometry.height.on --landscape.geometry.height.scale 200 --landscape.geometry.height.path ./share/glgrib/testdata/t479/Z.grb --landscape.flat.off',
 'SPECTRAL'     , "Spherical harmonic (T1198)                                       " ,  harmonic            => '--field[0].path share/glgrib/testdata/harmonics/SPEC.+0008.+0004.grb --field[0].palette-{ --colors blue green red  --values -1 0. 1 }- --field[0].geometry.height.on --field[0].geometry.height.scale 186000 --view.fov 25 --view.lon 20 --scene.light.on',
 'SPECTRAL'     , "Spherical harmonic (T1198C2.2)                                   " ,  harmonic_stretch    => '--field[0].path share/glgrib/testdata/harmonics/SPEC.+0008.+0004_stretched.grb --field[0].palette-{ --colors blue green red  --values -1 0. 1 }- --field[0].geometry.height.on --field[0].geometry.height.scale 186000 --view.fov 25 --view.lon 20 --scene.light.on',
 'SPECTRAL'     , "Spherical harmonic (T1198)                                       " ,  tharmonic1          => '--field[0].path share/glgrib/testdata/wind+temp/t1198/S105TEMPERATURE.grb --field[1].path share/glgrib/testdata/harmonics/SPEC.+0008.+0004.grb --field[1].scale 1.01 --field[1].type CONTOUR --field[1].palette.colors black white --view.lon -25 --view.lat 25 --scene.light.on  --grid.on',
 'SPECTRAL'     , "Spherical harmonic (T1198)                                       " ,  tharmonic2          => '--field[0].path share/glgrib/testdata/wind+temp/t1198/S105TEMPERATURE.grb  --field[0].geometry.height.on --field[0].geometry.height.scale 186000 --field[0].geometry.height.path share/glgrib/testdata/harmonics/SPEC.+0008.+0004.grb --field[0].scale 0.8 --scene.light.on  --grid.on  --view.lon -25 --view.lat 25',
 'SPECTRAL'     , "Spherical harmonic (T1198)                                       " ,  tharmonic3          => '--field[0].path share/glgrib/testdata/wind+temp/t1198/S105TEMPERATURE.grb --field[1].path share/glgrib/testdata/harmonics/SPEC.+0008.+0004.grb --field[1].scale 1.01 --field[1].palette.colors #00ff0044 #00000100 #00ff0044 --field[1].palette.values -1 0. +1 --view.lon -25 --view.lat 25 --scene.light.on  --grid.on',
 'SPECTRAL'     , "Spherical harmonic (T1198)                                       " ,  tharmonic4          => sub
  {
    my $i = shift;
    return unless ($i <= 40);
    my $f = sprintf ('SPEC.+0020.%+4.4d.grb', $i-20);
    return sprintf ('--field[0].path share/glgrib/testdata/wind+temp/t1198/S105TEMPERATURE.grb  --field[0].geometry.height.on '
                  . '--field[0].geometry.height.scale 140000 --field[0].geometry.height.path share/glgrib/testdata/wind+temp/t1198/spectral/%s '
                  . '--field[0].scale 0.8 --scene.light.on  --grid.on  --view.lon -25 --view.lat 25', $f);
  },
 'HEIGHT'       , "Orography (raster & contour) with height                         " ,  contour_height      => '--field[0].path share/glgrib/testdata/t479/Z.grb  --field[0].scale 1.005 --field[0].type CONTOUR --field[1].geometry.height.on --field[0].palette.colors black --field[1].path share/glgrib/testdata/t479/Z.grb  --field[0].geometry.height.on  --view.lat -16 --view.lon 134',
 'HEIGHT'       , "Orography with height                                            " ,  orography_height    => '--field[0].path ./share/glgrib/testdata/t1798/Z.grb --field[0].palette.name topo --field[0].scale 1.005 --landscape.on --field[0].geometry.height.on',
 'HEIGHT'       , "Height = vector norm value                                       " ,  height_vector       => '--field[0].type VECTOR --field[0].path share/glgrib/testdata/wind+temp/t0224/S105WIND.U.PHYS.grb share/glgrib/testdata/wind+temp/t0224/S105WIND.V.PHYS.grb  --field[0].geometry.height.on --field[0].geometry.height.scale 42600 --field[0].vector.arrow.color red --field[0].palette.name summer',
 'HEIGHT'       , "Height = scalar norm value                                       " ,  height_scalar       => '--field[0].path share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb  --field[0].geometry.height.on --field[0].geometry.height.scale 13640 --view.fov 24',
 'GRID'         , "Grid labels                                                      " ,  grid_labels         => '--grid.on --grid.labels.on --landscape.on', 
 'GRID'         , "Display low & high                                               " ,  hilo                => '--field[0].path share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --field[0].hilo.on --field[0].hilo.font.color.foreground green',
 'GRID'         , "Highs and lows with their values in dam, two colours             " ,  hilovalues          => '--field[0]-{ --path share/glgrib/testdata/z500.grb --type CONTOUR --user_pref.off --units.name dam --contour.levels 500 508 516 524 532 540 548 556 564 572 580 588 --palette.colors gray --hilo-{ --on --type both --format %.0f --hi.color blue --lo.color red --font.bitmap.scale 0.05 --collision.on }- }- --view.fov 14 --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --view.lon 10 --view.lat 50 --render.width 1200 --render.height 800',
 'GRID'         , "Highest wind speeds only, above 60 kt, lat/lon                   " ,  hilomax             => '--field[0]-{ --type VECTOR --path share/glgrib/testdata/wind+temp/glob025/S032WIND.U.PHYS.grb share/glgrib/testdata/wind+temp/glob025/S032WIND.V.PHYS.grb --user_pref.off --units.name kt --palette.name BuPu --palette.min 0 --palette.max 120 --vector-{ --arrow.color gray --density 30 }- --hilo-{ --on --radius 6 --type value --format %.0f --lo.off --hi.min 60 --font.color.foreground black --font.color.background white --font.halo.width 0.2 }- }- --view.projection LATLON --view.fov 10 --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --view.lon 10 --view.lat 50 --render.width 1200 --render.height 800',
 'LAND'         , "Lines from a GeoJSON file: fronts and an area                    " ,  lines_geojson       => '--lines[0]-{ --on --path share/glgrib/testdata/text/fronts.geojson --selector "type = \'cold\'" --color blue --width 4 }- --lines[1]-{ --on --path share/glgrib/testdata/text/fronts.geojson --selector "type = \'warm\'" --color red --width 4 }- --lines[2]-{ --on --path share/glgrib/testdata/text/fronts.geojson --selector "type = \'occluded\'" --color purple --width 4 }- --lines[3]-{ --on --path share/glgrib/testdata/text/fronts.geojson --selector "type = \'area\'" --color black --width 2 }- --landscape.on --landscape.path "" --landscape.color "#f4f4f0" --landscape.scale 0.99 --coast.on --coast.lines.color gray --render.width 1200 --render.height 800 --view.lon 0 --view.lat 47 --view.fov 10',
 'LAND'         , "Borders inside three countries (Natural Earth)                   " ,  borders_regions     => '--lines[0]-{ --on --path share/glgrib/coastlines/naturalearth/ne_10m_admin_1_states_provinces_lines.shp --selector "adm0_a3 in (\'FRA\', \'DEU\', \'GBR\')" --color orange }- --lines[1]-{ --on --path share/glgrib/coastlines/naturalearth/ne_10m_admin_0_boundary_lines_land.shp --color red --width 2 }- --view.lon 5 --view.lat 49 --view.fov 6 --scene.background white --coast.on --coast.lines.color black --render.width 900 --render.height 700',
 'LAND'         , "Disputed borders in dashes, the others in plain lines            " ,  borders_disputed    => '--lines[0]-{ --on --path share/glgrib/coastlines/naturalearth/ne_10m_admin_0_boundary_lines_land.shp --selector "featurecla like \'International%\'" --color black }- --lines[1]-{ --on --path share/glgrib/coastlines/naturalearth/ne_10m_admin_0_boundary_lines_land.shp --selector "featurecla not like \'International%\'" --color red --width 2 --dash.patterns X_ --dash.length 8 }- --view.lon 78 --view.lat 32 --view.fov 6 --scene.background white --coast.on --coast.lines.color black --render.width 900 --render.height 700',
 'LAND'         , "Lines from a text file, cut to a box; stations from a table (CSV)" ,  lines_text          => '--lines[0]-{ --on --path share/glgrib/testdata/text/areas.txt --color red --width 3 --latmin 44 }- --geopoints[0]-{ --on --path share/glgrib/testdata/text/stations.csv --val temperature --points-{ --size.value 4 --scale 1.002 --shape.name circle --palette.name cold_hot }- --text-{ --on --var station }- }- --landscape.on --landscape.path "" --landscape.color "#f4f4f0" --landscape.scale 0.99 --coast.on --coast.lines.color gray --render.width 1200 --render.height 800 --view.lon 3 --view.lat 46.5 --view.fov 2.5',
 'SATELLITE'    , "Ensemble of cyclone tracks from a GeoJSON file, wind speed       " ,  tracks_geojson      => '--geopoints[0]-{ --on --path share/glgrib/testdata/text/tracks.json --val wind --track-{ --on --by track --order step }- --points-{ --scale 1.002 --palette.name cold_hot }- }- --colorbar.on --colorbar.font.color.foreground black --landscape.on --landscape.path "" --landscape.color "#f4f4f0" --landscape.scale 0.99 --coast.on --coast.lines.color gray --render.width 1200 --render.height 800 --view.lon -50 --view.lat 28 --view.fov 8',
 'SATELLITE'    , "Winds from a file of geopoints, barbs                            " ,  geopoints_text      => '--geopoints[0]-{ --on --path share/glgrib/testdata/text/wind.geo --points.scale 1.002 --wind-{ --on --length 45 --vector-{ --barb.on --barb.color navy --arrow.color navy }- }- }- --landscape.on --landscape.path "" --landscape.color "#f4f4f0" --landscape.scale 0.99 --coast.on --coast.lines.color gray --render.width 1200 --render.height 800 --view.lon 5 --view.lat 50 --view.fov 6',
 'PALETTE'      , "Horizontal colour bar with a title and a histogram               " ,  legend_histogram    => '--field[0]-{ --path share/glgrib/testdata/t850.grb --user_pref.off --units.name degC --palette.name cold_hot }- --colorbar-{ --on --direction horizontal --histogram.on --title.on --title.text "Temperature at 850 hPa (degC)" --format %.0f --panel.on --panel.color "#ffffffd0" --font.color.foreground black }- --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --render.width 1200 --render.height 800 --view.lon 10 --view.lat 50 --view.fov 14',
 'PALETTE'      , "Legend: a box and a text for each class                          " ,  legend_boxes        => '--field[0]-{ --path share/glgrib/testdata/t850.grb --user_pref.off --units.name degC --palette.colors purple blue cyan green yellow --palette.values -48 -10 0 10 20 48 }- --colorbar-{ --on --type boxes --title.on --title.text "850 hPa" --labels.list "extremely cold" "very cold" cold temperate hot --panel.on --panel.color "#ffffffd0" --font.color.foreground black }- --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --render.width 1200 --render.height 800 --view.lon 10 --view.lat 50 --view.fov 14',
 'PALETTE'      , "Colour bars of two fields                                        " ,  legend_two          => '--field[0]-{ --path share/glgrib/testdata/t850.grb --user_pref.off --units.name degC --palette.name cold_hot }- --field[1]-{ --path share/glgrib/testdata/z500.grb --type CONTOUR --user_pref.off --units.name dam --palette.name rainbow --contour.widths 3 }- --colorbar-{ --on --title.on --panel.on --panel.color "#ffffffd0" --font.color.foreground black }- --legend[0]-{ --on --title.on --panel.on --panel.color "#ffffffd0" --font.color.foreground black }- --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --render.width 1200 --render.height 800 --view.lon 10 --view.lat 50 --view.fov 14',
 'CONTOUR'      , "Contour shading                                                  " ,  contour5            => "--field[0].path share/glgrib/testdata/t850.grb  --field[0].palette-{ --colors '#0000ff' '#0055ff' '#00aaff' '#00ffff' '#00ffaa' '#00ff55' '#00ff55'  '#55ff00' '#aaff00' '#ffff00' '#ffaa00' '#ff5500' '#ff0000' '#dd0000' --values 253.15 263.15 268.15 270.65 272.15 272.65 273.15 273.65 274.15 275.65 278.15 283.15 293.15 303.15 350 }- --coast.on --coast.lines.color black --view.projection LATLON --view.lat 46.7 --view.lon 15 --view.fov 15 --field[1].path  share/glgrib/testdata/t850.grb --field[1].type contour --field[1].palette.colors '#95a3c0' --colorbar.on  --colorbar.font.color.foreground black --field[1].contour.levels 253.15 263.15 268.15 270.65 272.15 272.65 273.15 273.65 274.15 275.65 278.15 283.15 293.15 303.15  --field[0].palette.linear.on",
 'VECTOR'       , "Wind & vorticity                                                 " ,  wind4               => "--field[0].path share/glgrib/testdata/wind4/vorticity.grib --field[0].palette.colors '#00004cff' '#00007fff' '#0000b2ff' '#0000e5ff' '#0026ffff' '#004cffff' '#0072ffff' '#0099ffff' '#00bfffff' '#00d800ff' '#33f2ffff' '#72ffffff' '#bfffffff' '#ffffffff' '#ffff00ff' '#ffe500ff' '#ffcc00ff' '#ffb200ff' '#ff9900ff' '#ff7f00ff' '#ff6600ff' '#ff4c00ff' '#ff2600ff' '#e50000ff' '#b20000ff' '#7f0000ff' '#4c0000ff' --field[0].palette.values -0.002 -0.001 -0.00075 -0.0005 -0.0003 -0.0002 -0.00015 -0.00013 -0.00011 -9e-05 -7e-05 -5e-05 -3e-05 -1e-05 1e-05 3e-05 5e-05 7e-05 9e-05 0.00011 0.00013 0.00015 0.0002 0.0003 0.0005 0.00075 0.001 0.002 --field[0].palette.linear.on --field[0].palette.scale 100000 --field[1].scale 1.001 --field[1].path 'share/glgrib/testdata/wind4/wind.grib%shortName=\"u\"' 'share/glgrib/testdata/wind4/wind.grib%shortName=\"v\"' --field[1].type vector --field[1].vector.norm.off --field[1].vector.arrow.color black --colorbar.on --coast.on --coast.lines.color black --coast.on --coast.lines.color black --grid.on --grid.color black --view.lat 50 --view.fov 6.35 --view.projection POLAR_NORTH --view.clip.xmin 0.15 --render.width 1500 --grid.resolution 18 --field[1].vector.density 105.8",
 'MPI'          , "Display sphere partitionning (t1198)                             " ,  myproc              => "--field[0].scalar.discrete.on --field[0].scale 1.01 --field[0].path share/glgrib/testdata/discrete/MYPROC.grb --field[0].palette.colors green  --field[0].scalar.discrete.missing_color black --field[0].palette.colors '#00000000'  --field[1].path share/glgrib/testdata/discrete/SURFTEMPERATURE.grb --field[1]-{ --palette.max '313.15' --palette.min '253.15' --palette.name 'cold_hot' }- --view.lat 36 --view.lon -15",
 'MPI'          , "Display sphere partitionning (t1192c2.2)                         " ,  myproc22            => "--field[0].scalar.discrete.on --field[0].scale 1.01 --field[0].path share/glgrib/testdata/discrete_stretched/MYPROC.grb --field[0].palette.colors green  --field[0].scalar.discrete.missing_color black --field[0].palette.colors '#00000000'  --field[1].path share/glgrib/testdata/discrete_stretched/SURFTEMPERATURE.grb  --field[1]-{ --palette.max '313.15' --palette.min '253.15' --palette.name 'cold_hot' }-",
 'SCALAR'       , "SST on lat/lon grid                                              " ,  sst                 => '--field[0].scale 1.001 --field[0].path share/glgrib/testdata/sst.grib --field[0].palette-{ --values 271.15 273.15 275.15 277.15 279.15 281.15 283.15 285.15 287.15 289.15 291.15 293.15 295.15 297.15 299.15 301.15 303.15 305.15 307.15 309.15 --colors "#4a007aff" "#9c00ffff" "#cc78ffff" "#0000ffff" "#0059ffff" "#008cffff" "#0a7d00ff" "#0abf00ff" "#0aff00ff" "#a19c00ff" "#dad300ff" "#ffed00ff" "#a85400ff" "#d66b00ff" "#ff8500ff" "#bf0a00ff" "#ff0d00ff" "#ff857fff" "#ffd6d4ff" --offset -273.15  }-  --colorbar.on  --grid.on  --landscape.on --landscape.path landscape/black.png  --view.lon -150 --view.projection LATLON --render.width 1500  --view.fov 46.5 --grid.color gray',
 'CONTOUR'      , "2m temperature                                                   " ,  contour9            => '--field[0]-{ --path share/glgrib/testdata/2m_temperature.grib --palette.values 241.15 243.15 245.15 247.15 249.15 251.15 253.15 255.15 257.15 259.15 261.15 263.15 265.15 267.15 269.15 271.15 273.15 275.15 277.15 279.15 281.15 283.15 285.15 287.15 289.15 291.15 293.15 295.15 297.15 299.15 301.15 303.15 305.15 307.15 309.15 311.15 313.15 315.15 --palette.colors "#4c4c4cff" "#666666ff" "#7f7f7fff" "#999999ff" "#b2b2b2ff" "#ccccccff" "#590099ff" "#7f00e5ff" "#9933ffff" "#bf66ffff" "#d899ffff" "#0000bfff" "#0000ffff" "#3366ffff" "#66b2ffff" "#99e5ffff" "#008c30ff" "#26bf19ff" "#7fd800ff" "#a5f200ff" "#ccff33ff" "#a5a500ff" "#cccc00ff" "#eaea00ff" "#ffff00ff" "#ffff99ff" "#d87200ff" "#ff7f00ff" "#ff9e00ff" "#ffbc00ff" "#ffd800ff" "#990000ff" "#cc0000ff" "#ff0000ff" "#ff6666ff" "#ff9999ff" "#ffbfbfff" --palette.offset -273.15  --palette.linear.on }-  --colorbar.on  --coast.on --coast.lines.color black  --view.projection LATLON  --render.width 1500  --view.lon 10 --view.lat 52 --view.fov 11.3 --view.clip.xmin 0.15',
 'LAND'         , "Display land surface                                             " ,  land                => '--land.on',
 'LAND'         , "Display land surface (high resolution)                           " ,  land_high           => '--land.on --land.layers[0].path share/glgrib/coastlines/shp/GSHHS_h_L1.shp --land.layers[1].path share/glgrib/coastlines/shp/GSHHS_h_L2.shp --land.layers[2].path share/glgrib/coastlines/shp/GSHHS_h_L3.shp --land.layers[3].path share/glgrib/coastlines/shp/GSHHS_h_L5.shp  --view.lon 7 --view.lat 60 --view.fov 2',
 'LAND'         , "Display land surface, rivers (high resolution)                   " ,  land_rivers         => '--land.on --land.layers[0].path share/glgrib/coastlines/shp/GSHHS_h_L1.shp --land.layers[1].path share/glgrib/coastlines/shp/GSHHS_h_L2.shp --land.layers[2].path share/glgrib/coastlines/shp/GSHHS_h_L3.shp --land.layers[3].path share/glgrib/coastlines/shp/GSHHS_h_L5.shp --view.lon 129.6 --view.lat 62.7 --view.fov 1.2',
 'LAND'         , "Display land surface (Natural Earth 10m)                         " ,  land_naturalearth   => '--land.on --land.layers[0].path share/glgrib/coastlines/naturalearth/ne_10m_land.shp --land.layers[1].off --land.layers[2].off --land.layers[3].off --view.lat -90 --view.fov 12',
 'MPI'          , "MPI view                                                         " ,  mpiview             => '--field[0].path share/glgrib/testdata/discrete/SURFTEMPERATURE.grb  --field[0].mpiview.on  --field[0].mpiview.path share/glgrib/testdata/discrete/MYPROC.grb  --field[0].mpiview.scale 0.2 --view.lon 31 --view.lat 41',
 'MPI'          , "MPI view, plane projection                                       " ,  mpiviewlatlon       => '--field[0].path share/glgrib/testdata/discrete/SURFTEMPERATURE.grb  --field[0].mpiview.on  --field[0].mpiview.path share/glgrib/testdata/discrete/MYPROC.grb  --field[0].mpiview.scale 0.2 --view.projection LATLON --view.lon 0 --view.fov 34 --render.width 1000 --render.height 500',
 'MPI'          , "MPI view, points                                                 " ,  mpiviewpoints       => '--field[0].path share/glgrib/testdata/discrete/SURFTEMPERATURE.grb  --field[0].mpiview.on  --field[0].mpiview.path share/glgrib/testdata/discrete/MYPROC.grb  --field[0].mpiview.scale 0.2 --field[0].scalar.points.on --field[0].scalar.points.size.value 0.3 --view.lon 31 --view.lat 41',
 'MPI'          , "Sphere partitionning with points                                 " ,  myprocpoints        => "--field[0].scalar.discrete.on --field[0].scale 1.01 --field[0].path share/glgrib/testdata/discrete/MYPROC.grb --field[0].scalar.points.on --field[0].scalar.points.size.value 1.5 --field[0].scalar.discrete.missing_color black --field[0].palette.colors '#00000000'  --field[1].path share/glgrib/testdata/discrete/SURFTEMPERATURE.grb --field[1]-{ --palette.max '313.15' --palette.min '253.15' --palette.name 'cold_hot' }- --view.lat 56.2 --view.lon 32.0 --view.fov 0.8",
 'MPI'          , "MPI halo                                                         " ,  mpihalo             =>  sub
 {
   my $nproc = 80;
   my $i = shift;
   my $n = 10;
   my $p = $nproc / $n;
   return unless ($i < $n);
   use feature 'state';
   # Fixed seed : the same tasks at each run
   state @nn = do { srand (1); my @n = (0 .. $nproc-1); my @x = map { rand () } @n; sort { $x[$a] <=> $x[$b] } @n };
   my @ii = @nn[($i*$p .. $i*$p+$p-1)];
   sprintf ('--field[0].scale 1.01 --field[0].scalar.widen.on --field[0].scalar.widen.values %s --field[0].scalar.widen.radius 20 '
          . '--field[0].scalar.discrete.on --field[0].path share/glgrib/testdata/discrete/MYPROC.grb '
          . '--field[0].palette.colors green --field[0].scalar.discrete.missing_color black '
          . '--field[0].palette.colors #00000000 --field[1].path share/glgrib/testdata/discrete/SURFTEMPERATURE.grb '
          . '--field[1]-{ --palette.max 313.15 --palette.min 253.15 --palette.name cold_hot }- '
          . '--view.lat 36 --view.lon -15', join (' ', map { sprintf ('%d.0', $_ + 1) } @ii));
 },
 'MPI'          , "MPI transpositions                                               " ,  mpitrans            => sub
 {
   my $n = 4;
   my $i = shift;
   return unless ($i < 6 * $n);

   my @x = ('', '.NPRGPEW=1', '.NPRGPNS=1', '.NPRGPNS=1', '.NPRGPEW=1', '');
   @x = map { ($_) x $n } @x;

   my $myproc = 'share/glgrib/testdata/discrete/MYPROC' . $x[$i] . '.grb';

   sprintf ('--field[0].scale 1.01 --field[0].scalar.discrete.on --field[0].path %s --field[0].scalar.discrete.missing_color black '
          . '--field[0].palette.colors #00000000 --field[1].path share/glgrib/testdata/discrete/SURFTEMPERATURE.grb '
          . '--field[1]-{ --palette.max 313.15 --palette.min 253.15 --palette.name cold_hot }- --view.lat 36 --view.lon -15', $myproc);

 },
 'MPI'          , "MPI halo                                                         " ,  mpihalo1            => '--field[0].scale 1.01 --field[0].scalar.discrete.on --field[0].path share/glgrib/testdata/discrete/MYPROC.grb --field[0].scalar.discrete.missing_color black --field[0].palette.colors #00000000 --field[1].scalar.widen.on --field[1].scalar.widen.merge.on --field[1].scalar.widen.merge.value -1 --field[1].scalar.widen.values 0 2 3 75 68 29 70 32 28 73 51 30 --field[1].scalar.widen.radius 20 --field[1].scalar.discrete.on --field[1].path share/glgrib/testdata/discrete/MYPROC.grb --field[1].scalar.discrete.missing_color #00aa00ff --field[1].palette.colors #00000000 --field[1].scale 1.001 --field[2].scale 1.0 --field[2].path share/glgrib/testdata/discrete/SURFTEMPERATURE.grb --field[2]-{ --palette.max 313.15 --palette.min 253.15 --palette.name cold_hot }- --view.lat 36 --view.lon -15',
 'MPI'          , "MPI halo                                                         " ,  mpihalo2            => '--field[0].scale 1.01 --field[0].path share/glgrib/testdata/discrete/SURFTEMPERATURE.grb --field[0]-{ --palette.max 313.15 --palette.min 253.15 --palette.name cold_hot }- --field[1].scalar.widen.on --field[1].scalar.widen.merge.on --field[1].scalar.widen.values 0 2 3 75 68 29 70 32 28 73 51 30 --field[1].scalar.widen.radius 20 --field[1].path share/glgrib/testdata/discrete/MYPROC.grb --field[1].palette.colors #00000000 #00ff0055 --field[1].palette.values 0 1 80 --field[1].scale 1.02 --field[2].scalar.discrete.on --field[2].path share/glgrib/testdata/discrete/MYPROC.grb --field[2].scalar.discrete.missing_color black --field[2].palette.colors #00000000 --field[2].scale 1.01 --view.lat 36 --view.lon -15',
 'MPI'          , "MPI halo                                                         " ,  mpihalo3            => '--field[0].scale 1.0 --field[0].path share/glgrib/testdata/t1798c2.2/SFX.HU2M.grb --field[1].scalar.discrete.on --field[1].scale 1.01 --field[1].path share/glgrib/testdata/discrete/MYPROC.grb --field[1].scalar.discrete.missing_color black --field[1].palette.colors #00000000 --field[1].scale 1.001 --field[2].palette.colors #00000000 #ff000055 --field[2].palette.values 0 1 80 --field[2].path share/glgrib/testdata/discrete/MYPROC.grb --field[2].scalar.discrete.missing_color black --field[2].scalar.discrete.on --field[2].scalar.widen.merge.on --field[2].scalar.widen.merge.value -1 --field[2].scalar.widen.on --field[2].scalar.widen.radius 20 --field[2].scalar.widen.values 0 2 3 75 68 29 70 32 28 73 51 30 --field[2].scale 1.002 --view.lat 36 --view.lon -15 --colorbar.on --render.width 1200',
 'STREAM'       , "Lat/lon streamlines                                              " ,  latlonstream        => '--field[0].path share/glgrib/testdata/advection_850.grib%\'shortName="u"\' share/glgrib/testdata/advection_850.grib%\'shortName="v"\' --field[0].type STREAM --field[0].palette.colors darkblue --land.on --land.layers[0].path share/glgrib/coastlines/shp/GSHHS_i_L1.shp --land.layers[1].path share/glgrib/coastlines/shp/GSHHS_i_L2.shp --land.layers[2].path share/glgrib/coastlines/shp/GSHHS_i_L3.shp --land.layers[3].path share/glgrib/coastlines/shp/GSHHS_i_L5.shp --land.layers[0].color grey --grid.on --grid.resolution 18  --grid.color black  --landscape.on --landscape.path landscape/white.bmp --landscape.scale 0.99 --view.lon -9.5 --view.lat 46 --view.fov 4.9 --view.projection LATLON  --render.width 1200',
 'VECTOR'       , "Wind on global lat/lon grid                                      " ,  windlatlon          => '--field[0].path share/glgrib/testdata/data_uv.grib%shortName=\'"u"\' share/glgrib/testdata/data_uv.grib%shortName=\'"v"\' --field[0].type vector --field[0].vector.arrow.off  --field[0].palette.values 0 10 15 20 25 30 40 50 60 80 100  --colorbar.on  --field[0].palette.linear.on --field[0].palette-{ --min 0 --max 100 }- --field[0].palette.colors \'#ffffffff\' \'#ffff66ff\'  \'#daff00ff\' \'#94ff00ff\' \'#6ca631ff\' \'#00734bff\' \'#005447ff\' \'#004247ff\' \'#003370ff\' \'#0033a3ff\'  --coast.on --coast.lines.color black  --grid.on --grid.color black --grid.resolution 18 --view.fov 36.5 --view.projection LATLON --render.width 1650 --render.height 750 --field[0].vector.density 182.5',
 'CONTOUR'      , "Z500, T850                                                       " ,  z500t850            => '--coast.lines.color black --coast.on --colorbar.font.color.foreground black --colorbar.on --field[0].palette.colors \'#ffffffff\' \'#0000ffff\' \'#0071ffff\' \'#00e3ffff\' \'#00ffaaff\' \'#00ff39ff\' \'#39ff00ff\' \'#aaff00ff\' \'#ffe300ff\' \'#ff7100ff\' \'#ff0000ff\' \'#ffffffff\' --field[0].palette.offset -273.15 --field[0].palette.values 262.15 263.15 265.15 267.15 269.15 271.15 273.15 275.15 277.15 279.15 281.15 283.15 284.15 --field[0].path share/glgrib/testdata/t850.grb --field[1].contour.levels  47000 47500 48000 48500 49000 49500 50000 50500 51000 51500 52000 52500 53000 53500 54000 54500 55000 55500 56000 56500 57000 57500 --field[1].contour.widths 0 0 0 0 0 0 0 0 0 0 0 0 1 0 0 0 1 0 0 0 0 0 0  --field[1].hilo.font.color.foreground black --field[1].hilo.font.bitmap.scale 0.0125  --field[1].hilo.on  --field[1].palette.colors black  --field[1].path share/glgrib/testdata/z500.grb --field[1].type CONTOUR  --grid.color black --grid.labels.font.color.background white --grid.labels.font.color.foreground  black  --grid.labels.font.bitmap.scale 0.0125 --grid.labels.on  --grid.on --grid.resolution 18 --view.fov 10.5 --view.lat 49 --view.lon 2 --view.projection POLAR_NORTH --render.width 1200',
 'CONTOUR'      , "Contours of geopotential in dam above temperature in Celsius     " ,  contour_units       => '--field[0]-{ --path share/glgrib/testdata/t850.grb --type ISOFILL --user_pref.off --units.name auto --isofill.levels -20 -15 -10 -5 0 5 10 15 20 --palette.name cold_hot --palette.min -25 --palette.max 25 }- --field[1]-{ --path share/glgrib/testdata/z500.grb --type CONTOUR --user_pref.off --scale 1.003 --units.name dam --contour.levels 500 508 516 524 532 540 548 556 564 572 580 588 --palette.colors black --contour.labels.on --contour.labels.format %.0f --contour.labels.font.color.background white --contour.labels.collision.on --contour.labels.font.color.foreground black }- --scene.select.field_rank 0 --view.fov 8 --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --colorbar.on --colorbar.format %g --colorbar.font.color.foreground black --view.lon 10 --view.lat 50 --render.width 1200 --render.height 800',
 'CONTOUR'      , "Contours every 8 dam from 552, one thick line in 4, white background" ,  contour_interval    => '--field[0]-{ --path share/glgrib/testdata/z500.grb --type CONTOUR --user_pref.off --units.name dam --palette.colors black --contour-{ --interval 8 --reference 552 --highlight.on --labels-{ --on --format %.0f --font.color.foreground black --font.color.background white }- }- }- --scene.background white --coast.on --coast.lines.color #808080 --grid.on --grid.color #c0c0c0 --view.projection LATLON --view.lon 0 --view.lat 40 --view.fov 12 --render.width 1000 --render.height 500',
 'CONTOUR'      , "Joachim storm                                                    " ,  joachim             => '--field[0].scale 1.0005 --field[0].path \'share/glgrib/testdata/joachim_surf.grib%stepRange="18-24",shortName="10fg6"\' --field[0].palette.values 0 20 20.6 21.2 21.8 22.4 23 23.6 24.2 24.8 25.4 26 27.5 29 30.5 32 33.5 35 36.5 38 --field[0].palette.colors \'#00000000\' \'#88a8d6ff\' \'#819cd2ff\' \'#7a8fceff\' \'#7382caff\' \'#6c74c6ff\' \'#6666c2ff\' \'#6760bdff\' \'#6959b8ff\' \'#6b53b4ff\' \'#6e4fadff\' \'#9045b8ff\' \'#bf3bc2ff\' \'#cc319dff\' \'#d62869ff\' \'#e11e28ff\' \'#eb4e14ff\' \'#f5960aff\' \'#ffea01ff\' --field[0].palette.linear.on --colorbar.on --field[1].path \'share/glgrib/testdata/joachim_surf.grib%stepRange=24,shortName="10u"\' \'share/glgrib/testdata/joachim_surf.grib%stepRange=24,shortName="10v"\' --field[1].scale 1.001 --field[1].type vector --field[1].vector.norm.off --field[1].vector.arrow.color black --field[1].vector.density 42.6 --field[2].path \'share/glgrib/testdata/joachim_surf.grib%stepRange=24,shortName="msl"\' --field[2].scale 1.001 --field[2].type contour --field[2].palette.colors black --field[2].contour.levels 97000 97500 98000 98500 99000 99500 100000 100500 101000 101500 102000 --field[2].contour.widths 3 3 3 3 1 1 1 1 1 1 3 --render.width 1200 --grid.on --grid.color black --grid.resolution 18 --coast.on --coast.lines.color black --coast.lines.path share/glgrib/coastlines/gshhg/GSHHS_bin/gshhs_i.b --border.on --border.lines.path share/glgrib/coastlines/gshhg/WDBII_bin/wdb_borders_i.b --view.clip.xmin 0.15 --view.projection POLAR_NORTH --land.on --land.layers[0].color \'#7c879cff\' --land.layers[0].path share/glgrib/coastlines/shp/GSHHS_i_L1.shp --land.layers[1].path share/glgrib/coastlines/shp/GSHHS_i_L2.shp --land.layers[2].path share/glgrib/coastlines/shp/GSHHS_i_L3.shp --land.layers[3].path share/glgrib/coastlines/shp/GSHHS_i_L5.shp --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.999 --view.lon 4 --view.lat 51 --view.fov 6.39',
 'ISOFILL'      , "Isofill test                                                     " ,  isofill             => '--field[0].path share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb --field[0].type ISOFILL --field[0]-{ --palette.min 294 --palette.max 296 --user_pref.off --isofill.min 294 --isofill.max 296 --palette.name cold_hot }- --view.lat 2.32 --view.lon 14.12 --view.fov 0.5 --render.width 1200',
 'ISOFILL'      , "Isofill test wireframe                                           " ,  isofillwire         => '--field[0].path share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb --field[0].type ISOFILL --field[0]-{ --scalar.wireframe.on --palette.min 294 --palette.max 296 --user_pref.off --isofill.min 294 --isofill.max 296 --palette.name cold_hot }- --view.lat 2.32 --view.lon 14.12 --view.fov 0.5 --render.width 1200',
 'ISOFILL'      , "Isofill temperature                                              " ,  isofilltemp         => '--field[0].path share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb --field[0].type ISOFILL --field[0]-{ --palette.name cold_hot }-  --colorbar.on  --render.width 1200 --coast.on --coast.lines.color black',
 'ISOFILL'      , "Isofill Lambert                                                  " ,  isofilllambert      => '--landscape.on --field[0].type ISOFILL --field[0].user_pref.off --field[0].path share/glgrib/testdata/aro_guyane/SURFTEMPERATURE.grb --field[0].palette.name cold_hot --field[0].scale 1.01 --view.lat 5 --view.lon -52 --view.fov 2 --coast.on --grid.on --colorbar.on  --render.width 1200 --coast.lines.scale 1.02 --coast.lines.color black',
 'ISOFILL'      , "Isofill latlon                                                   " ,  isofilllatlon       => '--landscape.on --field[0].type ISOFILL --field[0].path share/glgrib/testdata/eurat01/lfpw_0_0_0_pl_1000_t.grib2 --field[0].scale 1.01 --view.lat 46.7 --view.lon 2 --view.fov 10 --coast.on --grid.on --colorbar.on  --render.width 1200 --coast.lines.scale 1.02 --coast.lines.color black',
 'ISOFILL'      , "Isofill, level equal to data values (cloud cover, level 100)     " ,  isofill_level       => '--landscape.on --field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].type ISOFILL --field[0].scale 1.01 --field[0].palette.name cold_hot --field[0].palette.min 0 --field[0].palette.max 100 --field[0].isofill.levels 10 30 50 70 90 100 --view.lat 50 --view.lon 0 --view.fov 25 --colorbar.on --render.width 1200',
 'ISOFILL'      , "Isofill, missing values                                          " ,  isofill_missing     => '--field[0].path share/glgrib/testdata/t49/SFX.CLAY.grb --field[0].type ISOFILL --coast.on --grid.on --field[0].user_pref.off --view.lat 20 --view.lon 10 --colorbar.on --render.width 1200',
 'ISOFILL'      , "Isofill, negative levels, levels not sorted                      " ,  isofill_negative    => '--field[0].diff.on --field[0].type ISOFILL --field[0].path share/glgrib/testdata/glob01/lfpw_0_3_1_sfc_0_prmsl+0000.grib2 share/glgrib/testdata/glob01/lfpw_0_3_1_sfc_0_prmsl+0102.grib2 --field[0].user_pref.off --field[0].palette.name cold_hot --field[0].palette.min -2500 --field[0].palette.max 2500 --field[0].isofill.levels 0 -1500 1500 -1000 -500 500 1000 --view.lat 45 --view.lon -10 --view.fov 25 --coast.on --coast.lines.color black --colorbar.on --render.width 1200',
 'ISOFILL'      , "Isofill with light                                               " ,  isofill_light       => '--field[0].path share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb --field[0].type ISOFILL --field[0]-{ --palette.name cold_hot }- --colorbar.on --render.width 1200 --coast.on --coast.lines.color black --scene.light.on --scene.light.lon 20 --scene.light.lat 20',
 'ISOFILL'      , "Isofill, classes filled with hatches, colours of the palette      " ,  isofill_hatch       => '--field[0].path share/glgrib/testdata/t850.grb --field[0].type ISOFILL --field[0].palette.name rainbow --field[0].isofill.levels 250 255 260 265 270 275 280 285 290 --field[0].isofill.pattern.on --field[0].user_pref.off --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --colorbar.on --view.lon 10 --view.lat 47 --view.fov 15 --render.width 1200 --render.height 800',
 'ISOFILL'      , "Isofill, every pattern, in black                                 " ,  isofill_patterns    => '--field[0].path share/glgrib/testdata/t850.grb --field[0].type ISOFILL --field[0].palette.colors black --field[0].isofill.levels 250 255 260 265 270 275 280 285 290 --field[0].isofill.pattern-{ --on --names none solid horizontal vertical grid diagonal_up diagonal_down cross dots dots --spacing 8 8 8 8 8 8 8 8 12 6 --width 1 1 1 2 1 1.5 1 }- --field[0].user_pref.off --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --colorbar.on --view.lon 10 --view.lat 47 --view.fov 15 --render.width 1200 --render.height 800',
 'ISOFILL'      , "Hatches and dots above a coloured field, Mollweide               " ,  isofill_overlay     => '--field[0].path share/glgrib/testdata/t850.grb --field[0].palette.name cold_hot --field[1].path share/glgrib/testdata/t850.grb --field[1].type ISOFILL --field[1].user_pref.off --field[1].scale 1.002 --field[1].palette.colors black --field[1].isofill.levels 265 290 --field[1].isofill.pattern-{ --on --names diagonal_up none dots --spacing 10 10 8 }- --colorbar.on --scene.select.field_rank 1 --coast.on --coast.lines.color black --view.projection MOLLWEIDE --view.lat 0 --view.lon 0 --view.fov 45 --render.width 1200 --render.height 600',
 'ISOFILL'      , "Isofill, a shape for each class, drawn at grid points            " ,  isofill_shapes      => '--field[0].path share/glgrib/testdata/t850.grb --field[0].type ISOFILL --field[0].user_pref.off --field[0].palette.name rainbow --field[0].isofill.levels 250 255 260 265 270 275 280 285 290 --field[0].isofill.symbol-{ --on --names square circle triangle diamond star circle_open triangle_open circle_cross plus cross }- --view.lon 10 --view.lat 47 --view.fov 15 --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --colorbar.on --render.width 1200 --render.height 800',
 'ISOFILL'      , "Weather symbols by class above a coloured field, lat/lon         " ,  isofill_weather     => '--field[0].path share/glgrib/testdata/t850.grb --field[0].palette.name cold_hot --field[1].path share/glgrib/testdata/t850.grb --field[1].type ISOFILL --field[1].user_pref.off --field[1].scale 1.002 --field[1].isofill.levels 265 270 275 --field[1].isofill.symbol-{ --on --names ww_75 ww_71 none ww_61 --colors navy blue black darkgreen --size 0.04 }- --scene.select.field_rank 1 --view.projection LATLON --view.lon 10 --view.lat 48 --view.fov 8 --coast.on --coast.lines.color black --colorbar.on --colorbar.font.color.foreground black --render.width 1200 --render.height 800',
 'ISOFILL'      , "Isofill, symbols and hatches, Mollweide, one point in 40         " ,  isofill_symbolhatch => '--field[0].path share/glgrib/testdata/t850.grb --field[0].type ISOFILL --field[0].user_pref.off --field[0].palette.colors gray --field[0].isofill.levels 265 290 --field[0].isofill.pattern-{ --on --names diagonal_up none none }- --field[0].isofill.symbol-{ --on --names ww_75 none circle --colors blue black red --step 40 }- --view.projection MOLLWEIDE --view.lat 0 --view.lon 0 --view.fov 45 --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --colorbar.on --render.width 1200 --render.height 800',
 'ISOFILL'      , "Isofill every 4 degrees C from 0 to 20, nothing outside          " ,  isofill_outside     => '--field[0]-{ --path share/glgrib/testdata/t850.grb --type ISOFILL --user_pref.off --units.name degC --palette.name cold_hot --isofill-{ --interval 4 --min 0 --max 20 --outside.off }- }- --scene.background #e8f0ff --coast.on --coast.lines.color black --view.lon 0 --view.lat 40 --view.fov 12 --render.width 1000 --render.height 500',
 'SCALAR'       , "Old ARPEGE                                                       " ,  oldarpege           => '--field[0].path share/glgrib/testdata/arpege.123.fa%SURFTEMPERATURE --scene.date.on --scene.date.font.bitmap.scale 0.03',
 'STRING'       , "Contour with labels (dummy field)                                " ,  contourlabels       => '--landscape.on --field[0].path share/glgrib/testdata/contour/latlon18x13.grb --field[0].scale 1.03 --field[0].type CONTOUR --view.lat 45.65 --view.lon 6.39 --field[0].contour.labels.on --grid.on --view.fov 10  --grid.color white --field[0].palette.colors red  --field[0].contour.labels-{ --font.color.foreground white --font.color.background black }- --coast.on --coast.lines.color pink',
 'POINTS'       , "Polynesie                                                        " ,  polynesie           => '--field[0].path share/glgrib/testdata/polynesie/SURFTEMPERATURE.grb --view.lat -17.63 --view.lon -149.5 --view.fov 0.2 --coast.lines.color green --coast.on  --field[0].scalar.points.on --colorbar.on  --render.width 1200  --colorbar.font.color.background black',
 'VECTOR'       , "Wind Australia                                                   " ,  windaustralia       => '--field[0].path share/glgrib/testdata/uv200.grib%paramId=131 share/glgrib/testdata/uv200.grib%paramId=132 --field[0].type VECTOR --coast.on  --view.lat -25 --view.lon 140 --view.fov 8 --field[0].vector.norm.off --land.on  --field[0].vector.arrow.color blue --landscape.on --landscape.color white --landscape.scale 0.999 --coast.on --coast.lines.color black --coast.lines.path "share/glgrib/coastlines/gshhg/GSHHS_bin/gshhs_i.b"  --field[0].vector.density 100 --field[0].vector.scale 10  --render.width 1200 --field[0].scale 1.001',
 'VECTOR'       , "Wind Australia                                                   " ,  windaustralia2      => '--field[0].path share/glgrib/testdata/uv200.grib%paramId=131 share/glgrib/testdata/uv200.grib%paramId=132 --field[0].type VECTOR --coast.on  --view.lat -25 --view.lon 140 --view.fov 7.53 --field[0].vector.norm.off --land.on  --field[0].vector.arrow.color darkgreen --landscape.on --landscape.color white --landscape.scale 0.999 --coast.on --coast.lines.color black --coast.lines.path "share/glgrib/coastlines/gshhg/GSHHS_bin/gshhs_i.b"  --field[0].vector.scale 5  --render.width 1200 --field[0].scale 1.001 --view.projection LATLON  --field[0].vector.density 37.6',
 'CONTOUR'      , "Precipitations Europe                                            " ,  precipeurope        => '--field[0].path share/glgrib/testdata/total_precipitation.grib  --coast.on --coast.lines.color black --landscape.color white --landscape.scale 0.999 --landscape.on --field[0].palette.colors "#00000000" "#00ffff" "#0080ff" "#0000ff" "#da00ff" "#ff00ff" "#ff8000" "#ff0000" --field[0].palette.values 0. 0.0005 0.002 0.004 0.010 0.025 0.050 0.100 0.250  --colorbar.on   --field[0].palette.linear.on --field[0].type ISOFILL --field[0].scale 1.0  --render.width 1200  --field[0].isofill.levels 0. 0.0005 0.002 0.004 0.010 0.025 0.050 0.100 0.250 --field[1].type CONTOUR --field[1].path share/glgrib/testdata/total_precipitation.grib --field[1].scale 1.001 --field[1].contour.levels 0. 0.0005 0.002 0.004 0.010 0.025 0.050 0.100 0.250 --field[1].palette.colors black  --colorbar.font.color.foreground white  --view.lon 2 --view.lat 46.2 --view.fov 10.3 --view.projection POLAR_NORTH --grid.on --grid.color black --grid.labels.on  --grid.labels.font.color.foreground black  --grid.labels.font.bitmap.scale 0.01875 --grid.resolution 18 --field[0].palette.scale 1000 --colorbar.font.color.background black --view.clip.xmin 0.15',
 'CONTOUR'      , "Precipitations Europe (precise, with fixed palette)              ",   precipfixed         => '--field[0].path share/glgrib/testdata/total_precipitation.grib --field[0].palette.colors "#00000000" "#bbffff" "#00ffff" "#0080ff" "#0000ff" "#da00ff" "#ff00ff" "#ff8000" "#ff0000" --field[0].palette.values 0. 0.0001 0.0005 0.002 0.004 0.010 0.025 0.050 0.100 0.250 --field[0].palette.linear.on --field[0].type ISOFILL --field[0].scale 1.0 --field[0].palette.fixed.on --field[0].isofill.levels 0. 0.0001 0.0005 0.002 0.004 0.010 0.025 0.050 0.100 0.250 --coast.on --coast.lines.color black --landscape.color white --landscape.scale 0.999 --landscape.on --render.width 1200 --grid.labels.on --grid.labels.font.color.foreground black --grid.labels.font.bitmap.scale 0.01875 --grid.resolution 18 --field[0].palette.scale 1000 --view.lon 2 --view.lat 46.2 --view.fov 10.3 --view.projection POLAR_NORTH --grid.on --grid.color black --colorbar.on --colorbar.font.color.background black --view.clip.xmin 0.15 --colorbar.font.color.foreground white --field[1].type CONTOUR --field[1].path share/glgrib/testdata/total_precipitation.grib --field[1].scale 1.001 --field[1].contour.levels 0. 0.0001 0.0005 0.002 0.004 0.010 0.025 0.050 0.100 0.250 --field[1].palette.colors black',
 'CONTOUR'      , "Z500                                                             " ,  z500europe          => '--field[0]-{ --contour.labels.format "%5.0f" --contour.widths 1 2 1 1 2 1 1 2 1 1 2 --path share/glgrib/testdata/z500.grb --type CONTOUR --palette.colors black --contour.labels.on --contour.labels.font.color.foreground black --contour.labels.font.color.background white --contour.levels 51000 51600 52200 52800 53400 54000 54600 55200 55800 56400 57000  }-  --landscape.on --landscape.scale 0.999 --landscape.color white --coast.on --coast.lines.color black  --view.lat 46.2 --view.lon 2 --view.fov 10.3 --grid.on --grid.color black --grid.resolution 18 --view.projection POLAR_NORTH',
 'CONTOUR'      , "Temperature, contour, colors                                     " ,  tempcontour         => '--field[0].scale 1.001 --field[0].path share/glgrib/testdata/t850.grib --field[0].palette.colors "#0000ff" "#003cff" "#0078ff" "#00b4ff" "#00f0ff" "#00ffd2" "#00ff96" "#00ff5a" "#00ff1e" "#1eff00" "#5aff00" "#96ff00" "#d2ff00" "#fff000" "#ffb400" "#ff7800" --field[0].palette.values  259.15 261.15 263.15 265.15 267.15 269.15 271.15 273.15 275.15 277.15 279.15 281.15 283.15 285.15 287.15 289.15  291.15 --colorbar.on --render.width 1200  --field[0].type CONTOUR  --field[0].contour.levels 259.15 261.15 263.15 265.15 267.15 269.15 271.15 273.15 275.15 277.15 279.15 281.15 283.15 285.15 287.15 289.15  --landscape.on --landscape.color black --landscape.scale 0.999 --land.on  --view.lon 2 --view.lat 46.2 --view.fov 4 --field[0].contour.widths 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 3 --land.layers[0].path share/glgrib/coastlines/shp/GSHHS_h_L1.shp  --land.layers[0].color "#404040"  --view.clip.xmin 0.15 --grid.color grey --grid.resolution 18 --grid.on',
 'VECTOR'       , "Wind Australia                                                   " ,  windaustralia4      => '--field[0].path share/glgrib/testdata/uv200.grib%paramId=131 share/glgrib/testdata/uv200.grib%paramId=132 --field[0].type VECTOR --coast.on --view.lat -25 --view.lon 140 --view.fov 8 --field[0].vector.norm.off --land.on --landscape.on --landscape.color white --landscape.scale 0.999 --coast.on --coast.lines.color black --coast.lines.path share/glgrib/coastlines/gshhg/GSHHS_bin/gshhs_i.b --field[0].vector.density 20 --field\[0\].vector.scale 0.5 --render.width 1200 --field\[0\].scale 1.001 --field[0].vector.arrow.off --field[0].vector.barb.on  --field[0].vector.barb.color brown  --field[0].vector.barb.circle.level 15',
 'VECTOR'       , "Wind + geopotential                                              " ,  windgeop            => '--field[0].palette.colors black --field[0].contour.widths 1 2 1 1 2 1 1 2 1 1 2 --field[0].contour.levels 89000 89500 90000 90500 91000 91500 92000 92500 93000 93500 94000 94500 95000 95500 96000 96500 97000 97500 98000 98500 99000 99500  --field[0].path share/glgrib/testdata/ghtuv.grib%\'shortName="z"\' --field[0].type CONTOUR --land.on  --landscape.on --landscape.color white --landscape.scale 0.999  --field[1]-{ --type vector --path share/glgrib/testdata/ghtuv.grib%\'shortName="u"\' share/glgrib/testdata/ghtuv.grib%\'shortName="v"\' --vector-{ --norm.off --arrow.off --barb.on --barb.color blue --density 41.2 --scale 0.4 }- --scale 1.001 }-  --render.width 1200 --view.lat 46.2 --view.lon -10  --view.fov 10.3 --view.projection POLAR_NORTH  --grid.on  --grid.color black --grid.resolution 18',
 'VECTOR'       , "Wind speed in knots, colours and barbs, lat/lon                 " ,  windunits           => '--field[0]-{ --type VECTOR --path share/glgrib/testdata/wind+temp/glob025/S032WIND.U.PHYS.grb share/glgrib/testdata/wind+temp/glob025/S032WIND.V.PHYS.grb --user_pref.off --units.name kt --palette.name BuPu --palette.min 0 --palette.max 120 --vector-{ --arrow.off --barb.on --barb.color black --barb.step 10 --barb.pennant.step 50 --barb.circle.level 2.5 --density 25 --scale 0.8 }- }- --view.projection LATLON --view.fov 6 --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --colorbar.on --colorbar.format %g --colorbar.font.color.foreground black --view.lon 10 --view.lat 50 --render.width 1200 --render.height 800',
 'VECTOR'       , "Wind barbs, shafts dashed up to the barbs, circles at the origin " ,  windbarbdash        => '--field[0].type VECTOR --field[0].path share/glgrib/testdata/wind+temp/glob025/S032WIND.U.PHYS.grb share/glgrib/testdata/wind+temp/glob025/S032WIND.V.PHYS.grb --field[0].vector.norm.off --view.lon 10 --view.lat 50 --view.fov 5 --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --render.width 1200 --render.height 800 --field[0].vector-{ --arrow.off --barb.on --barb.color darkgreen --barb.dash off_time --origin.marker circle --density 25 --scale 0.8 }-',
 'VECTOR'       , "Wind barbs coloured by the temperature, dots at the origin       " ,  windcolorfield      => '--field[0].type VECTOR --field[0].path share/glgrib/testdata/wind+temp/glob025/S032WIND.U.PHYS.grb share/glgrib/testdata/wind+temp/glob025/S032WIND.V.PHYS.grb --field[0].vector.norm.off --view.lon 10 --view.lat 50 --view.fov 5 --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --render.width 1200 --render.height 800 --view.projection LATLON --colorbar.on --colorbar.font.color.foreground black --field[0].vector-{ --arrow.off --barb.on --origin.marker dot --density 25 --scale 0.8 --color.path share/glgrib/testdata/wind+temp/glob025/S032TEMPERATURE.grb --color.palette.name rainbow }-',
 'VECTOR'       , "Thick wind barbs, filled pennants                                " ,  windbarbthick       => '--field[0].type VECTOR --field[0].path share/glgrib/testdata/wind+temp/glob025/S032WIND.U.PHYS.grb share/glgrib/testdata/wind+temp/glob025/S032WIND.V.PHYS.grb --field[0].vector.norm.off --view.lon 10 --view.lat 50 --view.fov 5 --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --render.width 1200 --render.height 800 --field[0].vector-{ --arrow.off --barb.on --barb.color navy --barb.width 2.5 --barb.pennant.fill.on --barb.pennant.step 10 --barb.step 2 --density 20 }-',
 'VECTOR'       , "Thick wind arrows centred on the grid points, circles when calm  " ,  windarrowthick      => '--field[0].type VECTOR --field[0].path share/glgrib/testdata/wind+temp/glob025/S032WIND.U.PHYS.grb share/glgrib/testdata/wind+temp/glob025/S032WIND.V.PHYS.grb --field[0].vector.norm.off --view.lon 10 --view.lat 50 --view.fov 5 --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --render.width 1200 --render.height 800 --arrowkey.on --arrowkey.units m/s --field[0].vector-{ --arrow.color darkred --arrow.width 3 --arrow.position center --arrow.ref 30 --arrow.calm.on --arrow.calm.level 2 --density 25 }-',
 'VECTOR'       , "netCDF file : wind barbs, 300 hPa                                " ,  netcdfwind          => '--field[0]-{ --type VECTOR --path share/glgrib/testdata/netcdf/europe.nc%u,level=300 share/glgrib/testdata/netcdf/europe.nc%v,level=300 --units.name kt --user_pref.off --palette.name BuPu --palette.min 0 --palette.max 120 --vector-{ --arrow.off --barb.on --barb.color black --density 25 }- }- --colorbar.on --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --view.lon 5 --view.lat 50 --view.fov 9 --render.width 1200',
 'SCALAR'       , "Simple shading                                                   " ,  shading             => '--field[0].path share/glgrib/testdata/t850.grb  --field[0].palette.values 245.15 297.15 --field[0].palette.generate.on --field[0].palette.generate.levels 53 --field[0].palette.colors blue red  --colorbar.on --render.width 1200  --field[0].palette.rainbow.on --field[0].palette.rainbow.direct.off --field[0].palette.offset -273.15 --coast.on  --coast.lines.color black  --grid.on --grid.color black  --grid.labels.on --grid.labels.font.color.foreground black --grid.labels.font.color.background white  --grid.labels.font.bitmap.scale 0.025 --render.width 1200 --view.lat 34 --view.lon 20',
 'LAND'         , "Coastlines                                                       " ,  coastlines          => '--landscape.on --landscape.scale 0.999  --land.on  --landscape.color white --rivers.on --rivers.lines.color blue --border.on --border.lines.color red --coast.on --coast.lines.color black  --coast.lines.path "share/glgrib/coastlines/gshhg/GSHHS_bin/gshhs_i.b" --land.layers[0].path share/glgrib/coastlines/shp/GSHHS_i_L1.shp --land.layers[1].path share/glgrib/coastlines/shp/GSHHS_i_L2.shp  --view.fov 5  --view.lat 44.5394 --view.lon    27.5924  --render.width 1200',
 'LAND'         , "Coastlines restricted to a lat/lon domain (France, with lakes)   " ,  coast_domain        => '--landscape.on --landscape.scale 0.999 --landscape.color white --grid.on --grid.color grey --coast.on --coast.lakes.on --coast.lines.color black --coast.lines.lonmin -5 --coast.lines.lonmax 10 --coast.lines.latmin 41 --coast.lines.latmax 52 --view.lon 2.5 --view.lat 46.5 --view.fov 3.5',
 'LAND'         , "Coastlines of a shapefile in a lat/lon domain across 180 degrees " ,  coast_domain180     => '--landscape.on --landscape.scale 0.999 --landscape.color white --grid.on --grid.color grey --coast.on --coast.lines.color black --coast.lines.format shapeline --coast.lines.path share/glgrib/coastlines/shp/GSHHS_h_L1.shp --coast.lines.lonmin 165 --coast.lines.lonmax 185 --coast.lines.latmin -48 --coast.lines.latmax -33 --view.lon 178 --view.lat -40 --view.fov 9',
 'LAND'         , "Coastlines and borders fitted to a Lambert field (AROME 2.5 km)  " ,  coast_fit           => '--field[0].path share/glgrib/testdata/aro2.5/SURFTEMPERATURE.grb --field[0].palette.name cold_hot --field[0].scale 1.001 --landscape.on --landscape.scale 0.999 --landscape.color white --coast.on --coast.lines.color black --coast.lines.path share/glgrib/coastlines/gshhg/GSHHS_bin/gshhs_h.b --coast.lines.fit.on --border.on --border.lines.color red --border.lines.fit.on --view.lon 2 --view.lat 46.7 --view.fov 6.5 --render.width 1200',
 'LAND'         , "Coasts, borders, rivers fitted to a lat/lon field, no margin     " ,  coast_fit_latlon    => '--field[0].path share/glgrib/testdata/eurat01/lfpw_0_0_0_pl_1000_t.grib2 --field[0].palette.name cold_hot --field[0].scale 1.001 --landscape.on --landscape.scale 0.999 --landscape.color white --coast.on --coast.lines.color black --coast.lines.fit.on --coast.lines.fit.margin 0 --border.on --border.lines.color red --border.lines.fit.on --border.lines.fit.margin 0 --rivers.on --rivers.lines.color blue --rivers.lines.fit.on --rivers.lines.fit.margin 0 --view.lon 5 --view.lat 47 --view.fov 14 --render.width 1200',
 'LAND'         , "Coasts, borders, rivers, resolution auto : globe (l)            " ,  coast_auto_globe    => '--landscape.on --landscape.scale 0.999 --landscape.color white --coast.on --coast.lines.color black --coast.lines.resolution auto --border.on --border.lines.color red --border.lines.resolution auto --rivers.on --rivers.lines.color blue --rivers.lines.resolution auto --view.lon 10 --view.lat 45 --view.fov 20 --render.width 1200',
 'LAND'         , "Coasts, borders, rivers, resolution auto : lat/lon, regional (i)" ,  coast_auto_latlon   => '--landscape.on --landscape.scale 0.999 --landscape.color white --coast.on --coast.lines.color black --coast.lines.resolution auto --border.on --border.lines.color red --border.lines.resolution auto --rivers.on --rivers.lines.color blue --rivers.lines.resolution auto --view.projection LATLON --view.lon 12 --view.lat 43 --view.fov 2.5 --render.width 1200',
 'LAND'         , "Coasts, borders, rivers, resolution auto : local (f, view box)  " ,  coast_auto_local    => '--landscape.on --landscape.scale 0.999 --landscape.color white --coast.on --coast.lines.color black --coast.lines.resolution auto --border.on --border.lines.color red --border.lines.resolution auto --rivers.on --rivers.lines.color blue --rivers.lines.resolution auto --coast.lakes.on --view.lon -2.85 --view.lat 47.58 --view.fov 0.15 --render.width 1200',
 'LAND'         , "Departements, resolution auto : simplified copy (i)             " ,  departements_auto   => '--landscape.on --landscape.scale 0.999 --landscape.color white --departements.on --departements.lines.color blue --departements.lines.resolution auto --coast.on --coast.lines.color black --coast.lines.resolution auto --view.lon -1.5 --view.lat 47.8 --view.fov 3 --render.width 1200',
 'SCALAR'       , "Rain, southern America                                           " ,  southamerica        => '--field[0].path  share/glgrib/testdata/total_precipitation.grib --field[0].palette-{ --values 0. 0.0005 0.001 0.002 0.005 0.010 0.020 0.050 0.100 0.200 0.250 --colors white "#ffffd9" "#edf8b1" "#c7e9b4" "#7fcdbb" "#41b6c4" "#1d91c0" "#225ea8" "#253494" "#081d58" }-  --coast.on --coast.lines.color black   --field[0].palette.linear.on  --colorbar.on  --render.width 1200 --colorbar.font.color.foreground black  --view.projection LATLON   --view.fov 15  --view.lat  -20.1373  --view.lon  -60.4499  --grid.on --grid.color black',
 'GRID'         , "Grid ticks & labels                                              " ,  tickslabels         => '--landscape-{ --on --scale 0.999 }- --grid-{ --on --resolution 18 }-  --ticks-{ --labels.on --labels.font.bitmap.scale 0.02 --labels.format "%.0f" --lines.on --lines.color blue --lines.width 0.03 --lines.kind 1 }- --view.fov 7  --view.lat 50  --view.lon  0',
 'STREAM'       , "Stream motion                                                    " ,  streammotion        => '--field[0].stream.motion.on --field[0].path share/glgrib/testdata/advection_850.grib%\'shortName="u"\' share/glgrib/testdata/advection_850.grib%\'shortName="v"\' --field[0].type STREAM --field[0].palette.name cold_hot --land.on --grid.on --grid.resolution 18 --grid.color black --landscape.on --landscape.path landscape/white.bmp --landscape.scale 0.99 --view.lon -10.364 --view.lat 46.8244 --view.fov 5.3 --view.projection XYZ --render.width 1200 --field[0].stream.width 0.5 --field[0].scale 1.001 --ticks.labels.on --ticks.labels.font.color.foreground black --render.offscreen.on --render.offscreen.frames 36',
 'STREAM'       , "Lat/lon streamlines, minimum speed and maximum length            " ,  stream_limits       => '--field[0].path share/glgrib/testdata/advection_850.grib%\'shortName="u"\' share/glgrib/testdata/advection_850.grib%\'shortName="v"\' --field[0].type STREAM --field[0].palette.colors darkblue --land.on --land.layers[0].path share/glgrib/coastlines/shp/GSHHS_i_L1.shp --land.layers[1].path share/glgrib/coastlines/shp/GSHHS_i_L2.shp --land.layers[2].path share/glgrib/coastlines/shp/GSHHS_i_L3.shp --land.layers[3].path share/glgrib/coastlines/shp/GSHHS_i_L5.shp --land.layers[0].color grey --grid.on --grid.resolution 18  --grid.color black  --landscape.on --landscape.path landscape/white.bmp --landscape.scale 0.99 --view.lon -9.5 --view.lat 46 --view.fov 4.9 --view.projection LATLON  --render.width 1200 --field[0].stream.minspeed 3 --field[0].stream.maxlen 1000',
 'PARTICLE'     , "Wind particles on a lat/lon grid                                 " ,  particle_latlon     => '--field[0].path share/glgrib/testdata/advection_850.grib%\'shortName="u"\' share/glgrib/testdata/advection_850.grib%\'shortName="v"\' --field[0].type PARTICLE --field[0].palette.name cold_hot --land.on --grid.on --grid.resolution 18 --grid.color black --landscape.on --landscape.path landscape/white.bmp --landscape.scale 0.99 --view.lon -10.364 --view.lat 46.8244 --view.fov 5.3 --render.width 1200 --field[0].scale 1.001 --render.offscreen.on --render.offscreen.frames 20',
 'PARTICLE'     , "Wind particles on a stretched rotated Gaussian grid (t1198c2.2)  " ,  particle_t1198c22   => '--field[0].path share/glgrib/testdata/wind+temp/t1198c2.2/S105WIND.U.PHYS.grb share/glgrib/testdata/wind+temp/t1198c2.2/S105WIND.V.PHYS.grb --field[0].type PARTICLE --field[0].palette-{ --colors grey green --min 0. --max 40. --values 0. 40. }- --field[0].scale 1.001 --coast.on --coast.lines.color red --coast.lines.scale 1.002 --grid.on --grid.color black --grid.scale 1.002 --landscape.on --landscape.path landscape/white.bmp --landscape.scale 0.99 --view.lon 2 --view.lat 46.7 --view.fov 12 --render.width 1200 --render.offscreen.on --render.offscreen.frames 20',
 'PARTICLE'     , "Wind particles on the globe, even density (glob025)              " ,  particle_glob025    => '--field[0].path share/glgrib/testdata/wind+temp/glob025/P020WIND.U.PHYS.grb share/glgrib/testdata/wind+temp/glob025/P020WIND.V.PHYS.grb --field[0].type PARTICLE --field[0].palette-{ --colors grey green --min 0. --max 40. --values 0. 40. }- --field[0].scale 1.001 --coast.on --coast.lines.color red --landscape.on --landscape.path landscape/white.bmp --landscape.scale 0.99 --view.lon 2 --view.lat 46.7 --render.width 1000 --render.height 1000 --render.offscreen.on --render.offscreen.frames 20',
 'PARTICLE'     , "Wind particles on a Lambert grid (AROME 2.5 km)                  " ,  particle_lambert    => '--field[0].path share/glgrib/testdata/aro2.5/S090WIND.U.PHYS.grb share/glgrib/testdata/aro2.5/S090WIND.V.PHYS.grb --field[0].type PARTICLE --field[0].palette-{ --colors grey green --min 0. --max 40. --values 0. 40. }- --field[0].scale 1.01 --landscape.on --landscape.path landscape/white.bmp --coast.on --coast.lines.color pink --view.lon 2 --view.lat 46.7 --view.fov 4 --render.width 1200 --render.offscreen.on --render.offscreen.frames 20',
 'PARTICLE'     , "Wind particles over streamlines, fading trails                   " ,  particle_stream     => '--field[0].path share/glgrib/testdata/advection_850.grib%\'shortName="u"\' share/glgrib/testdata/advection_850.grib%\'shortName="v"\' --field[0].type STREAM --field[0].palette.colors "#00000080" --field[0].stream.width 0.0 --field[1].path share/glgrib/testdata/advection_850.grib%\'shortName="u"\' share/glgrib/testdata/advection_850.grib%\'shortName="v"\' --field[1].type PARTICLE --field[1].palette.name cold_hot --field[1].particle.trail 24 --field[1].particle.fade 2 --field[1].scale 1.002 --landscape.on --landscape.path landscape/white.bmp --landscape.scale 0.99 --coast.on --coast.lines.color black --view.lon -10.364 --view.lat 46.8244 --view.fov 5.3 --render.width 1200 --render.offscreen.on --render.offscreen.frames 20',
 'MISC'         , "Zoom with Schmidt transform                                      " ,  zoomschmidt1        => '--field[0].path share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb --view.zoom.on  --coast.on --coast.lines.color black --view.lon 2 --view.lat 46.7 --view.zoom.stretch 0.2 --grid.off',
 'SCALAR'       , "Temperature with fixed palette                                   " ,  fixedpaltemp        => '--field[0].path share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --field[0].user_pref.off --field[0].palette-{ --colors blue pink orange yellow cyan --values 260 270 280 290 300 320 --fixed.on --linear.on }-  --field[0].type ISOFILL --field[0].isofill.levels 260 270 280 290 300 320 --colorbar.on  --render.width 1200 --coast.on --coast.lines.color black',
 'SCALAR'       , "Temperature with fixed palette (smooth)                          " ,  fixedpalscalsmooth  => '--field[0].path share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --field[0].user_pref.off --field[0].palette-{ --colors blue pink orange yellow cyan --values 260 270 280 290 300 320 --fixed.on --linear.on }-  --colorbar.on  --render.width 1200 --coast.on --coast.lines.color black  --field[0].scalar.smooth.on',
 'SCALAR'       , "Temperature with fixed palette (rough)                           " ,  fixedpalscalrough   => '--field[0].path share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --field[0].user_pref.off --field[0].palette-{ --colors blue pink orange yellow cyan --values 260 270 280 290 300 320 --fixed.on --linear.on }-  --colorbar.on  --render.width 1200 --coast.on --coast.lines.color black',
 'SCALAR'       , "Precipitation type, fixed palette with thresholds on the classes " ,  ptypefixed          => '--landscape.on --field[0].path share/glgrib/testdata/ptype.grib --field[0].scale 1.01 --field[0].user_pref.off --colorbar.on --render.width 1000 --render.height 800 --coast.on --coast.lines.color black --view.lat 52 --view.lon 2 --view.fov 4 --field[0].palette-{ --colors "#00000000" green blue red cyan white magenta orange yellow --values 0 1 2 3 4 5 6 7 8 9 --fixed.on }-',
 'SCALAR'       , "Precipitation type, value of the nearest grid point              " ,  ptypenearest        => '--landscape.on --field[0].path share/glgrib/testdata/ptype.grib --field[0].scale 1.01 --field[0].user_pref.off --colorbar.on --render.width 1000 --render.height 800 --coast.on --coast.lines.color black --view.lat 52 --view.lon 2 --view.fov 4 --field[0].palette-{ --colors "#00000000" green blue red cyan white magenta orange yellow --values -0.5 0.5 1.5 2.5 3.5 4.5 5.5 6.5 7.5 8.5 --fixed.on }- --field[0].scalar.nearest.on',
 'HEIGHT'       , "Orography with height, lit (normals from the relief)             " ,  reliefshading       => '--field[0].path share/glgrib/testdata/t1798/Z.grb --field[0].user_pref.off --field[0].palette.name topo --field[0].geometry.height.on --field[0].geometry.height.scale 28 --view.lat 30 --view.lon 8 --view.fov 9 --render.width 800 --render.height 800 --scene.light.on --scene.light.lon -60 --scene.light.lat 20',
 'SCALAR'       , "Display field in offscreen mode city lights                      " ,  citylight           => '--landscape.on --render.offscreen.on --render.offscreen.frames 36 --scene.light.rotate.on --scene.light.on --field[0].path ./share/glgrib/testdata/town/town1800.grb  --field[0].palette-{ --colors "#bbbb0000" "#bbbb00ff" "#bbbb00ff"  --values 0. 0.1 1.0 }- --field[0].scalar.light.reverse.on --field[1].path share/glgrib/testdata/t1198c2.2/SURFNEBUL.BASSE.grb --field[1].scale 1.03 --field[1].palette.name cloud_auto --scene.light.rotate.rate 10',
 'SATELLITE'    , "SSMI satellite data                                              " ,  ssmigeopoints       => '--geopoints[0].path share/glgrib/testdata/geopoints/ssmis_light.nc --geopoints[0].on  --geopoints[0].points.scale 1.005 --geopoints[0].points.palette.name cold_hot  --landscape.on  --geopoints[0].points.size.value 0.5 --grid.on --grid.color black --coast.on --coast.lines.color black --colorbar.on  --geopoints[0].points.palette.min 200 --geopoints[0].points.palette.max 240 --geopoints[0].lon col_4 --geopoints[0].lat col_3 --geopoints[0].val col_5 --render.width 1200 --view.lat -32.736 --view.lon 41.909',
 'SATELLITE'    , "SSMI satellite data (polar projection)                           " ,  ssmigeopointspolar  => '--geopoints[0].path share/glgrib/testdata/geopoints/ssmis_light.nc --geopoints[0].on --geopoints[0].points.palette.name cold_hot --landscape.on --geopoints[0].points.size.value 0.5 --grid.on --grid.color black --coast.on --coast.lines.color black --colorbar.on --geopoints[0].points.palette.min 200 --geopoints[0].points.palette.max 240 --geopoints[0].lon col_4 --geopoints[0].lat col_3 --geopoints[0].val col_5 --render.width 1200 --view.lat 62.577 --view.lon 71.4523 --view.projection POLAR_NORTH --view.fov 43.5',
 'SATELLITE'    , "SSMI satellite data (lat/lon)                                    " ,  ssmigeopointlatlon  => '--geopoints[0].path share/glgrib/testdata/geopoints/ssmis_light.nc --geopoints[0].on --geopoints[0].points.palette.name cold_hot --landscape.on --geopoints[0].points.size.value 0.5 --grid.on --grid.color black --coast.on --coast.lines.color black --colorbar.on --geopoints[0].points.palette.min 200 --geopoints[0].points.palette.max 240 --geopoints[0].lon col_4 --geopoints[0].lat col_3 --geopoints[0].val col_5 --render.width 1200  --view.fov 36.5 --view.lat 5.04296 --view.lon -9.39295 --view.projection LATLON  --view.clip.xmin 0.15',
 'SATELLITE'    , "Observations: report closest to a date, quality control (rejected in grey)" ,  obsqc               => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].val airTemperature --geopoints[0].select.time.on --geopoints[0].select.time.date 2023/02/26_06:00:00 --geopoints[0].select.time.closest.on --geopoints[0].qc.on --geopoints[0].qc.values 0 --geopoints[0].points.palette.name cold_hot --geopoints[0].points.size.value 0.6 --coast.on --colorbar.on --scene.title.on --view.lon 10 --view.lat 50 --view.fov 8 --render.width 1200',
 'SATELLITE'    , "Observations: soundings, one pressure level                      " ,  obslevel            => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-temp.nc --geopoints[0].val airTemperature --geopoints[0].select.level.on --geopoints[0].select.level.value 50000 --geopoints[0].select.level.tolerance 0.01 --geopoints[0].points.palette.name cold_hot --geopoints[0].points.size.value 1.5 --coast.on --colorbar.on --scene.title.on --view.lon 10 --view.lat 50 --view.fov 8 --render.width 1200',
 'SATELLITE'    , "Observations: one channel of a swath, points of 70 km (lat/lon)  " ,  obschannelkm        => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-radiance.nc --geopoints[0].val brightnessTemperature --geopoints[0].channel 5 --geopoints[0].points.size.km 70 --geopoints[0].points.palette.name cold_hot --coast.on --colorbar.on --scene.title.on --view.lon -5 --view.lat 40 --view.fov 10 --view.projection LATLON --render.width 1200',
 'SATELLITE'    , "Observations: every report (coordinates from CF attributes)      " ,  obsall              => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].val airTemperature --geopoints[0].points.palette.name cold_hot --geopoints[0].points.size.value 0.6 --coast.on --colorbar.on --scene.title.on --view.lon 10 --view.lat 50 --view.fov 8 --render.width 1200',
 'SATELLITE'    , "Observations: reports within 10 minutes of a date                " ,  obswindow           => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].val airTemperature --geopoints[0].points.palette.name cold_hot --geopoints[0].points.size.value 0.6 --coast.on --colorbar.on --scene.title.on --view.lon 10 --view.lat 50 --view.fov 8 --render.width 1200 --geopoints[0].select.time.on --geopoints[0].select.time.date 2023/02/26_06:00:00 --geopoints[0].select.time.window 600',
 'SATELLITE'    , "Observations: quality control (flags 0 and 1 accepted, rejected hidden)" ,  obsqchide           => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].val airTemperature --geopoints[0].points.palette.name cold_hot --geopoints[0].points.size.value 0.6 --coast.on --colorbar.on --scene.title.on --view.lon 10 --view.lat 50 --view.fov 8 --render.width 1200 --geopoints[0].select.time.on --geopoints[0].select.time.date 2023/02/26_06:00:00 --geopoints[0].select.time.closest.on --geopoints[0].qc.on --geopoints[0].qc.values 0 1 --geopoints[0].qc.rejected.off',
 'SATELLITE'    , "Observations: the quality flags                                  " ,  obsqcflag           => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].val airTemperature_flag --geopoints[0].points.palette.name cold_hot --geopoints[0].points.size.value 0.6 --coast.on --colorbar.on --scene.title.on --view.lon 10 --view.lat 50 --view.fov 8 --render.width 1200 --geopoints[0].select.time.on --geopoints[0].select.time.date 2023/02/26_06:00:00 --geopoints[0].select.time.closest.on',
 'SATELLITE'    , "Observations: swath channel 8, points of 70 km (globe)           " ,  obskmglobe          => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-radiance.nc --geopoints[0].val brightnessTemperature --geopoints[0].points.palette.name cold_hot --coast.on --colorbar.on --scene.title.on --render.width 1200 --geopoints[0].channel 8 --geopoints[0].points.size.km 70 --view.lon 0 --view.lat 45 --view.fov 15',
 'SATELLITE'    , "Observations: swath channel 1, points of 70 km (polar stereographic)" ,  obskmpolar          => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-radiance.nc --geopoints[0].val brightnessTemperature --geopoints[0].points.palette.name cold_hot --coast.on --colorbar.on --scene.title.on --render.width 1200 --geopoints[0].channel 1 --geopoints[0].points.size.km 70 --view.lon 0 --view.lat 50 --view.fov 25 --view.projection POLAR_NORTH',
 'SATELLITE'    , "Observations: ocean temperature at 200 m (times in hours)        " ,  obsocean            => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-ocean.nc --geopoints[0].select.level.on --geopoints[0].select.level.tolerance 0.01 --geopoints[0].select.time.on --geopoints[0].select.time.date 2023/02/26_06:00:00 --geopoints[0].select.time.window 43200 --geopoints[0].points.palette.name cold_hot --geopoints[0].points.size.km 150 --coast.on --colorbar.on --scene.title.on --view.lon -25 --view.lat 45 --view.fov 8 --render.width 1200 --geopoints[0].val oceanographicWaterTemperature --geopoints[0].select.level.value 200',
 'SATELLITE'    , "Observations: sea surface salinity (level 0)                     " ,  obssalinity         => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-ocean.nc --geopoints[0].select.level.on --geopoints[0].select.level.tolerance 0.01 --geopoints[0].select.time.on --geopoints[0].select.time.date 2023/02/26_06:00:00 --geopoints[0].select.time.window 43200 --geopoints[0].points.palette.name cold_hot --geopoints[0].points.size.km 150 --coast.on --colorbar.on --scene.title.on --view.lon -25 --view.lat 45 --view.fov 8 --render.width 1200 --geopoints[0].val salinity --geopoints[0].select.level.value 0',
 'SATELLITE'    , "Observations: wind barbs in knots (surface)                      " ,  obswindbarbs        => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].select.time.on --geopoints[0].select.time.date 2023/02/26_06:00:00 --geopoints[0].select.time.closest.on --geopoints[0].wind.on --geopoints[0].wind.knots.on --geopoints[0].wind.vector.barb.on --geopoints[0].wind.vector.barb.step 10 --geopoints[0].wind.vector.barb.pennant.step 50 --geopoints[0].wind.vector.barb.circle.level 2.5 --geopoints[0].wind.vector.barb.color yellow --coast.on --scene.title.on --view.lon 6 --view.lat 52 --view.fov 6 --render.width 1200',
 'SATELLITE'    , "Observations: wind arrows and temperature at 250 hPa             " ,  obswindarrows       => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-temp.nc --geopoints[0].val airTemperature --geopoints[0].points.palette.name cold_hot --geopoints[0].points.size.value 1.2 --geopoints[0].select.level.on --geopoints[0].select.level.value 25000 --geopoints[0].select.level.tolerance 0.01 --geopoints[0].wind.on --geopoints[0].wind.length 40 --geopoints[0].wind.thin 0 --colorbar.on --coast.on --scene.title.on --view.lon 10 --view.lat 50 --view.fov 8 --render.width 1200',
 'SATELLITE'    , "Observations: temperature and wind barbs, thinned (lat/lon)      " ,  obswindlatlon       => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].select.time.on --geopoints[0].select.time.date 2023/02/26_06:00:00 --geopoints[0].select.time.closest.on --geopoints[0].val airTemperature --geopoints[0].points.palette.name cold_hot --geopoints[0].points.size.value 0.5 --geopoints[0].wind.on --geopoints[0].wind.knots.on --geopoints[0].wind.vector.barb.on --geopoints[0].wind.vector.barb.step 10 --geopoints[0].wind.vector.barb.pennant.step 50 --geopoints[0].wind.vector.barb.circle.level 2.5 --geopoints[0].wind.length 25 --geopoints[0].wind.thin 40 --coast.on --scene.title.on --colorbar.on --view.lon 8 --view.lat 52 --view.fov 9 --view.projection LATLON --render.width 1200',
 'SATELLITE'    , "Observations: wind arrows coloured by the speed                  " ,  obswindspeed        => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].select.time.on --geopoints[0].select.time.date 2023/02/26_06:00:00 --geopoints[0].select.time.closest.on --geopoints[0].wind.on --scene.title.on --scene.title.font.color.foreground black --colorbar.on --colorbar.font.color.foreground black --view.lon 6 --view.lat 52 --view.fov 6 --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --render.width 1200 --render.height 800 --geopoints[0].wind.length 40 --geopoints[0].wind.vector.arrow.color #00000000 --geopoints[0].wind.vector.color.palette.name rainbow',
 'SATELLITE'    , "Observations: dashed wind barbs coloured by the temperature      " ,  obswindcolor        => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].select.time.on --geopoints[0].select.time.date 2023/02/26_06:00:00 --geopoints[0].select.time.closest.on --geopoints[0].wind.on --scene.title.on --scene.title.font.color.foreground black --colorbar.on --colorbar.font.color.foreground black --view.lon 6 --view.lat 52 --view.fov 6 --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --render.width 1200 --render.height 800 --view.projection LATLON --geopoints[0].wind.color.var airTemperature --geopoints[0].wind.vector-{ --barb.on --barb.dash off_level --origin.marker circle --color.palette.name rainbow }-',
 'SATELLITE'    , "Observations: drifting radiosondes in 3D, temperature            " ,  obstracksonde       => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-sonde.nc --geopoints[0].val airTemperature --geopoints[0].points.palette.name cold_hot --geopoints[0].height.on --geopoints[0].track.on --geopoints[0].track.width 3 --landscape.on --colorbar.on --coast.on --scene.title.on --view.lon 10 --view.lat 46 --view.fov 7 --render.width 1200',
 'SATELLITE'    , "Observations: aircraft flights in 3D, temperature                " ,  obstrackaircraft    => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-aircraft.nc --geopoints[0].val airTemperature --geopoints[0].points.palette.name cold_hot --geopoints[0].height.on --geopoints[0].track.on --geopoints[0].track.by flight --geopoints[0].track.width 3 --landscape.on --colorbar.on --coast.on --scene.title.on --view.lon 10 --view.lat 45 --view.fov 7 --render.width 1200',
 'SATELLITE'    , "Observations: drifting buoys, tracks cut at gaps of 12 hours     " ,  obstrackbuoy        => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-buoy.nc --geopoints[0].val seaSurfaceTemperature --geopoints[0].points.palette.name cold_hot --geopoints[0].points.size.value 0.5 --geopoints[0].track.on --geopoints[0].track.gap 43200 --geopoints[0].track.points.on --landscape.on --colorbar.on --coast.on --scene.title.on --view.lon -28 --view.lat 49 --view.fov 4 --render.width 1200',
 'SATELLITE'    , "Observations: radio occultations in 3D, temperature              " ,  obstrackgnssro      => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-gnssro.nc --geopoints[0].val airTemperature --geopoints[0].points.palette.name cold_hot --geopoints[0].height.on --geopoints[0].track.on --geopoints[0].track.width 3 --geopoints[0].track.points.on --geopoints[0].points.size.value 0.4 --landscape.on --colorbar.on --coast.on --scene.title.on --view.lon 8 --view.lat 45 --view.fov 7 --render.width 1200',
 'SATELLITE'    , "Observations: drift of the radiosondes (lat/lon)                 " ,  obstracklatlon      => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-sonde.nc --geopoints[0].val airTemperature --geopoints[0].points.palette.name cold_hot --geopoints[0].track.on --geopoints[0].track.width 3 --colorbar.on --coast.on --grid.on --scene.title.on --view.projection LATLON --view.lon 10 --view.lat 51 --view.fov 7 --render.width 1200',
 'SATELLITE'    , "Observations: aircraft winds at their height                     " ,  obsheightwind       => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-aircraft.nc --geopoints[0].height.on --geopoints[0].track.on --geopoints[0].track.by flight --geopoints[0].track.width 1 --geopoints[0].wind.on --geopoints[0].wind.knots.on --geopoints[0].wind.vector.barb.on --geopoints[0].wind.vector.barb.color yellow --geopoints[0].wind.length 25 --geopoints[0].wind.thin 30 --landscape.on --coast.on --scene.title.on --view.lon 10 --view.lat 40 --view.fov 4 --render.width 1200',
 'SATELLITE'    , "Observations: report of a surface station (pick)                 " ,  obspick             => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].val airTemperature --geopoints[0].points.palette.name cold_hot --geopoints[0].points.scale 1.002 --geopoints[0].select.time.on --geopoints[0].select.time.date 2023/02/26_06:00:00 --geopoints[0].select.time.closest.on --geopoints[0].qc.on --geopoints[0].qc.values 0 1 --geopoints[0].pick.on --geopoints[0].pick.lat 48.8 --geopoints[0].pick.lon 2.3 --landscape.on --coast.on --colorbar.on --scene.title.on --view.lon 6 --view.lat 50 --view.fov 4 --render.width 1200',
 'SATELLITE'    , "Observations: report of a level of a radiosonde at its height    " ,  obspickheight       => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-sonde.nc --geopoints[0].val airTemperature --geopoints[0].points.palette.name cold_hot --geopoints[0].height.on --geopoints[0].track.on --geopoints[0].track.width 3 --geopoints[0].pick.on --geopoints[0].pick.lat 47.3 --geopoints[0].pick.lon 10.4 --landscape.on --coast.on --colorbar.on --view.lon 12 --view.lat 44 --view.fov 3 --render.width 1200',
 'SATELLITE'    , "Observations: report of a field of view (three channels)         " ,  obspickchannel      => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-radiance.nc --geopoints[0].val brightnessTemperature --geopoints[0].channel 5 --geopoints[0].points.palette.name cold_hot --geopoints[0].points.size.km 48 --geopoints[0].pick.on --geopoints[0].pick.lat 46.9 --geopoints[0].pick.lon 4.7 --coast.on --colorbar.on --scene.title.on --view.lon 5 --view.lat 47 --view.fov 6 --render.width 1200',
 'SATELLITE'    , "Observations: surface temperature minus model (O-B)              " ,  obsomb              => '--field[0].path share/glgrib/testdata/geopoints/model-t2m.grib2 --field[0].type CONTOUR --field[0].contour.number 12 --field[0].palette.colors grey --geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].val airTemperature --geopoints[0].points.scale 1.002 --geopoints[0].select.time.on --geopoints[0].select.time.date 2023/02/26_06:00:00 --geopoints[0].select.time.closest.on --geopoints[0].points.palette.name cold_hot --geopoints[0].omb.on --geopoints[0].qc.on --geopoints[0].qc.values 0 1 --geopoints[0].pick.on --geopoints[0].pick.lat 48.8 --geopoints[0].pick.lon 2.3 --scene.select.field_rank -1 --landscape.on --coast.on --colorbar.on --scene.title.on --view.lon 10 --view.lat 50 --view.fov 6 --render.width 1200',
 'SATELLITE'    , "Observations: temperature minus model at 500 hPa (soundings)     " ,  obsomb500           => '--field[0].path share/glgrib/testdata/geopoints/model-t500.grib2 --field[0].type CONTOUR --field[0].palette.colors grey --geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-temp.nc --geopoints[0].val airTemperature --geopoints[0].points.palette.name cold_hot --geopoints[0].points.size.value 1.5 --geopoints[0].points.scale 1.002 --geopoints[0].select.level.on --geopoints[0].select.level.value 50000 --geopoints[0].select.level.tolerance 0.01 --geopoints[0].omb.on --scene.select.field_rank -1 --landscape.on --coast.on --colorbar.on --scene.title.on --view.lon 10 --view.lat 50 --view.fov 6 --render.width 1200',
 'SATELLITE'    , "Observations: model at the observations over the model field     " ,  obsombmodel         => '--field[0].path share/glgrib/testdata/geopoints/model-t2m.grib2 --field[0].palette.name cold_hot --field[0].palette.min 262 --field[0].palette.max 294 --geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-surface.nc --geopoints[0].val airTemperature --geopoints[0].points.scale 1.002 --geopoints[0].select.time.on --geopoints[0].select.time.date 2023/02/26_06:00:00 --geopoints[0].select.time.closest.on --geopoints[0].points.palette.name cold_hot --geopoints[0].points.palette.min 262 --geopoints[0].points.palette.max 294 --geopoints[0].omb.on --geopoints[0].omb.model.on --scene.select.field_rank -1 --coast.on --colorbar.on --scene.title.on --view.lon 10 --view.lat 50 --view.fov 6 --render.width 1200',
 'SATELLITE'    , "Observations: station plots over the isobars of a model          " ,  obsstation          => '--field[0].path share/glgrib/testdata/geopoints/model-mslp.grib2 --field[0].scale 1.001 --field[0].type CONTOUR --field[0].contour.levels 98400 98800 99200 99600 100000 100400 100800 101200 101600 102000 102400 102800 103200 --field[0].palette.colors #4da6ff --scene.select.field_rank -1 --geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-synop.nc --geopoints[0].station.on --geopoints[0].wind.on --geopoints[0].wind.vector.barb.on --geopoints[0].wind.knots.on --geopoints[0].wind.vector.barb.step 10 --geopoints[0].wind.vector.barb.pennant.step 50 --landscape.on --coast.on --scene.title.on --view.lon 5 --view.lat 55 --view.fov 2.2 --render.width 1200',
 'SATELLITE'    , "Observations: station plots, thinned on a wide view              " ,  obsstationthin      => '--field[0].path share/glgrib/testdata/geopoints/model-mslp.grib2 --field[0].scale 1.001 --field[0].type CONTOUR --field[0].contour.levels 98400 98800 99200 99600 100000 100400 100800 101200 101600 102000 102400 102800 103200 --field[0].palette.colors #4da6ff --scene.select.field_rank -1 --geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-synop.nc --geopoints[0].station.on --geopoints[0].wind.on --geopoints[0].wind.vector.barb.on --geopoints[0].wind.knots.on --geopoints[0].wind.vector.barb.step 10 --geopoints[0].wind.vector.barb.pennant.step 50 --landscape.on --coast.on --scene.title.on --view.lon 10 --view.lat 50 --view.fov 8 --render.width 1200',
 'SATELLITE'    , "Observations: station plots on a plane projection (fog, haze, calm)" ,  obsstationlatlon    => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-synop.nc --geopoints[0].station.on --geopoints[0].wind.on --geopoints[0].wind.vector.barb.on --geopoints[0].wind.knots.on --geopoints[0].wind.vector.barb.step 10 --geopoints[0].wind.vector.barb.pennant.step 50 --geopoints[0].wind.vector.barb.circle.level 2.5 --coast.on --grid.on --scene.title.on --view.projection LATLON --view.lon 22 --view.lat 43 --view.fov 4 --render.width 1200',
 'SATELLITE'    , "Observations: station plots, present weather as METAR text        " ,  obsstationtext      => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-synop.nc --geopoints[0].station.on --geopoints[0].station.weather.symbols.off --geopoints[0].wind.on --geopoints[0].wind.vector.barb.on --geopoints[0].wind.knots.on --geopoints[0].wind.vector.barb.step 10 --geopoints[0].wind.vector.barb.pennant.step 50 --geopoints[0].wind.vector.barb.circle.level 2.5 --coast.on --grid.on --scene.title.on --view.projection LATLON --view.lon 22 --view.lat 43 --view.fov 4 --render.width 1200',
 'SATELLITE'    , "Observations: the present weather symbols, codes 0 to 99         " ,  obsstationsymbols   => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-ww.nc --geopoints[0].station.on --geopoints[0].station.thin 1 --geopoints[0].station.temperature.var code --geopoints[0].station.temperature.color #ffd24d --geopoints[0].station.dewpoint.var "" --geopoints[0].station.pressure.var "" --geopoints[0].station.visibility.var "" --scene.title.on --view.projection LATLON --view.lon 11.6 --view.lat 41 --view.fov 4.2 --render.width 1200 --render.height 1000',
 'SATELLITE'    , "Observations: circles with an outline, the temperature beside     " ,  obsshapes           => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-synop.nc --geopoints[0].val airTemperature --geopoints[0].points-{ --scale 1.002 --size.value 1.2 --shape.name circle --shape.outline.on --shape.outline.color black --palette.name cold_hot }- --geopoints[0].text-{ --on --format %.0f --offset -273.15 --font-{ --color.foreground black --color.background "#00000000" --halo.width 0 }- }- --colorbar.on --landscape.on --landscape.path "" --landscape.color #d8d8c8 --coast.on --coast.lines.color #404040 --view.lat 45 --view.lon 12 --view.fov 6 --render.width 1000 --render.height 800',
 'SATELLITE'    , "Observations: symbols from a code (weather), station names below  " ,  obssymbols          => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-synop.nc --geopoints[0].symbol-{ --on --name ww --var presentWeather --font-{ --bitmap.scale 0.04 --color.foreground darkblue --color.background "#00000000" --halo.width 0 }- }- --geopoints[0].text-{ --on --var station --position bottom --font-{ --color.foreground black --color.background "#00000000" --halo.width 0 }- }- --landscape.on --landscape.path "" --landscape.color #d8d8c8 --coast.on --coast.lines.color #404040 --view.projection LATLON --view.lat 45 --view.lon 12 --view.fov 6 --render.width 1000 --render.height 800',
 'SATELLITE'    , "Observations: one cloud symbol for every observation (CM_6)       " ,  obssymbolname       => '--geopoints[0].on --geopoints[0].path share/glgrib/testdata/geopoints/obs-synop.nc --geopoints[0].symbol-{ --on --name CM_6 --font-{ --bitmap.scale 0.04 --color.foreground darkgreen --color.background "#00000000" --halo.width 0 }- }- --landscape.on --landscape.path "" --landscape.color #d8d8c8 --coast.on --coast.lines.color #404040 --view.lat 45 --view.lon 12 --view.fov 6 --render.width 1000 --render.height 800',
 'SATELLITE'    , "Cities drawn as stars                                             " ,  cities_shape        => '--cities.on --cities.points-{ --scale 1.002 --size.value 1.2 --color red --shape.name star --shape.outline.on --shape.outline.width 1 }- --landscape.on --landscape.path "" --landscape.color #d8d8c8 --coast.on --coast.lines.color #404040 --view.lat 46 --view.lon 8 --view.fov 8 --render.width 1000 --render.height 800',
 'VERTICAL'     , "TKE vertical sections                                            " ,  glob025verticaltke  => '--landscape.on --colorbar.on --render.width 1200 --grid.on --view.fov 25 --field[0].type VERTICAL --field[0].vertical.lon 0. 30. 60. 90. 120. 150. 180. 210. 240. 270. 300. 330. 0. --field[0].vertical.lat +60 -60 +60 -60 +60 -60 +60 -60 +60 -60 +60 -60 +60 --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels 0.002 0.05 0.1 0.15 0.20 0.25 0.30 --field[0].palette.min 0 --field[0].palette.max 5 --field[0].palette.colors "#85c68855" "#c1afcf" "#f2bc92" "#fef896" "#4777ae" --field[0].path share/glgrib/testdata/glob025/sfc_20_tke.grib2 share/glgrib/testdata/glob025/sfc_500_tke.grib2 share/glgrib/testdata/glob025/sfc_1000_tke.grib2 share/glgrib/testdata/glob025/sfc_1500_tke.grib2 share/glgrib/testdata/glob025/sfc_2000_tke.grib2 share/glgrib/testdata/glob025/sfc_2500_tke.grib2 share/glgrib/testdata/glob025/sfc_3000_tke.grib2',
 'VERTICAL'     , "Temperature vertical sections                                    " ,  tempvertical1       => '--render.width 1200 --landscape.on --grid.on --view.lon -20. --view.lat 45. --field[0].vertical.lon 0. 10. 90. 0. --field[0].vertical.lat 10. 80. 0. 10. --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels 0 0.05 0.10 0.20 --field[0].palette.name cold_hot --field[0].type VERTICAL --field[0].path share/glgrib/testdata/atourx01/pl_1000_t.grib2 share/glgrib/testdata/atourx01/pl_850_t.grib2 share/glgrib/testdata/atourx01/pl_500_t.grib2 share/glgrib/testdata/atourx01/pl_200_t.grib2',
 'VERTICAL'     , "Temperature vectical sections (discontinuous)                    " ,  tempvertical2       => '--landscape.on --grid.on --view.lon 0. --view.lat 45. --field[0].type VERTICAL --field[0].vertical.lon 0. 10. 9999. -20. +20. --field[0].vertical.lat 0. 80. 9999. +20. +30. --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels 0 0.05 0.10 0.20 --field[0].palette.name cold_hot --view.lon -40 --view.lat 30 --field[0].path share/glgrib/testdata/atourx01/pl_1000_t.grib2 share/glgrib/testdata/atourx01/pl_850_t.grib2 share/glgrib/testdata/atourx01/pl_500_t.grib2 share/glgrib/testdata/atourx01/pl_200_t.grib2',
 'VERTICAL'     , "Temperature vertical sections (missing values)                   " ,  tempvertical3       => '--grid.on --view.lon -50 --view.lat 30 --field[0].type VERTICAL --field[0].vertical.lon 0. 10. --field[0].vertical.lat 10. 80. --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels 0 0.05 0.10 0.20 --field[0].palette.name cold_hot --field[0].path share/glgrib/testdata/atourx01miss/pl_1000_t.grib2 share/glgrib/testdata/atourx01miss/pl_850_t.grib2 share/glgrib/testdata/atourx01miss/pl_500_t.grib2 share/glgrib/testdata/atourx01miss/pl_200_t.grib2',
 'VERTICAL'     , "Temperature vertical sections                                    " ,  tempvertical4       => '--landscape.on --grid.on --view.fov 25 --view.lat 35 --field[0].type VERTICAL --field[0].vertical.lon 0. 90. 180. 270. 0. --field[0].vertical.lat 0. 0. 0. 0. 0. --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels 0 0.05 0.10 0.20 --field[0].palette.name cold_hot --field[0].path share/glgrib/testdata/glob025/pl_1000_t.grib2 share/glgrib/testdata/glob025/pl_850_t.grib2 share/glgrib/testdata/glob025/pl_500_t.grib2 share/glgrib/testdata/glob025/pl_200_t.grib2 --colorbar.on --render.width 1200',
 'VERTICAL'     , "Vertical sections (wireframe mode)                               " ,  wirevertical        => '--view.lon 25 --view.lat 5 --view.fov 25 --field[0].path share/glgrib/testdata/t31c2.4/Z.grb --field[0].scalar.wireframe.on --field[1].palette.name cold_hot --field[1].type VERTICAL --field[1].vertical.lon 87. 87. 30. --field[1].vertical.lat 0. 70. 70. --field[1].vertical.wireframe.on --field[1].path share/glgrib/testdata/t31c2.4/Z.grb share/glgrib/testdata/t31c2.4/Z.grb --field[1].palette.name topo',
 'VERTICAL'     , "Vertical sections (rough mode)                                   " ,  roughvertical       => '--view.lon 25 --view.lat 5 --view.fov 25 --field[0].path share/glgrib/testdata/t31c2.4/Z.grb --field[0].scalar.wireframe.on --field[1].palette.name cold_hot --field[1].type VERTICAL --field[1].vertical.lon 87. 87. 30. --field[1].vertical.lat 0. 70. 70. --field[1].vertical.rough.on --field[1].path share/glgrib/testdata/t31c2.4/Z.grb share/glgrib/testdata/t31c2.4/Z.grb --field[1].palette.name topo',
 'VERTICAL'     , "Vertical section, heights from pressure levels (unsorted files)   " ,  verticallevel       => '--field[0].type VERTICAL --field[0].vertical.lon 10 10 --field[0].vertical.lat -60 70 --field[0].palette.name cold_hot --grid.on --coast.on --colorbar.on --render.width 1200 --view.lat 0 --view.lon 100 --view.fov 28 --field[0].path share/glgrib/testdata/glob025/pl_500_t.grib2 share/glgrib/testdata/glob025/pl_1000_t.grib2 share/glgrib/testdata/glob025/pl_200_t.grib2 share/glgrib/testdata/glob025/pl_850_t.grib2 share/glgrib/testdata/glob025/pl_100_t.grib2 share/glgrib/testdata/glob025/pl_700_t.grib2 share/glgrib/testdata/glob025/pl_300_t.grib2 share/glgrib/testdata/glob025/pl_925_t.grib2 --field[0].vertical.height.level.on',
 'VERTICAL'     , "Vertical section, heights from the geopotential                  " ,  verticalgeopotential => '--field[0].type VERTICAL --field[0].vertical.lon 10 10 --field[0].vertical.lat -60 70 --field[0].palette.name cold_hot --grid.on --coast.on --colorbar.on --render.width 1200 --view.lat 0 --view.lon 100 --view.fov 28 --field[0].path share/glgrib/testdata/glob025/pl_1000_t.grib2 share/glgrib/testdata/glob025/pl_925_t.grib2 share/glgrib/testdata/glob025/pl_850_t.grib2 share/glgrib/testdata/glob025/pl_700_t.grib2 share/glgrib/testdata/glob025/pl_500_t.grib2 share/glgrib/testdata/glob025/pl_300_t.grib2 share/glgrib/testdata/glob025/pl_200_t.grib2 share/glgrib/testdata/glob025/pl_100_t.grib2 --field[0].vertical.height.path share/glgrib/testdata/glob025/pl_1000_z.grib2 share/glgrib/testdata/glob025/pl_925_z.grib2 share/glgrib/testdata/glob025/pl_850_z.grib2 share/glgrib/testdata/glob025/pl_700_z.grib2 share/glgrib/testdata/glob025/pl_500_z.grib2 share/glgrib/testdata/glob025/pl_300_z.grib2 share/glgrib/testdata/glob025/pl_200_z.grib2 share/glgrib/testdata/glob025/pl_100_z.grib2 --field[0].vertical.height.exaggeration 50',
 'VERTICAL'     , "Vertical section, points below the ground hidden                 " ,  verticalground      => '--field[0].type VERTICAL --field[0].vertical.lon 10 10 --field[0].vertical.lat -60 70 --field[0].palette.name cold_hot --grid.on --coast.on --colorbar.on --render.width 1200 --view.lat 0 --view.lon 100 --view.fov 28 --field[0].path share/glgrib/testdata/glob025/pl_1000_t.grib2 share/glgrib/testdata/glob025/pl_925_t.grib2 share/glgrib/testdata/glob025/pl_850_t.grib2 share/glgrib/testdata/glob025/pl_700_t.grib2 share/glgrib/testdata/glob025/pl_500_t.grib2 --field[0].vertical.height.path share/glgrib/testdata/glob025/pl_1000_z.grib2 share/glgrib/testdata/glob025/pl_925_z.grib2 share/glgrib/testdata/glob025/pl_850_z.grib2 share/glgrib/testdata/glob025/pl_700_z.grib2 share/glgrib/testdata/glob025/pl_500_z.grib2 --field[0].vertical.height.exaggeration 300 --field[0].vertical.height.ground.path share/glgrib/testdata/glob025/pl_925_z.grib2',
 'VERTICAL'     , "TKE vertical sections, heights above ground from the GRIB levels " ,  verticaltkelevel    => '--landscape.on --colorbar.on --render.width 1200 --grid.on --view.fov 25 --field[0].type VERTICAL --field[0].vertical.lon 0. 30. 60. 90. 120. 150. 180. 210. 240. 270. 300. 330. 0. --field[0].vertical.lat +60 -60 +60 -60 +60 -60 +60 -60 +60 -60 +60 -60 +60 --field[0].vertical.height.level.on --field[0].palette.min 0 --field[0].palette.max 5 --field[0].palette.colors "#85c68855" "#c1afcf" "#f2bc92" "#fef896" "#4777ae" --field[0].path share/glgrib/testdata/glob025/sfc_20_tke.grib2 share/glgrib/testdata/glob025/sfc_500_tke.grib2 share/glgrib/testdata/glob025/sfc_1000_tke.grib2 share/glgrib/testdata/glob025/sfc_1500_tke.grib2 share/glgrib/testdata/glob025/sfc_2000_tke.grib2 share/glgrib/testdata/glob025/sfc_2500_tke.grib2 share/glgrib/testdata/glob025/sfc_3000_tke.grib2',
 'VERTICAL'     , "Vertical sections shorter than 1 degree                          " ,  verticalshort       => '--field[0].type VERTICAL --field[0].path share/glgrib/testdata/glob025/pl_1000_t.grib2 share/glgrib/testdata/glob025/pl_500_t.grib2 --field[0].palette.name cold_hot --field[0].vertical.lon 10 10 9999 10 10 9999 10 10 9999 10 10 --field[0].vertical.lat -30 -29.1 9999 0 0.6 9999 20 20.3 9999 40 40.1 --coast.on --grid.on --view.lat 0 --view.lon 100 --view.fov 30',
 'VERTICAL'     , "Vertical section of a single level (ribbon)                      " ,  verticalsingle      => '--field[0].type VERTICAL --field[0].path share/glgrib/testdata/glob025/pl_850_t.grib2 --field[0].palette.name cold_hot --field[0].vertical.lon -30 30 60 --field[0].vertical.lat 50 10 40 --coast.on --grid.on --view.lat 30 --view.lon 15 --view.fov 25',
 'VERTICAL'     , "Vertical sections are not drawn in plane projections             " ,  verticalplane       => '--field[0].type VERTICAL --field[0].path share/glgrib/testdata/glob025/pl_1000_t.grib2 share/glgrib/testdata/glob025/pl_500_t.grib2 --field[0].palette.name cold_hot --field[0].vertical.lon -30 30 60 --field[0].vertical.lat 50 10 40 --coast.on --grid.on --view.projection MERCATOR --view.lat 30 --view.lon 15 --view.fov 25',
 'VERTICAL'     , "Vertical section with light                                      " ,  verticallight       => '--field[0].type VERTICAL --field[0].path share/glgrib/testdata/glob025/pl_1000_t.grib2 share/glgrib/testdata/glob025/pl_850_t.grib2 share/glgrib/testdata/glob025/pl_700_t.grib2 share/glgrib/testdata/glob025/pl_500_t.grib2 --field[0].palette.name cold_hot --field[0].vertical.lon -30 30 60 --field[0].vertical.lat 50 10 40 --field[0].vertical.height.level.on --coast.on --grid.on --view.lat 30 --view.lon 15 --view.fov 25 --scene.light.on --scene.light.lon -30 --scene.light.lat 30',
 'VERTICAL'     , "Vertical section, model levels and surface pressure              " ,  verticalhybrid      => '--field[0].type VERTICAL --field[0].path share/glgrib/testdata/wind+temp/glob025/SURFTEMPERATURE.grb share/glgrib/testdata/wind+temp/glob025/P900TEMPERATURE.grb share/glgrib/testdata/wind+temp/glob025/S032TEMPERATURE.grb --field[0].palette.name cold_hot --field[0].vertical.lon -85 -45 --field[0].vertical.lat -20 -20 --field[0].vertical.height.level.on --field[0].vertical.height.surface.path share/glgrib/testdata/glob025/sfc_20_pres.grib2 --field[0].vertical.height.exaggeration 100 --coast.on --grid.on --view.lat 10 --view.lon -65 --view.fov 25',
 'VERTICAL'     , "Vertical section on the relief                                   " ,  verticalrelief      => '--field[0].path share/glgrib/testdata/t1798/Z.grb --field[0].palette.name topo --field[0].geometry.height.on --field[0].geometry.height.path share/glgrib/testdata/t1798/Z.grb --field[0].geometry.height.scale 28 --field[1].type VERTICAL --field[1].path share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb share/glgrib/testdata/wind+temp/t1798/S105TEMPERATURE.grb --field[1].palette.name cold_hot --field[1].vertical.lon 3 14 --field[1].vertical.lat 45 46.5 --field[1].vertical.height.top 0.03 --field[1].geometry.height.on --field[1].geometry.height.path share/glgrib/testdata/t1798/Z.grb --field[1].geometry.height.scale 28 --view.lat 28 --view.lon 8 --view.fov 9',
 'VERTICAL'     , "Vertical section across the polar cap of a stretched grid        " ,  verticalcap         => '--field[0].type VERTICAL --field[0].path share/glgrib/testdata/t31c2.4/S015WIND.U.PHYS.grb share/glgrib/testdata/t31c2.4/S015WIND.U.PHYS.grb --field[0].palette.name cold_hot --field[0].vertical.lon -177.42 -177.42 --field[0].vertical.lat -6.47 -86.47 --field[0].vertical.height.constant.on --field[0].vertical.height.constant.levels 0 0.1 --grid.on --coast.on --view.lat -20 --view.lon 120 --view.fov 30',
 'PROJECTION'   , "Polar stereographic projection, south pole                       " ,  polar_south         => '--field[0].path share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --grid.on --coast.on --coast.lines.color black --view.projection POLAR_SOUTH --view.lat -90 --view.lon 0 --view.fov 20',
 'PROJECTION'   , "Mollweide projection                                             " ,  mollweide           => '--field[0].path share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --grid.on --coast.on --coast.lines.color black --render.width 1200 --view.projection MOLLWEIDE --view.fov 45',
 'PROJECTION'   , "Robinson projection, wind, centred on 150E                       " ,  robinson            => '--field[0].path share/glgrib/testdata/uv200.grib%paramId=131 share/glgrib/testdata/uv200.grib%paramId=132 --field[0].type VECTOR --field[0].palette.name cold_hot --field[0].vector.arrow.color black --coast.on --coast.lines.color black --grid.on --render.width 1200 --view.projection ROBINSON --view.lon 150 --view.fov 45',
 'PROJECTION'   , "Robinson projection, edge of the map, fixed central meridian, roll" ,  robinson_edge       => '--field[0].path share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --grid.on --coast.on --coast.lines.color black --render.width 1200 --view.projection ROBINSON --view.meridian.on --view.meridian.lon 0 --view.lon 175 --view.lat 65 --view.roll 20 --view.fov 15',
 'PROJECTION'   , "Collignon projection                                             " ,  collignon           => '--field[0].path share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --grid.on --coast.on --coast.lines.color black --render.width 1200 --view.projection COLLIGNON --view.lat 0 --view.fov 62',
 'PROJECTION'   , "Bonne projection, isofill                                        " ,  bonne               => '--field[0].path share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --grid.on --coast.on --coast.lines.color black --render.width 1200 --field[0].type ISOFILL --field[0].palette.name cold_hot --view.projection BONNE --view.parallels.on --view.parallels.lat1 60 --view.lat 10 --view.fov 60',
 'PROJECTION'   , "Lambert conformal conic projection, two standard parallels       " ,  lambertconic        => '--field[0].path share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --grid.on --coast.on --coast.lines.color black --render.width 1200 --field[0].type CONTOUR --field[0].palette.name cold_hot --landscape.on --view.projection LAMBERT --view.parallels.on --view.parallels.lat1 43 --view.parallels.lat2 62 --view.lon 10 --view.lat 50 --view.fov 20',
 'PROJECTION'   , "Lambert conformal conic projection, pole and cut                 " ,  lambertconic_pole   => '--field[0].path share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --grid.on --coast.on --coast.lines.color black --render.width 1200 --view.projection LAMBERT --view.meridian.on --view.meridian.lon 10 --view.parallels.on --view.parallels.lat1 -30 --view.parallels.lat2 -60 --view.lon 160 --view.lat -80 --view.fov 30',
 'PROJECTION'   , "Lambert azimuthal equal area projection (EPSG:3035), cities      " ,  lambertazimuthal    => '--landscape.on --grid.on --coast.on --cities.on --cities.points.size.value 0.2 --cities.labels.on --cities.labels.population_min 2000000 --view.projection LAMBERT_AZIMUTHAL --view.parallels.on --view.parallels.lat1 52 --view.lon 10 --view.lat 52 --view.fov 8 --render.width 1200',
 'CONTOUR'      , "Values at one grid point in 6, with markers                      " ,  gridvalues          => '--field[0].path share/glgrib/testdata/t850.grb --field[0].type CONTOUR --field[0].palette.colors gray --field[0].values-{ --on --step 6 --offset -273.15 --font.color.foreground black --marker.on --marker.color red }- --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --render.width 1200 --view.projection LATLON --view.lon 15 --view.lat 45 --view.fov 8',
 'CONTOUR'      , "netCDF file : temperature in degrees C and geopotential, 700 hPa " ,  netcdfcontour       => '--field[0]-{ --path share/glgrib/testdata/netcdf/europe.nc%t,level=700 --units.name degC --user_pref.off --palette.name cold_hot }- --field[1]-{ --path share/glgrib/testdata/netcdf/europe.nc%shortName="z",level=700,time=1 --type CONTOUR --user_pref.off --scale 1.001 --units.name dam --palette.colors black --contour.levels 264 270 276 282 288 294 300 306 312 318 --contour.labels.on --contour.labels.format %.0f --contour.labels.font.color.foreground black --contour.labels.font.color.background white }- --colorbar.on --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --view.lon 5 --view.lat 50 --view.fov 9 --render.width 1200',
 'SCALAR'       , "Values at grid points, even density on the globe                 " ,  gridvalues_globe    => '--field[0].path share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --field[0].palette.name cold_hot --field[0].values-{ --on --offset -273.15 --font.color.foreground black }- --coast.on --coast.lines.color gray --render.width 1200 --view.lon 10 --view.lat 45',
 'VECTOR'       , "Values of the wind speed at grid points, from 8 m/s              " ,  gridvalues_wind     => '--field[0].path share/glgrib/testdata/wind+temp/t0224/S105WIND.U.PHYS.grb share/glgrib/testdata/wind+temp/t0224/S105WIND.V.PHYS.grb --field[0].type VECTOR --field[0].palette.name cold_hot --field[0].vector.arrow.color black --field[0].values-{ --on --format %.0f --min 8 --font.color.foreground black --font.color.background white --font.halo.width 0.1 }- --coast.on --coast.lines.color gray --render.width 1200 --view.lon 2 --view.lat 46 --view.fov 6',
 'PROJECTION'   , "Outline of the map, Mollweide projection                         " ,  outline_mollweide   => '--field[0].path share/glgrib/testdata/t850.grb --field[0].palette.name cold_hot --coast.on --coast.lines.color black --grid.on --grid.color gray --outline.on --outline.color yellow --outline.width 4 --view.projection MOLLWEIDE --view.lat 0 --view.lon 0 --view.fov 45 --render.width 1200 --render.height 600',
 'PROJECTION'   , "Outline of the globe                                             " ,  outline_globe       => '--field[0].path share/glgrib/testdata/t850.grb --field[0].palette.name cold_hot --coast.on --coast.lines.color black --outline.on --outline.color yellow --outline.width 4 --view.lat 40 --view.lon 0 --render.width 800 --render.height 800',
 'PROJECTION'   , "Values at grid points, Mollweide projection                      " ,  gridvalues_mollweide => '--field[0].path share/glgrib/testdata/wind+temp/t0224/S105TEMPERATURE.grb --field[0].palette.name cold_hot --field[0].values-{ --on --format %.0f --font.color.foreground black }- --coast.on --coast.lines.color gray --render.width 1200 --view.projection MOLLWEIDE --view.fov 45',
 'MISC'         , "Earth rotation, 2 frames                                         " ,  rotate_earth        => '--landscape.on --grid.on --coast.on --scene.rotate_earth.on --scene.rotate_earth.rate 45 --render.offscreen.on --render.offscreen.frames 2',
 'CLOUD'        , "Clouds, 3 layers, and orography contours: four fields            " ,  t1198_4f            => '--landscape.on --landscape.grid.path share/glgrib/testdata/t1198c2.2/Z.grb --field[0].path share/glgrib/testdata/t1198c2.2/SURFNEBUL.BASSE.grb --field[1].path share/glgrib/testdata/t1198c2.2/SURFNEBUL.MOYENN.grb --field[2].path share/glgrib/testdata/t1198c2.2/SURFNEBUL.HAUTE.grb --field[0].scale 1.03 --field[1].scale 1.04 --field[2].scale 1.05 --field[0].palette.name cloud_auto --field[1].palette.name cloud_auto --field[2].palette.name cloud_auto --field[3].path share/glgrib/testdata/t1198c2.2/Z.grb --field[3].type CONTOUR --field[3].scale 1.06 --field[3].palette.colors black',
 'MISC'         , "Offscreen file names with the field name and the date            " ,  offscreen_format    => '--field[0].path share/glgrib/testdata/t1198c2.2/N.grb --field[0].scale 1.03 --landscape.on --render.offscreen.on --render.offscreen.format TEST_%N_%F_%D.png',
 'MISC'         , "A missing file with fatal.on stops glgrib (expected failure)     " ,  fatal_missing       => '--field[0].path share/glgrib/testdata/nonexist.grb --field[0].fatal.on',
 'MISC'         , "Review: one frame per field of a file                            " ,  review              => '--review.on --review.path share/glgrib/testdata/uv200.grib --field[0].scale 1.01 --landscape.on',
 'MISC'         , "Review of a netCDF file: one frame per variable and level        " ,  netcdfreview        => '--review.on --review.path share/glgrib/testdata/netcdf/europe.nc --view.lon 5 --view.lat 50 --view.fov 9 --coast.on --render.width 600 --render.height 400',
 'DIFF'         , "Difference of two netCDF files with other dates, levels in reverse order" ,  netcdfdiff          => '--diff.on --diff.path share/glgrib/testdata/netcdf/europe.nc share/glgrib/testdata/netcdf/europe_t.nc --colorbar.on --view.lon 5 --view.lat 50 --view.fov 9 --coast.on --render.width 600 --render.height 400',
 'MISC'         , "Style of the parameter: palette of the 2 m temperature           " ,  style_palette       => '--field[0].path share/glgrib/testdata/2m_temperature.grib --landscape.on --coast.on --colorbar.on --colorbar.format %g --view.lon 5 --view.lat 45 --render.width 800 --render.height 800',
 'MISC'         , "Whole styles: z500 every 4 dam above rain in 24 h, in mm         " ,  style_whole         => '--field[0].path share/glgrib/testdata/total_precipitation.grib --field[0].style.on --field[1].path share/glgrib/testdata/z500.grb --field[1].style.on --field[1].scale 1.003 --scene.select.field_rank 0 --landscape.on --coast.on --colorbar.on --colorbar.format %g --view.lon 5 --view.lat 45 --render.width 800 --render.height 800',
 'MISC'         , "Style of the wind, chosen by its name                            " ,  style_name          => '--field[0].path share/glgrib/testdata/uv200.grib share/glgrib/testdata/uv200.grib%shortName=v --field[0].type STREAM --field[0].style.name wind_middle --landscape.on --coast.on --colorbar.on --colorbar.format %g --view.lon 5 --view.lat 45 --render.width 800 --render.height 800',
 'MISC'         , "Whole style of the cloud cover, whose file does not give the units" ,  style_nounits       => '--field[0].path share/glgrib/testdata/t1198c2.2/SURFNEBUL.TOTALE.grb --field[0].style.on --landscape.on --coast.on --colorbar.on --colorbar.format %g --render.width 800 --render.height 800',
 'SCALAR'       , "Mercator grid (AROME, West Indies)                                " ,  grid_mercator       => '--field[0].path share/glgrib/testdata/aro_mercator/SURFTEMPERATURE.grb --field[0].user_pref.off --field[0].palette.name cold_hot --field[0].geometry.frame.on --view.lon -60 --view.lat 15 --view.fov 9 --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --grid.on --grid.color gray --colorbar.on --colorbar.font.color.foreground black --render.width 1200',
 'STREAM'       , "Rotated lat/lon grid: temperature and streamlines                 " ,  grid_rotated        => '--field[0].path share/glgrib/testdata/grids/rotated_ll.t.grib --field[0].user_pref.off --field[0].palette.name cold_hot --field[1].path share/glgrib/testdata/grids/rotated_ll.u.grib share/glgrib/testdata/grids/rotated_ll.v.grib --field[1].type STREAM --field[1].user_pref.off --field[1].palette.colors black --field[1].scale 1.005 --view.lon 8 --view.lat 50 --view.fov 9 --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --grid.on --grid.color gray --colorbar.on --colorbar.font.color.foreground black --render.width 1200',
 'ISOFILL'      , "Polar stereographic grid, over the pole: isofill and barbs        " ,  grid_polar          => '--field[0].path share/glgrib/testdata/grids/polar_stereographic.t.grib --field[0].type ISOFILL --field[0].user_pref.off --field[0].palette.name cold_hot --field[1].path share/glgrib/testdata/grids/polar_stereographic.u.grib share/glgrib/testdata/grids/polar_stereographic.v.grib --field[1].type VECTOR --field[1].user_pref.off --field[1].vector-{ --norm.off --arrow.off --barb.on --barb.color black --density 25 }- --field[1].scale 1.005 --view.lon -105 --view.lat 80 --view.fov 20 --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --grid.on --grid.color gray --colorbar.on --colorbar.font.color.foreground white --render.width 1200',
 'CONTOUR'      , "Lambert conformal grid, two parallels, ellipsoid: contours, wind  " ,  grid_lambert        => '--field[0].path share/glgrib/testdata/grids/lambert.t.grib --field[0].type CONTOUR --field[0].user_pref.off --field[0].palette.colors black --field[0].contour.labels.on --field[0].contour.labels.format %.0f --field[0].scale 1.005 --field[1].path share/glgrib/testdata/grids/lambert.u.grib share/glgrib/testdata/grids/lambert.v.grib --field[1].type VECTOR --field[1].user_pref.off --field[1].palette.name BuPu --view.lon -97 --view.lat 40 --view.fov 10 --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --grid.on --grid.color gray --colorbar.on --colorbar.font.color.foreground black --colorbar.field_rank 1 --render.width 1200',
 'STREAM'       , "Lambert azimuthal equal area grid, ellipsoid: wind, streamlines   " ,  grid_azimuthal      => '--field[0].path share/glgrib/testdata/grids/lambert_azimuthal.u.grib share/glgrib/testdata/grids/lambert_azimuthal.v.grib --field[0].type VECTOR --field[0].user_pref.off --field[0].palette.name BuPu --field[0].vector.arrow.color red --field[1].path share/glgrib/testdata/grids/lambert_azimuthal.u.grib share/glgrib/testdata/grids/lambert_azimuthal.v.grib --field[1].type STREAM --field[1].user_pref.off --field[1].palette.colors black --field[1].scale 1.005 --view.lon 12 --view.lat 52 --view.fov 9 --landscape.on --landscape.path "" --landscape.color white --landscape.scale 0.99 --coast.on --coast.lines.color gray --grid.on --grid.color gray --colorbar.on --colorbar.font.color.foreground black --render.width 1200',
 'VECTOR'       , "Reference arrow (arrowkey)                                       " ,  arrowkey            => '--field[0].type VECTOR --field[0].path share/glgrib/testdata/aro2.5/S090WIND.U.PHYS.grb share/glgrib/testdata/aro2.5/S090WIND.V.PHYS.grb --field[0].scale 1.00 --field[0].vector.arrow.color green --view.lat 46.2 --view.lon 2.0 --view.fov 5 --coast.on --arrowkey.on --arrowkey.units m/s',
);

# What a test must do, besides exiting with status 0, loading its fields and writing images
%check =
(
  debug            => { output => qr/GL_RENDERER/o },
  fatal_missing    => { fail => 1 },
  review           => { images => qr/^TEST_000[01]\.png$/o },
  netcdfreview     => { images => qr/^TEST_000[0-7]\.png$/o },
  netcdfdiff       => { images => qr/^TEST_000[01]\.png$/o },
  offscreen_format => { images => qr/^TEST_0000_SURFNEBUL\.TOTALE_2019:01:03_12:00:00\.png$/o },
);


my @t = @test;
@test = ();
while (my ($kind, $desc, $name, $opts) = splice (@t, 0, 4))
  {
    $desc =~ s/\s*$//o;
    my @opts;
    if (ref ($opts))
      {
        my $i = 0;
        while (my $o = $opts->($i++))
          {
            $o =~ s/\n/ /goms;
            push @opts, [&quotewords ('\s+', 0, $o)];
          }
      }
    else
      {
        $opts =~ s/\n/ /goms;
        @opts = ([&quotewords ('\s+', 0, $opts)]);
      }
    $test{$name} && die ("Duplicate test: $name\n");
    $test{$name} = [$desc, \@opts];
    push @test, ($kind, $desc, $name, \@opts);
  }



# Run a command, copy its standard output to ours, and return the exit status and the output
sub runCommand
{
  my @cmd = @_;
  my $pid = open (my $fh, '-|') // die ("Cannot fork: $!");
  unless ($pid)
    {
      exec (@cmd) or die ("Cannot exec $cmd[0]: $!");
    }
  my $out = '';
  while (my $line = <$fh>)
    {
      print $line;
      $out .= $line;
    }
  close ($fh);
  return ($?, $out);
}

# Run a command, return its output and standard error
sub readCommand
{
  my @cmd = @_;
  my $pid = open (my $fh, '-|') // die ("Cannot fork: $!");
  unless ($pid)
    {
      open (STDERR, '>&STDOUT');
      exec (@cmd) or die ("Cannot exec $cmd[0]: $!");
    }
  local $/ = undef;
  my $out = <$fh> // '';
  close ($fh);
  chomp ($out);
  return $out;
}

# Compare the frames of a test exactly (same names, same sizes, AE 0) with those of the
# baseline BASE/<name>/TEST_*.png; die with the list of the frames that differ
sub checkFrames
{
  my ($name, $dir, $base, @img) = @_;

  unless (-d "$base/$name")
    {
      print "Test $name: no baseline in $base\n";
      push (@nobase, $name);
      return;
    }

  my %ref = map { (&basename ($_) => 1) } glob ("$base/$name/TEST_*.png");
  my %new = map { ($_ => 1) } @img;

  my @bad;
  for my $png (sort keys (%{ { %ref, %new } }))
    {
      my ($ref, $new) = ("$base/$name/$png", "$dir/$png");
      unless ($new{$png})
        {
          push (@bad, "$png: missing (in the baseline only)");
          next;
        }
      unless ($ref{$png})
        {
          push (@bad, "$png: new (not in the baseline)");
          next;
        }
      my ($sr, $sn) = map { &readCommand ('identify', '-format', '%wx%h', $_) } ($ref, $new);
      if ($sr ne $sn)
        {
          push (@bad, "$png: size $sn, baseline $sr");
          next;
        }
      my $ae = &readCommand ('compare', '-metric', 'AE', $ref, $new, 'null:');
      push (@bad, "$png: AE $ae") unless ($ae eq '0');
    }

  return unless (@bad);

  push (@differ, map { "$name/$_" } @bad);
  die (join ('', map { "Test $name differs from the baseline: $_\n" } @bad));
}

# Run one test in its own directory, test.run/<name>; die if it fails
sub runTest
{
  my ($name, $top) = @_;

  # CHECK=1 : offscreen, multisampling off, frames compared exactly with those of BASE
  my $chk  = $ENV{CHECK};
  my $auto = $ENV{AUTO} || $chk;
  my $comp = $ENV{COMP};

  (my $test = $test{$name}) or die ("Unknown test `$name'\n");
  my $check = $check{$name} || {};

  my $exec = $ENV{GLGRIB_BIN} || "$Bin/../bin/glgrib";
  $exec = 'File::Spec'->rel2abs ($exec, $top) if ($exec =~ m{/}o);

  my @argl = map { [@$_] } @{ $test->[1] };

  if ($argl[0][0] !~ m/^--/o)
    {
      $auto = 0;
    }

  if ($auto)
    {
      for my $argl (@argl)
        {
          my $off = grep { m/^--render.offscreen.on$/o } @$argl;
          push (@$argl, '--render.offscreen.on') unless ($off);
          # A test may choose its file names, if they start with TEST_;
          # %N is the frame number of each run : the frames of several runs are renamed after each run
          my $fmt = grep { m/^--render.offscreen.format$/o } @$argl;
          push (@$argl, '--render.offscreen.format', (scalar (@argl) > 1) ? 'RUN_%N.png' : 'TEST_%N.png') unless ($fmt);
          # No Author/Time in the PNG files : identical images give identical files (decision Q5)
          push (@$argl, '--render.offscreen.metadata.off');
          # Without a script, the shell would wait for commands
          my $script = grep { m/^--shell.script$/o } @$argl;
          @$argl = grep { $_ ne '--shell.on' } @$argl unless ($script);
          # Multisampling is not reproducible (Intel driver) : off in check mode, last option wins
          push (@$argl, '--render.antialiasing.off') if ($chk);
        }
    }

  # The test data paths are relative to the top of the tree : links in the directory of the test
  my $dir = "$top/test.run/$name";
  &mkpath ($dir);
  unlink (glob ("$dir/TEST*.png"), glob ("$dir/RUN_*.png"), glob ("$dir/snapshot_*.png"), glob ("$dir/diff_*.png"), "$dir/TEST.gif");
  my %link = (share => (-d "$top/share" ? "$top/share" : "$Bin/../share"), scripts => $Bin);
  for my $l (sort keys (%link))
    {
      unlink ("$dir/$l");
      symlink ($link{$l}, "$dir/$l") or die ("Cannot link $dir/$l: $!");
    }

  # No glGrib.db in the current directory, no ~/.glGribrc : the preferences of the user do not change the images
  local $ENV{XDG_CACHE_HOME} = $ENV{XDG_CACHE_HOME} // "$ENV{HOME}/.cache";
  local $ENV{HOME} = $dir;

  chdir ($dir) or die ("Cannot chdir to $dir: $!");

  my ($error, $failed, $output) = ('', 0, '');

  for my $argl (@argl)
    {
      my @cmd = ($exec, @$argl);

      print "Running test $name...\n";
      print "@cmd\n";

      my ($status, $out) = (0, '');
      @cmd = ('gdb', '-ex=set confirm on', '-ex=run', '-ex=quit', '--args', @cmd) if ($ENV{GDB});

      # The output is read only offscreen : a pipe would hide the prompt of the shell
      if ($auto && (! $ENV{GDB}))
        {
          ($status, $out) = &runCommand (@cmd);
        }
      else
        {
          $status = system (@cmd);
        }
      $output .= $out;

      # A field that cannot be read is an error, even if glgrib goes on; the reason comes
      # before the exit status (1 since the shell fixes, #54)
      if ($out =~ m/^(Cannot load field.*)$/om)
        {
          $failed = 1;
          $error ||= $1;
        }

      if ($status)
        {
          $failed = 1;
          $error ||= "exit status " . ($status & 127 ? "signal " . ($status & 127) : ($status >> 8));
        }

      # Frames of one of several runs, and images written by the shell command snapshot
      if ($auto)
        {
          my $n = scalar (my @img = glob ('TEST_*.png'));
          for my $png ((sort glob ('RUN_*.png')), (sort glob ('snapshot_*.png')))
            {
              rename ($png, sprintf ('TEST_%4.4d.png', $n++));
            }
        }

      last if ($failed && (! $check->{fail}));
    }

  my @img = sort glob ('TEST_*.png');

  chdir ($top) or die ("Cannot chdir to $top: $!");
  unlink ("$dir/$_") for (sort keys (%link));

  if ($check->{fail})
    {
      die ("Test $name should fail, and did not\n") unless ($failed);
      print "Test $name failed as expected ($error)\n";
      return;
    }

  die ("Test $name failed: $error\n") if ($failed);

  die ("Test $name: output does not match $check->{output}\n")
    if ($check->{output} && ($output !~ $check->{output}));

  return unless ($auto);

  die ("Test $name wrote no image\n") unless (@img);

  if ($check->{images})
    {
      my @bad = grep { $_ !~ $check->{images} } @img;
      die ("Test $name: unexpected image names @bad\n") if (@bad);
    }

  # The date of %D has colons : not in the names of the frames, for the file systems of Windows
  for my $png (@img)
    {
      (my $new = $png) =~ s/://go;
      next if ($new eq $png);
      rename ("$dir/$png", "$dir/$new") or die ("Cannot rename $dir/$png: $!");
      $png = $new;
    }

  if ((scalar (@img) > 1) && (! $ENV{NOMOVIE}))
    {
      # Animated PNG, 5 frames per second, endless loop; ffmpeg, because ImageMagick 6 cannot write this format.
      # One palette of 256 colors for all the frames, no dithering : 2.5 times smaller than full colors
      my $filter = 'split[a][b];[a]palettegen=reserve_transparent=0[p];[b][p]paletteuse=dither=none';
      my @cmd = ('ffmpeg', '-nostdin', '-v', 'error', '-y', '-framerate', 5, '-pattern_type', 'glob', '-i', "$dir/TEST_*.png",
                 '-lavfi', $filter, '-plays', 0, '-pred', 'none', '-f', 'apng', "$dir/TEST.png");
      (system (@cmd) == 0) or die ("Test $name: ffmpeg failed\n");
    }

  if ($ENV{SAVE})
    {
      my $save = 'File::Spec'->rel2abs ("$ENV{SAVE}/$name", $top);
      &rmtree ($save);
      &mkpath ($save);
      for my $png (@img)
        {
          &copy ("$dir/$png", "$save/$png") or die ("Cannot copy $dir/$png to $save: $!");
        }
    }

  &checkFrames ($name, $dir, 'File::Spec'->rel2abs ($ENV{BASE}, $top), @img)
    if ($chk && $ENV{BASE});

  return unless ($comp);

  # Mean absolute error against the reference, written to test.run/test.log
  my $log = 'FileHandle'->new (">>$top/test.run/test.log") or die ("Cannot open $top/test.run/test.log: $!");
  $log->print ("$name\n");
  for my $png (@img)
    {
      my $ref = "$top/share/doc/glgrib/samples/$name/$png";
      next unless (-f $ref);
      my @cmd = ('compare', '-metric', 'MAE', $ref, "$dir/$png", "$dir/diff_$png");
      print "@cmd\n";
      my $pid = open (my $fh, '-|') // die ("Cannot fork: $!");
      unless ($pid)
        {
          open (STDERR, '>&STDOUT');
          exec (@cmd) or die ("Cannot exec compare: $!");
        }
      local $/ = undef;
      $log->print (<$fh> // '');
      close ($fh);
      $log->print ("\n");
    }
  $log->print ("\n");
}

$| = 1;

&help () if ($ENV{HELP});

&readme () if ($ENV{README});

my $name = $ENV{NAME} || '';

my @name = $name eq 'all' ? sort keys (%test) : ($name);

my $top = &getcwd ();

# NAME=all goes on after a failure, and lists the failed tests at the end
my @failed;
for my $name (@name)
  {
    next if (eval { &runTest ($name, $top); 1 });
    chdir ($top);
    unlink ("$top/test.run/$name/share", "$top/test.run/$name/scripts");
    print STDERR $@;
    push (@failed, $name);
  }

if ($ENV{CHECK} && $ENV{BASE})
  {
    print STDERR "Tests without baseline: @nobase\n" if (@nobase);
    print STDERR map { "Differs from the baseline: $_\n" } @differ;
  }

if (@failed)
  {
    print STDERR "Failed tests: @failed\n";
    exit (1);
  }

# Writing plan (remove when the manual is complete)

Branch `manual` (worktree /home/marguina/glgrib/manual, from master c7e8a6ad). Status of each chapter:
todo / draft / done. Pictures: link the test references (`../../glgrib/samples/<test>/TEST_0000.png`)
or render new ones into `fig/` with the main tree's bin/glgrib (env -u DISPLAY, EGL, offscreen).

| Chapter | Status | Sources |
|:--|:--|:--|
| reference/options.md | done (generated) | tools/options.pl |
| user/01-getting-started | done | BUILD.md, README.md, windows, opengl |
| user/02-fields | done | fields, loading, scalar, vector, vertical, stream, particles, isofill, contour |
| user/03-palettes | done | palette |
| user/04-maps | done | lines, lines-resolution, coast-domain, landscape, earcut |
| user/05-views | done | projection, coordinates, animation |
| user/06-texts | done | string, decorations |
| user/07-observations | done | bufr, geopoints |
| user/08-interactive | done | windows, shell, perltk |
| user/09-configuration | done | fields (prefs), options, palette |
| algorithms/* | 01-08 done | the study reports |
| technical/* | todo | old TECHNICAL.md (branch technical-doc), opengl, loading, windows, tests |

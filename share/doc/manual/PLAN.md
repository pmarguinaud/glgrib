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
| user/04-maps | todo | lines, lines-resolution, coast-domain, landscape, earcut |
| user/05-views | todo | projection, coordinates, animation |
| user/06-texts | todo | string, decorations |
| user/07-observations | todo | bufr, geopoints |
| user/08-interactive | todo | windows, shell, perltk |
| user/09-configuration | todo | fields (prefs), options, palette |
| algorithms/* | todo | the study reports |
| technical/* | todo | old TECHNICAL.md (branch technical-doc), opengl, loading, windows, tests |

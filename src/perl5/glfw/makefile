# glGrib::shell and glGrib::glfw (deprecated alias), built by ExtUtils::MakeMaker;
# make -f Makefile runs every time (it does not track the headers of glgrib)

.PHONY: all install clean test

all: Makefile
	make -f Makefile

install: Makefile
	make install -f Makefile

Makefile: Makefile.PL
	perl Makefile.PL

clean: Makefile
	make clean -f Makefile
	\rm -f Makefile.old

test: Makefile
	make test -f Makefile

#!/bin/sh

srcdir=`dirname $0`
test -z "$srcdir" && srcdir=.

olddir=`pwd`
cd $srcdir

./autogen-common.sh

autoreconf --force --install || exit 1

# libtoolize writes these after the flags above. An unset deployment
# target is treated as 10.0 and the link line gains -bind_at_load.
# The -single_module probe warns on current ld; keep its result, hide the noise.
if test -f ltmain.sh; then
	sed -i.bak 's/\${MACOSX_DEPLOYMENT_TARGET-10\.0}/\${MACOSX_DEPLOYMENT_TARGET-}/g' ltmain.sh
	rm -f ltmain.sh.bak
fi
if test -f configure; then
	perl -i.bak -pe 's/-Wl,-single_module conftest\.c(?:\s+2>conftest\.err)?/-Wl,-single_module conftest.c >conftest.err 2>\&1/g' configure
	perl -i.bak -0pe 's/(if test -s conftest\.err && \$GREP single_module conftest\.err; then\n)\s*cat conftest\.err >&5/$1\t  :/g' configure
	perl -i.bak -pe 's/`-Wunused`/-Wunused/g' configure
	rm -f configure.bak
fi

cd $olddir

conf_flags="--enable-maintainer-mode"

if test x$NOCONFIGURE = x; then
  echo Running $srcdir/configure $conf_flags "$@" ...
  $srcdir/configure $conf_flags "$@" \
  && echo Now type \`make\' to compile. || exit 1
else
  echo Skipping configure process.
fi


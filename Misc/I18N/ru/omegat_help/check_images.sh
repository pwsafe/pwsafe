#!/bin/sh
REV=9569283e79
GIT_ROOT=`git rev-parse --show-toplevel`
EXT1="jpg"
EXT2="png"
#check for updated files
git diff --name-only $REV HEAD | grep -e "help/\(default\|default_wx\)/html/images/"

for SUFFIX in "" "_wx"; do
	CDIR=$GIT_ROOT/help/pwsafeRU${SUFFIX}/html/images
	DDIR=$GIT_ROOT/help/default${SUFFIX}/html/images
	#check for new files
	pushd ${DDIR} > /dev/null
	for f in `find . -type f`; do
		bf=${f%.*}
		if [ -f $f ] && ! [ -e $CDIR/${bf}.$EXT1 ] && ! [ -e $CDIR/${bf}.$EXT2 ]; then
			echo "$f is absent in translation dir ${CDIR}"
		fi
	done
	popd > /dev/null
	pushd ${CDIR} > /dev/null
	#check for old files
	for f in `find . -type f`; do
		bf=${f%.*}
		if [ -f $f ] && ! [ -e $DDIR/${bf}.$EXT1 ] && ! [ -e $DDIR/${bf}.$EXT2 ]; then
			echo "$f is absent in default dir ${DDIR}"
		fi
	done
	popd > /dev/null
done

#!/bin/sh
GIT_ROOT=`git rev-parse --show-toplevel`
HELP_PATH=${GIT_ROOT}/help/pwsafeRU
HELP_PATH_WX=${GIT_ROOT}/help/pwsafeRU_wx

# make substitutions
for f in ${HELP_PATH}/html/*.{html,js} ${HELP_PATH}/pwsafe.{hhc,hhk}; do
    sed -i -e "s/␣/\&nbsp;/g; s/→/\&rarr;/g; s/ü/\&uuml;/g; s/ß/\&szlig;/g;" "${f}"
done
for f in ${HELP_PATH}/html_wx/*.html ${HELP_PATH}/pwsafe_wx.{hhc,hhk}; do
    sed -i -e "s/␣/\&nbsp;/g;" "${f}"
done

# change encoding only for windows version
for f in ${HELP_PATH}/html/*.{html,js} ${HELP_PATH}/pwsafe.{hhc,hhk}; do
    iconv -f utf-8 -t cp1251 "${f}" -o "${f}.cp1251" && \
    sed -i -e 's/charset=UTF-8/charset=Windows-1251/' "${f}.cp1251" && \
    mv "${f}.cp1251" "${f}" || { echo "Error in ${f}"; exit 1; }
done

# fix names & paths
mv ${HELP_PATH}/html_wx/* ${HELP_PATH_WX}/html/
rmdir ${HELP_PATH}/html_wx
for ext in hhc hhk; do
    mv ${HELP_PATH}/pwsafe.${ext} ${HELP_PATH}/pwsafeRU.${ext}
    mv ${HELP_PATH}/pwsafe_wx.${ext} ${HELP_PATH_WX}/pwsafeRU.${ext}
done

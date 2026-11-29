#!/bin/sh
GIT_ROOT=`git rev-parse --show-toplevel`
#clean old files
rm -rf ./source/*
mkdir -p ./source/html ./source/html_wx
#copy files
cp $GIT_ROOT/help/default/pwsafe.{hhc,hhk} ./source/
cp $GIT_ROOT/help/default/html/* ./source/html
cp $GIT_ROOT/help/default_wx/html/* ./source/html_wx
cp $GIT_ROOT/help/default_wx/pwsafe.hhc ./source/pwsafe_wx.hhc
cp $GIT_ROOT/help/default_wx/pwsafe.hhk ./source/pwsafe_wx.hhk
chmod -X ./source/html{,_wx}/*
#apply helper patches
[ -e omegat_helper.diff ] && patch -p0 < omegat_helper.diff
[ -e omegat_helper_wx.diff ] && patch -p0 < omegat_helper_wx.diff
#update ui tmx
po2tmx --source-language=EN-US --language=RU-RU $GIT_ROOT/src/ui/Windows/I18N/pos/pwsafe_ru.po ../tm/pwsafe_ru-ui.tmx
po2tmx --source-language=EN-US --language=RU-RU $GIT_ROOT/src/ui/wxWidgets/I18N/pos/pwsafe_ru.po ../tm/pwsafe_ru_wx-ui.tmx
# update hhk
python3 ./create_index.py source/html source/pwsafe.hhk source/pwsafe.hhk --baseuri html
python3 ./create_index.py source/html_wx source/pwsafe_wx.hhk source/pwsafe_wx.hhk --baseuri html

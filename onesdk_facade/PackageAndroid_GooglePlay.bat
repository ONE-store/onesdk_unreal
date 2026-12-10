@echo off
rem Android package - Google Play only
rem   PackageAndroid_GooglePlay.bat [Development or Shipping]
call "%~dp0PackageAndroid.bat" GooglePlay %*
exit /b %ERRORLEVEL%

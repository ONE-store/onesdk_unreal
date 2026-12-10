@echo off
rem Android package - ONE store + Google Play (ONEsdk core uses the ONE store adapter first)
rem   PackageAndroid_All.bat   (test APK only - no Shipping)
call "%~dp0PackageAndroid.bat" All %*
exit /b %ERRORLEVEL%

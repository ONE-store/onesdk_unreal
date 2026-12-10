@echo off
rem Android package - ONE store only
rem   PackageAndroid_OneStore.bat [Development or Shipping]
call "%~dp0PackageAndroid.bat" OneStore %*
exit /b %ERRORLEVEL%

@echo off
rem Package an Android build for one store. See PackageForStore.ps1 for parameters.
rem   PackageForStore.bat ONEstore   "C:\Proj\MyGame.uproject" [-ClientConfig Shipping] [<extra BuildCookRun args>]
rem   PackageForStore.bat GooglePlay "C:\Proj\MyGame.uproject"
rem The arguments go to the script exactly as typed; the script takes the store and the project by position.
rem Do not rebuild them one by one with shift: cmd splits an unquoted argument at = , ; (-archivedirectory=C:\Out,
rem -device=Android@SERIAL), and shift also moves the path of this file, which the last line needs.
if "%~2"=="" (
  echo usage: %~nx0 ^<ONEstore^|GooglePlay^> ^<path\to\Project.uproject^> [options] [extra BuildCookRun args]
  exit /b 2
)
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0PackageForStore.ps1" %*
exit /b %ERRORLEVEL%

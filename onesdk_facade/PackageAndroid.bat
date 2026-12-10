@echo off
rem ============================================================================
rem  ONEsdk sample - Android package per store flavor
rem  (same as the Package buttons in Project Settings > Plugins > ONEsdk)
rem
rem    PackageAndroid.bat FLAVOR [CONFIG]
rem      FLAVOR : OneStore   - ONE store purchase and license only
rem               GooglePlay - Google Play purchase only
rem               All        - both modules (test only - ONEsdk core uses one
rem                            store adapter in a run: the ONE store one)
rem      CONFIG : Development (default) - test APK, debug signing settings
rem               Shipping - store upload AAB (OneStore or GooglePlay): the
rem               release check runs first (errors stop the build), signed
rem               with the distribution key, game data inside the bundle
rem               (stores take no OBB). All is test only - no Shipping.
rem
rem  The package name, app name, launcher icon, signing key, version code,
rem  version name and targetSdk come from the store profiles in
rem  Project Settings > Plugins > ONEsdk > Android Store Profiles (All uses the ONE
rem  store profile). The OneSdkApplyStore commandlet returns them as -ini
rem  overrides for this build only - DefaultEngine.ini is not changed. It also
rem  writes the icons to Build\Android\res, and writes into the Android section
rem  of Config\UserEngine.ini the app name and version name (spaces and Korean
rem  break on the UAT command line) and the store's signing passwords from
rem  [OneSdkSigning.<store>] (never on the command line - UAT logs it). Both
rem  are backed up to Intermediate\OneSdkStoreBackup first and restored after
rem  the build.
rem  The flavor is passed as ONESDK_FLAVOR and overrides the project setting.
rem  The Android build cache is cleared first so no Java file or object from a
rem  previous flavor is reused. Set UE_ROOT if the engine is not in the
rem  default location.
rem ============================================================================
setlocal

set "FLAVOR=%~1"
if "%FLAVOR%"=="" set "FLAVOR=All"
if /I not "%FLAVOR%"=="OneStore" if /I not "%FLAVOR%"=="GooglePlay" if /I not "%FLAVOR%"=="All" (
    echo Unknown flavor "%FLAVOR%". Use OneStore, GooglePlay or All.
    exit /b 1
)

set "CONFIG=%~2"
if "%CONFIG%"=="" set "CONFIG=Development"
if /I not "%CONFIG%"=="Development" if /I not "%CONFIG%"=="Shipping" (
    echo Unknown config "%CONFIG%". Use Development or Shipping.
    exit /b 1
)
if /I "%FLAVOR%"=="All" if /I "%CONFIG%"=="Shipping" (
    echo All is a test build - Shipping ^(store upload AAB^) is for OneStore or GooglePlay.
    exit /b 1
)

if "%UE_ROOT%"=="" set "UE_ROOT=C:\Program Files\Epic Games\UE_5.8"
set "PROJECT_DIR=%~dp0"
if "%PROJECT_DIR:~-1%"=="\" set "PROJECT_DIR=%PROJECT_DIR:~0,-1%"
set "PROJECT_NAME=OneSdkFacadeDemo"
set "PROJECT=%PROJECT_DIR%\%PROJECT_NAME%.uproject"
set "ARCHIVE=%PROJECT_DIR%\Build\Packages\%FLAVOR%-%CONFIG%"
set "STORE_ARGS_FILE=%PROJECT_DIR%\Intermediate\OneSdkStoreArgs.txt"
set "BACKUP_DIR=%PROJECT_DIR%\Intermediate\OneSdkStoreBackup"

rem Store upload AAB (Shipping) - release check, distribution signing, data inside the bundle
set CHECK_ARG=
set SHIP_ARGS=
if /I "%CONFIG%"=="Shipping" set CHECK_ARG=-Check
if /I "%CONFIG%"=="Shipping" set SHIP_ARGS=-distribution -ini:Engine:[/Script/AndroidRuntimeSettings.AndroidRuntimeSettings]:bPackageDataInsideApk=True -ini:Engine:[/Script/AndroidRuntimeSettings.AndroidRuntimeSettings]:bEnableBundle=True

echo ========================================
echo  ONEsdk Android package
echo    Flavor  : %FLAVOR%
echo    Config  : %CONFIG%
echo    Output  : %ARCHIVE%
echo ========================================

echo Cleaning Android build cache (previous flavor)...
for %%D in ("Intermediate\Android" "Intermediate\Build\Android" "Binaries\Android" "Plugins\OneSdk\Intermediate\Build\Android") do (
    if exist "%PROJECT_DIR%\%%~D" rmdir /s /q "%PROJECT_DIR%\%%~D"
)
rem BuildCookRun also builds the Win64 editor target. UBT restores the environment variables saved in a
rem reused makefile, so an editor makefile written during another flavor's build would bring back that
rem flavor's ONESDK_FLAVOR before the Android rules run. Drop it so it is recreated with this flavor.
for /d %%C in ("%PROJECT_DIR%\Intermediate\Build\Win64\x64\%PROJECT_NAME%Editor\*") do (
    if exist "%%~C\Makefile.bin" del /q "%%~C\Makefile.bin"
)

set "ONESDK_FLAVOR=%FLAVOR%"

echo Building the editor (for the OneSdkApplyStore commandlet)...
call "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" %PROJECT_NAME%Editor Win64 Development -project="%PROJECT%" -waitmutex
if errorlevel 1 (
    echo Editor build failed. Close the editor if it is running and try again.
    exit /b 1
)

echo Applying the %FLAVOR% store profile...
if exist "%STORE_ARGS_FILE%" del /q "%STORE_ARGS_FILE%"
"%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%PROJECT%" -run=OneSdkApplyStore -Store=%FLAVOR% %CHECK_ARG% -ArgsFile="%STORE_ARGS_FILE%" -unattended -nopause -nosplash -nullrhi -utf8output
if errorlevel 1 (
    call :RestoreLocalFiles
    echo Store profile or release check failed - see the LogOneSdkApplyStore lines above.
    exit /b 1
)
set STORE_ARGS=
if exist "%STORE_ARGS_FILE%" set /p STORE_ARGS=<"%STORE_ARGS_FILE%"
echo    %STORE_ARGS%

call "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun ^
    -project="%PROJECT%" ^
    -platform=Android -cookflavor=ASTC ^
    -clientconfig=%CONFIG% ^
    -build -cook -stage -pak -package ^
    -archive -archivedirectory="%ARCHIVE%" ^
    -nop4 -utf8output ^
    %STORE_ARGS% %SHIP_ARGS%
set "RESULT=%ERRORLEVEL%"
call :RestoreLocalFiles

if not "%RESULT%"=="0" (
    echo Packaging failed ^(%RESULT%^).
    exit /b %RESULT%
)
echo Done: %ARCHIVE%
endlocal
exit /b 0

rem Put Config\UserEngine.ini and the Build\Android\res icons back as they were before the commandlet
:RestoreLocalFiles
if not exist "%BACKUP_DIR%\complete" exit /b 0
if exist "%BACKUP_DIR%\Config\UserEngine.ini" (
    copy /y "%BACKUP_DIR%\Config\UserEngine.ini" "%PROJECT_DIR%\Config\UserEngine.ini" >nul
) else (
    if exist "%PROJECT_DIR%\Config\UserEngine.ini" del /q "%PROJECT_DIR%\Config\UserEngine.ini"
)
if exist "%BACKUP_DIR%\Build" xcopy /e /y /q "%BACKUP_DIR%\Build" "%PROJECT_DIR%\Build\" >nul
rmdir /s /q "%BACKUP_DIR%"
exit /b 0

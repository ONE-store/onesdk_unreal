@echo off
echo ========================================
echo Unreal Engine Project Cleanup Script
echo ========================================
echo.
echo This script will delete temporary files and folders.
echo These can be regenerated when you open the project.
echo.
echo Deleting the following directories:
echo - Binaries (compiled binaries)
echo - Intermediate (intermediate build files)
echo - Saved (logs, cache, screenshots)
echo - DerivedDataCache (derived data cache)
echo - .vs (Visual Studio cache)
echo.
echo NOTE: Build folder is PRESERVED (contains keystore and signing files)
echo.
pause
echo.

REM Delete Binaries folder
if exist "Binaries" (
    echo Deleting Binaries folder...
    rmdir /s /q "Binaries"
    echo Done.
) else (
    echo Binaries folder not found.
)

REM Delete Intermediate folder
if exist "Intermediate" (
    echo Deleting Intermediate folder...
    rmdir /s /q "Intermediate"
    echo Done.
) else (
    echo Intermediate folder not found.
)

REM Delete Saved folder
if exist "Saved" (
    echo Deleting Saved folder...
    rmdir /s /q "Saved"
    echo Done.
) else (
    echo Saved folder not found.
)

REM Delete DerivedDataCache folder
if exist "DerivedDataCache" (
    echo Deleting DerivedDataCache folder...
    rmdir /s /q "DerivedDataCache"
    echo Done.
) else (
    echo DerivedDataCache folder not found.
)

REM Delete .vs folder (Visual Studio cache)
if exist ".vs" (
    echo Deleting .vs folder...
    rmdir /s /q ".vs"
    echo Done.
) else (
    echo .vs folder not found.
)

REM Delete Plugin Binaries and Intermediate folders
echo.
echo Cleaning Plugin directories...
for /d %%D in (Plugins\*) do (
    if exist "%%D\Binaries" (
        echo Deleting %%D\Binaries...
        rmdir /s /q "%%D\Binaries"
    )
    if exist "%%D\Intermediate" (
        echo Deleting %%D\Intermediate...
        rmdir /s /q "%%D\Intermediate"
    )
)

echo.
echo ========================================
echo Cleanup completed successfully!
echo ========================================
echo.
echo You can now compress the project folder.
echo When you open the project on another PC,
echo Unreal Engine will regenerate these files.
echo.
pause


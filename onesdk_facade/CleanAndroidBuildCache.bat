@echo off
echo ========================================
echo Android Build Cache Cleaner
echo ========================================
echo.
echo This will delete the following directories:
echo   - Binaries\Android
echo   - Intermediate\Android
echo   - Intermediate\Build\Android (UBT makefile - needed after changing the OneSdk Flavor)
echo   - Saved\Cooked\Android_ASTC
echo   - Saved\StagedBuilds
echo.
echo NOTE: Build\Android will NOT be deleted
echo.
pause

echo.
echo Deleting Binaries\Android...
if exist "Binaries\Android" (
    rmdir /s /q "Binaries\Android"
    echo   [DELETED] Binaries\Android
) else (
    echo   [SKIP] Binaries\Android not found
)

echo.
echo Deleting Intermediate\Android...
if exist "Intermediate\Android" (
    rmdir /s /q "Intermediate\Android"
    echo   [DELETED] Intermediate\Android
) else (
    echo   [SKIP] Intermediate\Android not found
)

echo.
echo Deleting Intermediate\Build\Android...
if exist "Intermediate\Build\Android" (
    rmdir /s /q "Intermediate\Build\Android"
    echo   [DELETED] Intermediate\Build\Android
) else (
    echo   [SKIP] Intermediate\Build\Android not found
)

echo.
echo Deleting Saved\Cooked\Android_ASTC...
if exist "Saved\Cooked\Android_ASTC" (
    rmdir /s /q "Saved\Cooked\Android_ASTC"
    echo   [DELETED] Saved\Cooked\Android_ASTC
) else (
    echo   [SKIP] Saved\Cooked\Android_ASTC not found
)

echo.
echo Deleting Saved\StagedBuilds...
if exist "Saved\StagedBuilds" (
    rmdir /s /q "Saved\StagedBuilds"
    echo   [DELETED] Saved\StagedBuilds
) else (
    echo   [SKIP] Saved\StagedBuilds not found
)

echo.
echo ========================================
echo Android build cache cleaned successfully!
echo ========================================
echo.
pause


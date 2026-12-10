#!/bin/bash
# ============================================================================
#  iOS build cache cleaner (Mac) - the iOS counterpart of CleanAndroidBuildCache.bat
#
#    ./CleanIOSBuildCache.sh        asks before deleting
#    ./CleanIOSBuildCache.sh -y     deletes without asking
#
#  Deletes the folders an iOS build makes again:
#    Binaries/IOS, Intermediate/IOS, Intermediate/Build/IOS,
#    Intermediate/ProjectFilesIOS, Saved/Cooked/IOS, Saved/StagedBuilds/IOS
#  Build/IOS is kept: it has the app icons and the build number counter.
# ============================================================================

cd "$(dirname "$0")" || exit 1
if ! ls ./*.uproject >/dev/null 2>&1; then
	echo "No .uproject file here. Keep this script in the project folder."
	exit 1
fi

echo "========================================"
echo "iOS Build Cache Cleaner"
echo "========================================"
echo
echo "This will delete the following directories:"
echo "  - Binaries/IOS"
echo "  - Intermediate/IOS"
echo "  - Intermediate/Build/IOS"
echo "  - Intermediate/ProjectFilesIOS"
echo "  - Saved/Cooked/IOS"
echo "  - Saved/StagedBuilds/IOS"
echo
echo "NOTE: Build/IOS will NOT be deleted"
echo

if [ "$1" != "-y" ]; then
	read -r -p "Continue? [y/N] " ANSWER
	if [ "$ANSWER" != "y" ] && [ "$ANSWER" != "Y" ]; then
		echo "Cancelled."
		exit 0
	fi
fi

for DIR in Binaries/IOS Intermediate/IOS Intermediate/Build/IOS Intermediate/ProjectFilesIOS Saved/Cooked/IOS Saved/StagedBuilds/IOS; do
	if [ -d "$DIR" ]; then
		rm -rf "./$DIR"
		echo "  [DELETED] $DIR"
	else
		echo "  [SKIP] $DIR not found"
	fi
done

echo
echo "========================================"
echo "iOS build cache cleaned successfully!"
echo "========================================"

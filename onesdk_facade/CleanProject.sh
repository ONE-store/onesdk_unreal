#!/bin/bash
# ============================================================================
#  Unreal Engine project cleanup (Mac) - same as CleanProject.bat
#
#    ./CleanProject.sh        asks before deleting
#    ./CleanProject.sh -y     deletes without asking
#
#  Deletes temporary files and folders. They are made again when the project
#  is opened or built:
#    Binaries, Intermediate, Saved, DerivedDataCache, and Binaries and
#    Intermediate of each plugin
#  The Build folder is kept: it has the icons, signing files and the build
#  number counter.
# ============================================================================

cd "$(dirname "$0")" || exit 1
if ! ls ./*.uproject >/dev/null 2>&1; then
	echo "No .uproject file here. Keep this script in the project folder."
	exit 1
fi

echo "========================================"
echo "Unreal Engine Project Cleanup Script"
echo "========================================"
echo
echo "This script will delete temporary files and folders."
echo "These can be regenerated when you open the project."
echo
echo "Deleting the following directories:"
echo "- Binaries (compiled binaries)"
echo "- Intermediate (intermediate build files)"
echo "- Saved (logs, cache, screenshots)"
echo "- DerivedDataCache (derived data cache)"
echo "- Binaries and Intermediate of each plugin"
echo
echo "NOTE: Build folder is PRESERVED (icons, signing files, build number counter)"
echo

if [ "$1" != "-y" ]; then
	read -r -p "Continue? [y/N] " ANSWER
	if [ "$ANSWER" != "y" ] && [ "$ANSWER" != "Y" ]; then
		echo "Cancelled."
		exit 0
	fi
fi

for DIR in Binaries Intermediate Saved DerivedDataCache; do
	if [ -d "$DIR" ]; then
		echo "Deleting $DIR folder..."
		rm -rf "./$DIR"
		echo "Done."
	else
		echo "$DIR folder not found."
	fi
done

echo
echo "Cleaning Plugin directories..."
for PLUGIN in Plugins/*/; do
	for DIR in Binaries Intermediate; do
		if [ -d "$PLUGIN$DIR" ]; then
			echo "Deleting $PLUGIN$DIR..."
			rm -rf "./$PLUGIN$DIR"
		fi
	done
done

echo
echo "========================================"
echo "Cleanup completed successfully!"
echo "========================================"
echo
echo "You can now compress the project folder."
echo "When you open the project on another Mac,"
echo "Unreal Engine will regenerate these files."

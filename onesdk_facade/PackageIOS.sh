#!/bin/bash
# ============================================================================
#  ONEsdk sample - iOS package (App Store)
#  (same as the Build buttons in Project Settings > Plugins > ONEsdk > iOS Store Profile)
#
#    ./PackageIOS.sh [CONFIG] [RunUAT options...]
#      CONFIG : Development (default) - test app for a device, development
#               signing.
#               Shipping - App Store build: the release check runs first
#               (errors stop the build), then Xcode archives the app.
#      Options after CONFIG are passed to RunUAT as they are (e.g. -clean).
#
#  Output
#    Development : Build/Packages/AppStore-Development/
#    Shipping    : an .xcarchive in Xcode's archive library
#                  (~/Library/Developer/Xcode/Archives/<date>/). Validate and
#                  upload it from Xcode > Window > Organizer.
#
#  The bundle ID, app name, app icon, version and signing come from
#  Project Settings > Plugins > ONEsdk > iOS Store Profile. The
#  OneSdkApplyStore commandlet writes them to Config/DefaultEngine.ini and
#  Build/IOS/Resources/Assets.xcassets before the build. iOS has one store, so
#  the values stay in the project - unlike the Android stores, nothing is
#  restored after the build.
#  The build number goes up by one with every packaging
#  (Build/BatchFiles/Mac/UpdateVersionAfterBuild.sh).
#  Set UE_ROOT if the engine is not in the default location.
# ============================================================================

CONFIG="${1:-Development}"
if [ $# -gt 0 ]; then
	shift
fi
case "$CONFIG" in
	Development|Shipping) ;;
	*)
		echo "Unknown config \"$CONFIG\". Use Development or Shipping."
		exit 1
		;;
esac

UE_ROOT="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.8}"
PROJECT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_NAME="OneSdkFacadeDemo"
PROJECT="$PROJECT_DIR/$PROJECT_NAME.uproject"
ARCHIVE="$PROJECT_DIR/Build/Packages/AppStore-$CONFIG"

if [ ! -f "$UE_ROOT/Engine/Build/BatchFiles/RunUAT.sh" ]; then
	echo "Unreal Engine not found in \"$UE_ROOT\". Set UE_ROOT."
	exit 1
fi

# App Store build (Shipping) - release check, then an Xcode archive
CHECK_ARG=""
if [ "$CONFIG" = "Shipping" ]; then
	CHECK_ARG="-Check"
fi

echo "========================================"
echo " ONEsdk iOS package"
echo "   Config  : $CONFIG"
if [ "$CONFIG" = "Shipping" ]; then
	echo "   Output  : Xcode archive library (~/Library/Developer/Xcode/Archives)"
else
	echo "   Output  : $ARCHIVE"
fi
echo "========================================"

echo "Building the editor (for the OneSdkApplyStore commandlet)..."
if ! "$UE_ROOT/Engine/Build/BatchFiles/Mac/Build.sh" "${PROJECT_NAME}Editor" Mac Development -project="$PROJECT" -waitmutex; then
	echo "Editor build failed. Close the editor if it is running and try again."
	exit 1
fi

echo "Applying the iOS store profile..."
if ! "$UE_ROOT/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PROJECT" -run=OneSdkApplyStore -Store=AppStore $CHECK_ARG -unattended -nopause -nosplash -nullrhi -utf8output; then
	echo "Store profile or release check failed - see the LogOneSdkApplyStore lines above."
	exit 1
fi

if [ "$CONFIG" = "Shipping" ]; then
	"$UE_ROOT/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun \
		-project="$PROJECT" \
		-platform=IOS \
		-clientconfig=Shipping -distribution \
		-build -cook -stage -pak -package \
		-nop4 -utf8output \
		"$@"
else
	"$UE_ROOT/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun \
		-project="$PROJECT" \
		-platform=IOS \
		-clientconfig="$CONFIG" \
		-build -cook -stage -pak -package \
		-archive -archivedirectory="$ARCHIVE" \
		-nop4 -utf8output \
		"$@"
fi
RESULT=$?

if [ $RESULT -ne 0 ]; then
	echo "Packaging failed ($RESULT)."
	exit $RESULT
fi

if [ "$CONFIG" = "Shipping" ]; then
	LATEST="$(ls -dt "$HOME"/Library/Developer/Xcode/Archives/*/*.xcarchive 2>/dev/null | head -1)"
	echo "Done: ${LATEST:-see Xcode > Window > Organizer}"
	echo "Validate and upload it from Xcode > Window > Organizer."
else
	echo "Done: $ARCHIVE"
fi
exit 0

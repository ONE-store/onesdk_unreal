#!/bin/bash
# Copyright One store Co., Ltd.
#
# Build number of the packaged app. UnrealBuildTool runs this script after linking, instead of the engine's script of the same
# name (Engine/Build/BatchFiles/Mac), because the project has it.
#
#   $1  project directory
#   $2  platform being built (IOS, Mac, ...)
#   $3  engine changelist
#
# Each build of a platform increments Build/<platform>/<project>.PackageVersionCounter ("0.<count>", the engine's format) and
# rewrites Intermediate/Build/Versions.xcconfig, which the Xcode project reads for CFBundleVersion.
#
# iOS: the build number is the count alone (14, 15, ...), so the app reads "<version> (14)" - the version comes from VersionInfo in
#      DefaultEngine.ini. App Store Connect accepts at most three numbers here, and each upload of a version needs a higher one.
# Other platforms keep the engine's format: <changelist>.0.<count>.
#
# The counter files are not in the repository, so the count is per machine.

set -e

PRODUCT_DIR="$1"
PLATFORM="$2"
CHANGELIST="${3:-0}"
PRODUCT_NAME="$(basename "$PRODUCT_DIR")"

counter_file() {
	echo "$PRODUCT_DIR/Build/$1/$PRODUCT_NAME.PackageVersionCounter"
}

read_counter() {
	local FILE
	FILE="$(counter_file "$1")"
	if [ -f "$FILE" ]; then
		cat "$FILE"
	else
		echo "0.1"
	fi
}

# Count this build
CURRENT="$(read_counter "$PLATFORM")"
mkdir -p "$PRODUCT_DIR/Build/$PLATFORM"
echo "${CURRENT%%.*}.$((${CURRENT##*.} + 1))" > "$(counter_file "$PLATFORM")"

IOS_COUNTER="$(read_counter IOS)"

mkdir -p "$PRODUCT_DIR/Intermediate/Build"
{
	echo "UE_MAC_BUILD_VERSION = $CHANGELIST.$(read_counter Mac)"
	echo "UE_IOS_BUILD_VERSION = ${IOS_COUNTER##*.}"
	echo "UE_TVOS_BUILD_VERSION = $CHANGELIST.$(read_counter TVOS)"
	echo "UE_VISIONOS_BUILD_VERSION = $CHANGELIST.$(read_counter VisionOS)"
} > "$PRODUCT_DIR/Intermediate/Build/Versions.xcconfig"

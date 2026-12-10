#!/bin/bash
# Copyright One store Co., Ltd.
#
# Updates the ONEsdk iOS frameworks bundled with this plugin.
#
# Usage:   UpdateFrameworks.sh <ONEsdk iOS package folder>
# Example: UpdateFrameworks.sh ~/Downloads/onesdk-ios-1.0.1
#
# The package folder is one release of ONEsdk iOS (github.com/ONE-store/onesdk_ios) in a single folder:
# the <Name>.xcframework.zip files (the assets of the release) and BUILD_INFO.json, LICENSE.txt and NOTICE.txt
# (the files at the root of the repository, at the tag of the release).
# Only the frameworks the plugin links are copied. Each zip is checked against the sha256 in BUILD_INFO.json
# and copied unchanged, so the bundled binary is the released one.
# LICENSE.txt and NOTICE.txt of the release are copied next to the zips: ONEsdk is distributed under the
# One store SDK Service Terms of Use, and its notices go wherever the binaries go.

set -euo pipefail

# Link order: dependencies first. Keep in sync with OneSdk.Build.cs.
FRAMEWORKS=(OneSDKCore OneSDKPurchaseAPI OneSDK OneSDKPurchase)
# The SDK's license summary and third-party notice
NOTICES=(LICENSE.txt NOTICE.txt)

if [ $# -ne 1 ]; then
	echo "usage: $(basename "$0") <ONEsdk iOS package folder>" >&2
	exit 2
fi

SRC="$1"
DST="$(cd "$(dirname "$0")" && pwd)"
INFO="$SRC/BUILD_INFO.json"

if [ ! -f "$INFO" ]; then
	echo "error: $INFO not found" >&2
	exit 1
fi

field() { plutil -extract "$1" raw -o - "$INFO"; }

# Check everything before touching the plugin folder
for FILE in "${NOTICES[@]}"; do
	if [ ! -f "$SRC/$FILE" ]; then
		echo "error: $SRC/$FILE not found" >&2
		exit 1
	fi
done
for NAME in "${FRAMEWORKS[@]}"; do
	ZIP="$SRC/$NAME.xcframework.zip"
	if [ ! -f "$ZIP" ]; then
		echo "error: $ZIP not found" >&2
		exit 1
	fi
	WANT="$(field "frameworks.$NAME")"
	HAVE="$(shasum -a 256 "$ZIP" | awk '{print $1}')"
	if [ "$WANT" != "$HAVE" ]; then
		echo "error: checksum mismatch for $NAME.xcframework.zip" >&2
		echo "  BUILD_INFO.json: $WANT" >&2
		echo "  file:            $HAVE" >&2
		exit 1
	fi
done

for NAME in "${FRAMEWORKS[@]}"; do
	cp -f "$SRC/$NAME.xcframework.zip" "$DST/$NAME.xcframework.zip"
done
for FILE in "${NOTICES[@]}"; do
	cp -f "$SRC/$FILE" "$DST/$FILE"
done

# Record which release is bundled (only the frameworks copied above)
{
	echo "{"
	for KEY in channel tag sdkVersion buildTag buildCommit flavor xcode sdk; do
		echo "  \"$KEY\": \"$(field "$KEY")\","
	done
	echo "  \"frameworks\": {"
	LAST="${FRAMEWORKS[${#FRAMEWORKS[@]}-1]}"
	for NAME in "${FRAMEWORKS[@]}"; do
		COMMA=","
		[ "$NAME" = "$LAST" ] && COMMA=""
		echo "    \"$NAME\": \"$(field "frameworks.$NAME")\"$COMMA"
	done
	echo "  }"
	echo "}"
} > "$DST/BUILD_INFO.json"

echo "ONEsdk iOS $(field tag) ($(field flavor)) -> $DST"

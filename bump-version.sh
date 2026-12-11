#!/usr/bin/env bash
# Bump the library version across all three version files atomically.
# Usage: ./bump-version.sh <new-version>
# Example: ./bump-version.sh 4.1.0

set -euo pipefail

NEW="$1"

if ! [[ "$NEW" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
  echo "Error: version must be x.y.z (got '$NEW')" >&2
  exit 1
fi

OLD=$(grep -m1 '^version=' library.properties | cut -d= -f2)

echo "Bumping $OLD → $NEW"

sed -i "s/^version=.*/version=$NEW/"                           library.properties
sed -i "s/\"version\": \"$OLD\"/\"version\": \"$NEW\"/"       library.json
sed -i "s/DALLASTEMPLIBVERSION \"$OLD\"/DALLASTEMPLIBVERSION \"$NEW\"/" DallasTemperature.h

echo "Done. Files updated:"
grep -n "version" library.properties library.json DallasTemperature.h | grep "$NEW"

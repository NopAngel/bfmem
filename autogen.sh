#!/bin/sh
set -e
echo "--> Bootstrapping Better Fucking Memory Autotools Suite..."
if ! command -v autoreconf >/dev/null 2>&1; then
echo "CRITICAL: GNU Autotools (autoconf, automake) is required to build this
configuration." >&2
exit 1
fi
echo "--> Executing autoreconf system initialization..."
autoreconf --install --force --verbose
echo "--> Bootstrapping complete. You can now execute './configure && make'."

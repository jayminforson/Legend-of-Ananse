#!/bin/sh
# Fails if a staged Config/*.ini contains a token-like setting (e.g. the Android File
# Server SecurityToken the editor writes into DefaultEngine.ini). Run by the pre-commit
# hook; install with Tools/install-hooks.sh. Usage: Tools/check-config-secrets.sh [--all]

PATTERN='SecurityToken=[^[:space:]]|AndroidFileServerRuntimeSettings|ApiKey=[^[:space:]]|Password=[^[:space:]]'

if [ "$1" = "--all" ]; then
	FILES=$(git ls-files 'Config/*.ini')
	SHOW="cat"
else
	FILES=$(git diff --cached --name-only --diff-filter=ACM -- 'Config/*.ini')
	SHOW="git show :"
fi

STATUS=0
for f in $FILES; do
	if [ "$SHOW" = "cat" ]; then CONTENT=$(cat "$f"); else CONTENT=$(git show ":$f"); fi
	HITS=$(printf '%s\n' "$CONTENT" | grep -nE "$PATTERN")
	if [ -n "$HITS" ]; then
		echo "Config secret check: $f contains a token-like setting:" >&2
		printf '%s\n' "$HITS" | sed 's/=.*/=<hidden>/' >&2
		STATUS=1
	fi
done

if [ $STATUS -ne 0 ]; then
	echo "Remove those lines (usually the [/Script/AndroidFileServerEditor.AndroidFileServerRuntimeSettings] section) and commit again." >&2
fi
exit $STATUS

#!/bin/zsh
# Commit files onto branch art/act1-designs WITHOUT touching the shared checkout's working tree,
# index or current branch. Usage: commit_art.sh "message" <src> <repo/path> [<src> <repo/path> ...]
set -e
REPO="$HOME/Desktop/Legend of Ananse/legend-of-ananse"
BRANCH=art/act1-designs
cd "$REPO"
MSG="$1"; shift
export GIT_INDEX_FILE="$(mktemp -d)/index"
if git rev-parse -q --verify "refs/heads/$BRANCH" >/dev/null; then BASE=$(git rev-parse "refs/heads/$BRANCH"); else BASE=$(git rev-parse origin/main); fi
git read-tree "$BASE"
while [ $# -gt 0 ]; do
  SRC="$1"; DST="$2"; shift 2
  SHA=$(git hash-object -w --path="$DST" "$SRC")      # --path applies .gitattributes filters (LFS)
  git update-index --add --cacheinfo 100644,"$SHA","$DST"
done
TREE=$(git write-tree)
COMMIT=$(git commit-tree "$TREE" -p "$BASE" -m "$MSG")
git update-ref "refs/heads/$BRANCH" "$COMMIT"
rm -f "$GIT_INDEX_FILE"
echo "$BRANCH -> $COMMIT"

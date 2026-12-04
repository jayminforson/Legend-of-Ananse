#!/bin/sh
# Installs this repo's git hooks into .git/hooks without touching the Git LFS hooks.
set -e
ROOT=$(git rev-parse --show-toplevel)
HOOK="$ROOT/.git/hooks/pre-commit"
cat > "$HOOK" <<'HOOK'
#!/bin/sh
# Installed by Tools/install-hooks.sh
exec "$(git rev-parse --show-toplevel)/Tools/check-config-secrets.sh"
HOOK
chmod +x "$HOOK" "$ROOT/Tools/check-config-secrets.sh"
echo "Installed pre-commit hook: $HOOK"

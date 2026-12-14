#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT_DIR"

DEFAULT_PREFIX="$HOME/.local"
if [ "${EUID:-$(id -u)}" -eq 0 ]; then
    DEFAULT_PREFIX="/usr/local"
fi

PREFIX="${PREFIX:-$DEFAULT_PREFIX}"
UNINSTALL=0

print_help() {
    cat << 'EOF'
Usage:
  ./install.sh [--prefix <dir>]
  ./install.sh --uninstall [--prefix <dir>]
  ./install.sh -h | --help

Options:
  --prefix <dir>   Installation prefix (default: ~/.local, or /usr/local if root)
  --uninstall      Remove installed ntws binary and shell completions
  -h, --help       Show this help message
EOF
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --prefix)
            if [ "$#" -lt 2 ]; then
                echo "[install] Error: --prefix requires a directory argument" >&2
                exit 1
            fi
            PREFIX="$2"
            shift 2
            ;;
        --prefix=*)
            PREFIX="${1#*=}"
            shift
            ;;
        --uninstall)
            UNINSTALL=1
            shift
            ;;
        -h|--help)
            print_help
            exit 0
            ;;
        *)
            echo "[install] Error: unknown option '$1'" >&2
            print_help >&2
            exit 1
            ;;
    esac
done

BINDIR="$PREFIX/bin"
DATADIR="$PREFIX/share"
ZSH_COMP_DIR="$DATADIR/zsh/site-functions"
BASH_COMP_DIR="$DATADIR/bash-completion/completions"

if [ "$UNINSTALL" -eq 1 ]; then
    rm -f "$BINDIR/ntws" "$ZSH_COMP_DIR/_ntws" "$BASH_COMP_DIR/ntws"
    echo "[install] Uninstalled ntws from $PREFIX."
    exit 0
fi

"$ROOT_DIR/compile.sh"

install -Dm755 "$ROOT_DIR/build/ntws" "$BINDIR/ntws"
install -Dm644 "$ROOT_DIR/completions/_ntws" "$ZSH_COMP_DIR/_ntws"
install -Dm644 "$ROOT_DIR/completions/ntws.bash" "$BASH_COMP_DIR/ntws"

echo "[install] Installed binary:          $BINDIR/ntws"
echo "[install] Installed Zsh completion:  $ZSH_COMP_DIR/_ntws"
echo "[install] Installed Bash completion: $BASH_COMP_DIR/ntws"

case ":$PATH:" in
    *":$BINDIR:"*) ;;
    *)
        echo "[install] Note: $BINDIR is not in your PATH. Add it to your shell rc:"
        echo "          export PATH=\"$BINDIR:\$PATH\""
        ;;
esac

if command -v zsh >/dev/null 2>&1; then
    if ! zsh -ic 'print -rl -- $fpath' 2>/dev/null | grep -Fxq "$ZSH_COMP_DIR"; then
        echo "[install] Note: $ZSH_COMP_DIR is not in Zsh's fpath."
        echo "          Add this before 'compinit' in ~/.zshrc:"
        echo "          fpath=(\"$ZSH_COMP_DIR\" \$fpath)"
    fi
fi

#!/usr/bin/env bash
# Unified shell setup for ntws (works in both bash and zsh).
# Usage:
#   source completions/setup.sh

_ntws_is_sourced=0
if [ -n "${ZSH_VERSION:-}" ]; then
    case "${ZSH_EVAL_CONTEXT:-}" in
        *:file*) _ntws_is_sourced=1 ;;
    esac
    eval '_ntws_script_path="${(%):-%x}"'
elif [ -n "${BASH_VERSION:-}" ]; then
    if [ "${BASH_SOURCE[0]}" != "$0" ]; then
        _ntws_is_sourced=1
    fi
    _ntws_script_path="${BASH_SOURCE[0]}"
else
    _ntws_script_path="$0"
fi

_ntws_comp_dir="$(cd "$(dirname "$_ntws_script_path")" && pwd)"
_ntws_root_dir="$(cd "$_ntws_comp_dir/.." && pwd)"

if [ "$_ntws_is_sourced" -eq 0 ]; then
    echo "Run this script with 'source' to enable the 'ntws' command and tab-completion:"
    echo "  source \"$_ntws_comp_dir/setup.sh\""
    echo ""
    echo "To make it permanent, add that line to ~/.zshrc (zsh) or ~/.bashrc (bash)."
    exit 0
fi

# Add build/ to PATH (without duplicates) so 'ntws' can be run directly
case ":$PATH:" in
    *":$_ntws_root_dir/build:"*) ;;
    *) export PATH="$_ntws_root_dir/build:$PATH" ;;
esac

if [ -n "${ZSH_VERSION:-}" ]; then
    case " ${fpath[*]} " in
        *" $_ntws_comp_dir "*) ;;
        *) fpath=("$_ntws_comp_dir" $fpath) ;;
    esac
    autoload -Uz compinit
    if ! typeset -f compdef >/dev/null 2>&1; then
        compinit -u
    fi
    autoload -Uz _ntws
    compdef _ntws ntws ./build/ntws build/ntws ./run.sh run.sh
elif [ -n "${BASH_VERSION:-}" ]; then
    # shellcheck source=completions/ntws.bash
    source "$_ntws_comp_dir/ntws.bash"
fi

unset _ntws_is_sourced _ntws_script_path _ntws_comp_dir _ntws_root_dir

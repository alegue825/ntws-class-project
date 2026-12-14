#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

BIN="./build/ntws"

assert_fail() {
    local desc="$1"
    shift
    if "$@" >/dev/null 2>&1; then
        echo "[FAIL] expected failure: $desc" >&2
        exit 1
    fi
}

assert_contains() {
    local haystack="$1"
    local needle="$2"
    local desc="$3"
    case "$haystack" in
        *"$needle"*) ;;
        *)
            echo "[FAIL] $desc (expected '$needle' in '$haystack')" >&2
            exit 1
            ;;
    esac
}

# 1. Help flags
"$BIN" -h | grep -q -- "--subnet"
"$BIN" --help | grep -q -- "--trace"
"$BIN" -p --help | grep -q -- "Usage:"
./run.sh -h | grep -q -- "completions/setup.sh"

# 2. Equivalent flag combinations produce identical output
out_short="$("$BIN" -p examples/linear.net R1 192.168.2.1 -T 1)"
out_long="$("$BIN" --ping --file=examples/linear.net R1 192.168.2.1 --ttl=1)"
out_pos="$("$BIN" -p examples/linear.net R1 192.168.2.1 1)"
out_reordered="$("$BIN" -T 1 -f examples/linear.net -p R1 192.168.2.1)"
[ "$out_short" = "$out_long" ]
[ "$out_short" = "$out_pos" ]
[ "$out_short" = "$out_reordered" ]

trace_a="$("$BIN" -t examples/lpm_loop.net R1 172.16.5.42 -m 4)"
trace_b="$("$BIN" --max-ttl=4 --trace -f examples/lpm_loop.net R1 172.16.5.42)"
trace_c="$("$BIN" --trace examples/lpm_loop.net R1 172.16.5.42 4)"
[ "$trace_a" = "$trace_b" ]
[ "$trace_a" = "$trace_c" ]

# 3. Error cases: old bare words, unknown flags, conflicting/invalid options
assert_fail "old bare subcommand subnet" "$BIN" subnet 192.168.1.42/24
assert_fail "old bare subcommand ping"   "$BIN" ping examples/linear.net R1 192.168.2.1
assert_fail "unknown short flag"         "$BIN" -x
assert_fail "unknown long flag"          "$BIN" --nope
assert_fail "conflicting actions"        "$BIN" -s 192.168.1.1/24 -p examples/linear.net R1 192.168.2.1
assert_fail "ttl used with trace"        "$BIN" -t examples/linear.net R1 192.168.2.1 -T 5
assert_fail "max-ttl used with ping"     "$BIN" -p examples/linear.net R1 192.168.2.1 -m 5
assert_fail "file used with subnet"      "$BIN" -s -f examples/linear.net 192.168.1.1/24
assert_fail "duplicate ttl flag+pos"     "$BIN" -p examples/linear.net R1 192.168.2.1 -T 5 5
assert_fail "duplicate max-ttl flag+pos" "$BIN" -t examples/linear.net R1 192.168.2.1 -m 5 5
assert_fail "missing value for -f"       "$BIN" -R -f
assert_fail "missing value for -T"       "$BIN" -p examples/linear.net R1 192.168.2.1 -T
assert_fail "integer overflow ttl"       "$BIN" -p examples/linear.net R1 192.168.2.1 -T 999999999999999
assert_fail "zero ttl"                   "$BIN" -p examples/linear.net R1 192.168.2.1 -T 0

echo "[PASS] CLI flag behavior and error handling"

# 4. Bash completion functional test
bash -c '
    set -euo pipefail
    source completions/setup.sh

    # Verify ntws is now directly on PATH
    command -v ntws | grep -q "/build/ntws$"

    # Case A: top-level flags (ntws -<TAB>)
    COMP_WORDS=(ntws -)
    COMP_CWORD=1
    _ntws_complete
    joined=" ${COMPREPLY[*]} "
    [[ "$joined" == *" -s "* ]]
    [[ "$joined" == *" --subnet "* ]]
    [[ "$joined" == *" -R "* ]]
    [[ "$joined" == *" --routes "* ]]
    [[ "$joined" == *" -r "* ]]
    [[ "$joined" == *" --route "* ]]
    [[ "$joined" == *" -p "* ]]
    [[ "$joined" == *" --ping "* ]]
    [[ "$joined" == *" -t "* ]]
    [[ "$joined" == *" --trace "* ]]
    [[ "$joined" == *" -f "* ]]
    [[ "$joined" == *" --file "* ]]

    # Case B: .net file completion after -p examples/
    COMP_WORDS=(ntws -p examples/)
    COMP_CWORD=2
    _ntws_complete
    joined=" ${COMPREPLY[*]} "
    [[ "$joined" == *" examples/linear.net "* ]]
    [[ "$joined" == *" examples/lpm_loop.net "* ]]
    [[ "$joined" != *" examples/linear.expected "* ]]

    # Case C: live router completion from examples/linear.net
    COMP_WORDS=(ntws -p examples/linear.net "")
    COMP_CWORD=3
    _ntws_complete
    joined=" ${COMPREPLY[*]} "
    [[ "$joined" == *" R1 "* ]]
    [[ "$joined" == *" R2 "* ]]
    [[ "$joined" == *" R3 "* ]]

    # Case D: live IP completion from examples/linear.net
    COMP_WORDS=(ntws -p examples/linear.net R1 "")
    COMP_CWORD=4
    _ntws_complete
    joined=" ${COMPREPLY[*]} "
    [[ "$joined" == *" 192.168.2.1 "* ]]
    [[ "$joined" == *" 10.0.0.2 "* ]]

    # Case E: -f flag router completion
    COMP_WORDS=(ntws -f examples/linear.net -R R)
    COMP_CWORD=4
    _ntws_complete
    joined=" ${COMPREPLY[*]} "
    [[ "$joined" == *" R1 "* ]]
    [[ "$joined" == *" R3 "* ]]

    # Case F: --ttl option suggestions for ping
    COMP_WORDS=(ntws -p examples/linear.net R1 192.168.2.1 --t)
    COMP_CWORD=5
    _ntws_complete
    joined=" ${COMPREPLY[*]} "
    [[ "$joined" == *" --ttl "* ]]
    [[ "$joined" != *" --trace "* ]]

    # Case G: --file= completion (split "=" style)
    COMP_WORDS=(ntws -R --file = examples/)
    COMP_CWORD=4
    _ntws_complete
    joined=" ${COMPREPLY[*]} "
    [[ "$joined" == *" examples/linear.net "* ]]

    # Case H: after -f <file>, --subnet should NOT be suggested
    COMP_WORDS=(ntws -f examples/linear.net -)
    COMP_CWORD=3
    _ntws_complete
    joined=" ${COMPREPLY[*]} "
    [[ "$joined" == *" -p "* ]]
    [[ "$joined" == *" --ping "* ]]
    [[ "$joined" != *" --subnet "* ]]
'
./completions/setup.sh | grep -q "source"
echo "[PASS] Bash completion tests"

# 5. Zsh completion syntax, setup, and autoload execution test (if zsh is installed)
if command -v zsh >/dev/null 2>&1; then
    zsh -n completions/_ntws
    zsh -n completions/setup.sh
    zsh -c '
        set -euo pipefail
        source completions/setup.sh

        # Verify ntws is on PATH and compdef registered _ntws
        [[ "$(command -v ntws)" == */build/ntws ]]
        [[ "${_comps[ntws]:-}" == "_ntws" ]]
        [[ "${_comps[./run.sh]:-}" == "_ntws" ]]
        [[ "${_comps[./build/ntws]:-}" == "_ntws" ]]

        # Mock Zsh completion builtins to test autoloaded _ntws end-to-end across multiple calls
        last_tag=""
        last_items=""
        _describe() {
            if [[ "$1" == "-t" ]]; then
                last_tag="$2"
                shift 3
            else
                last_tag="$1"
                shift 1
            fi
            local arr_name="$1"
            last_items="${(j: :)${(P)arr_name}}"
        }
        _files()   { last_tag="files"; last_items="$*"; }
        _message() { last_tag="message"; last_items="$*"; }

        # Call 1 (triggers autoload of _ntws): top-level flags
        words=(ntws "-")
        CURRENT=2
        _ntws
        [[ "$last_tag" == "options" ]]
        [[ "$last_items" == *"--subnet:"* && "$last_items" == *"--ping:"* ]]

        # Call 2 (reuses loaded _ntws): .net file completion
        words=(ntws "-p" "")
        CURRENT=3
        _ntws
        [[ "$last_tag" == "files" && "$last_items" == *"*.net"* ]]

        # Call 3: live router completion from examples/linear.net
        words=(ntws "-p" "examples/linear.net" "")
        CURRENT=4
        _ntws
        [[ "$last_tag" == "routers" && "$last_items" == *"R1"* && "$last_items" == *"R3"* ]]

        # Call 4: live IP completion from examples/linear.net
        words=(ntws "-p" "examples/linear.net" "R1" "")
        CURRENT=5
        _ntws
        [[ "$last_tag" == "ips" && "$last_items" == *"192.168.2.1"* && "$last_items" == *"10.0.0.2"* ]]

        # Call 5: after -f <file>, --subnet should not be offered
        words=(ntws "-f" "examples/linear.net" "-")
        CURRENT=4
        _ntws
        [[ "$last_tag" == "options" && "$last_items" == *"--ping:"* && "$last_items" != *"--subnet:"* ]]
    '
    echo "[PASS] Zsh completion tests"
fi

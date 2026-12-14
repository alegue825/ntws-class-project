#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN="$ROOT_DIR/build/ntws"

print_help() {
    cat << 'EOF'
ntws - IPv4 Network Simulator

Usage:
  ./run.sh -h | --help
  ./run.sh -s | --subnet <ip/prefix>
  ./run.sh -R | --routes [-f <file.net>] [<file.net>] <router>
  ./run.sh -r | --route  [-f <file.net>] [<file.net>] <router> <dest_ip>
  ./run.sh -p | --ping   [-f <file.net>] [<file.net>] <src_router> <dest_ip> [ttl | -T <ttl>]
  ./run.sh -t | --trace  [-f <file.net>] [<file.net>] <src_router> <dest_ip> [max_ttl | -m <max_ttl>]

Action flags (choose one):
  -s, --subnet   Calculate CIDR network, subnet mask, broadcast, usable host
                 range, IPv4 class (A-E), and multicast status.
  -R, --routes   Display the routing table of <router> from topology <file.net>.
  -r, --route    Find the matching route for <dest_ip> on <router> using
                 Longest-Prefix-Match (LPM).
  -p, --ping     Simulate recursive TTL packet forwarding from <src_router> to
                 <dest_ip> (default ttl: 64).
  -t, --trace    Emulate traceroute from <src_router> to <dest_ip> by probing
                 TTL = 1..max_ttl (default max_ttl: 30).
  -h, --help     Show this help message.

Option flags:
  -f, --file <file.net>  Specify topology file explicitly.
  -T, --ttl <N>          Initial TTL for -p/--ping.
  -m, --max-ttl <N>      Maximum TTL for -t/--trace.

Shell autocompletion (bash & zsh):
  source completions/setup.sh
  ntws -<TAB>

Examples:
  ./run.sh -s 192.168.1.42/24
  ./run.sh -R examples/linear.net R1
  ./run.sh -r examples/linear.net R1 192.168.2.50
  ./run.sh -p examples/linear.net R1 192.168.2.1
  ./run.sh -p examples/linear.net R1 192.168.2.1 -T 1
  ./run.sh -t examples/linear.net R1 192.168.2.1
  ./run.sh -t examples/lpm_loop.net R1 172.16.5.42 -m 4
EOF
}

if [ "$#" -eq 0 ] || [ "$1" = "--help" ] || [ "$1" = "-h" ]; then
    print_help
    exit 0
fi

if [ ! -x "$BIN" ]; then
    echo "[run] Binary not found; running compile.sh first..." >&2
    "$ROOT_DIR/compile.sh" >&2
fi

exec "$BIN" "$@"

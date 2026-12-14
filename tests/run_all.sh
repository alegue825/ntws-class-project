#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

CXX="${CXX:-g++}"
CXXFLAGS="-std=c++17 -Wall -Wextra -Wpedantic -O2 -Isrc"

echo "=== 1. Building project ==="
./compile.sh
./run.sh --help > /dev/null

echo ""
echo "=== 2. Running unit tests ==="
"$CXX" $CXXFLAGS tests/test_net.cpp \
    src/Net/ipv4.cpp src/Net/cidr.cpp \
    -o build/tests/test_net
./build/tests/test_net

"$CXX" $CXXFLAGS tests/test_routing.cpp \
    src/Net/ipv4.cpp src/Net/cidr.cpp \
    src/Routing/table.cpp \
    -o build/tests/test_routing
./build/tests/test_routing

"$CXX" $CXXFLAGS tests/test_topology.cpp \
    src/Net/ipv4.cpp src/Net/cidr.cpp \
    src/Routing/table.cpp \
    src/Topology/sim.cpp src/Topology/parser.cpp \
    -o build/tests/test_topology
./build/tests/test_topology

echo ""
echo "=== 3. Running end-to-end example tests ==="

check_example() {
    local name="$1"
    local expected="examples/${name}.expected"
    local actual="build/tests/${name}.actual"

    if diff -u "$expected" "$actual"; then
        echo "[PASS] example: $name"
    else
        echo "[FAIL] example: $name" >&2
        exit 1
    fi
}

{
    ./build/ntws -s 192.168.1.42/24
    ./build/ntws --subnet 224.0.0.1/28
    ./build/ntws --subnet=8.8.8.8/32
} > build/tests/subnet.actual
check_example "subnet"

{
    ./build/ntws -R examples/linear.net R1
    ./build/ntws -r examples/linear.net R1 192.168.2.50
    ./build/ntws -p examples/linear.net R1 192.168.2.1
    ./build/ntws --ping -f examples/linear.net R1 192.168.2.50
    ./build/ntws -p examples/linear.net R1 192.168.2.1 -T 1
    ./build/ntws -p examples/linear.net R1 8.8.8.8
    ./build/ntws -t examples/linear.net R1 192.168.2.1
} > build/tests/linear.actual
check_example "linear"

{
    ./build/ntws --route examples/lpm_loop.net R1 172.16.5.42
    ./build/ntws -r examples/lpm_loop.net R1 172.16.9.1
    ./build/ntws -r -f examples/lpm_loop.net R1 8.8.8.8
    ./build/ntws -p examples/lpm_loop.net R1 172.16.5.42 --ttl=4
    ./build/ntws -t examples/lpm_loop.net R1 172.16.5.42 -m 4
} > build/tests/lpm_loop.actual
check_example "lpm_loop"

echo ""
echo "=== 4. Running CLI flag & shell completion tests ==="
bash tests/test_cli.sh

echo ""
echo "All unit, end-to-end, CLI, and completion tests passed!"

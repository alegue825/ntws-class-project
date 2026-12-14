#include <cassert>
#include <iostream>

#include "Net/cidr.hpp"
#include "Net/ipv4.hpp"
#include "Routing/table.hpp"

using namespace std;

void test_empty_and_no_match() {
	RoutingTable table;
	LookupResult r1 = longest_prefix_match(table, parse_ipv4("192.168.1.1"));
	assert(!r1.found);

	add_route(table, parse_cidr("192.168.1.0/24"), parse_ipv4("0.0.0.0"), "eth0", true);
	LookupResult r2 = longest_prefix_match(table, parse_ipv4("10.0.0.1"));
	assert(!r2.found);
}

void test_longest_prefix_match() {
	RoutingTable table;

	// Agregados deliberadamente fuera de orden para verificar que la longitud de prefijo siempre gana
	add_route(table, parse_cidr("10.1.0.0/16"),   parse_ipv4("10.0.0.2"), "eth1", false);
	add_route(table, parse_cidr("0.0.0.0/0"),     parse_ipv4("10.0.0.1"), "eth0", false);
	add_route(table, parse_cidr("10.1.2.5/32"),   parse_ipv4("10.0.0.4"), "eth3", false);
	add_route(table, parse_cidr("10.0.0.0/8"),    parse_ipv4("10.0.0.1"), "eth0", false);
	add_route(table, parse_cidr("10.1.2.99/24"),  parse_ipv4("10.0.0.3"), "eth2", false);

	// Recurre a la ruta por defecto /0
	LookupResult res0 = longest_prefix_match(table, parse_ipv4("8.8.8.8"));
	assert(res0.found);
	assert(cidr_to_string(res0.route.destination) == "0.0.0.0/0");
	assert(res0.route.out_iface == "eth0");

	// Coincide con /8
	LookupResult res8 = longest_prefix_match(table, parse_ipv4("10.9.9.9"));
	assert(res8.found);
	assert(cidr_to_string(res8.route.destination) == "10.0.0.0/8");

	// Coincide con /16
	LookupResult res16 = longest_prefix_match(table, parse_ipv4("10.1.9.9"));
	assert(res16.found);
	assert(cidr_to_string(res16.route.destination) == "10.1.0.0/16");
	assert(res16.route.out_iface == "eth1");

	// Coincide con /24 (y comprueba que 10.1.2.99/24 se normalizó a 10.1.2.0/24)
	LookupResult res24 = longest_prefix_match(table, parse_ipv4("10.1.2.42"));
	assert(res24.found);
	assert(cidr_to_string(res24.route.destination) == "10.1.2.0/24");
	assert(res24.route.out_iface == "eth2");

	// Coincide con ruta de host /32
	LookupResult res32 = longest_prefix_match(table, parse_ipv4("10.1.2.5"));
	assert(res32.found);
	assert(cidr_to_string(res32.route.destination) == "10.1.2.5/32");
	assert(res32.route.out_iface == "eth3");
}

void test_connected_vs_static_and_formatting() {
	RoutingTable table;
	add_route(table, parse_cidr("192.168.1.0/24"), parse_ipv4("10.0.0.2"), "eth1", false);
	add_route(table, parse_cidr("192.168.1.0/24"), parse_ipv4("0.0.0.0"),  "eth0", true);

	LookupResult res = longest_prefix_match(table, parse_ipv4("192.168.1.50"));
	assert(res.found);
	assert(res.route.is_connected);
	assert(res.route.out_iface == "eth0");
	assert(route_to_string(res.route) == "192.168.1.0/24 -> direct via eth0 (connected)");
}

int main() {
	test_empty_and_no_match();
	test_longest_prefix_match();
	test_connected_vs_static_and_formatting();
	cout << "[PASS] test_routing\n";
	return 0;
}

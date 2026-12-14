#include <cassert>
#include <iostream>
#include <stdexcept>
#include <string>

#include "Net/cidr.hpp"
#include "Net/ipv4.hpp"

using namespace std;

bool is_valid_ipv4(string text) {
	try {
		parse_ipv4(text);
		return true;
	} catch (const runtime_error&) {
		return false;
	}
}

bool is_valid_cidr(string text) {
	try {
		parse_cidr(text);
		return true;
	} catch (const runtime_error&) {
		return false;
	}
}

void test_ipv4() {
	IPv4 ip = parse_ipv4("192.168.1.42");
	assert(get_octet(ip, 0) == 192);
	assert(get_octet(ip, 1) == 168);
	assert(get_octet(ip, 2) == 1);
	assert(get_octet(ip, 3) == 42);
	assert(ip_to_string(ip) == "192.168.1.42");

	assert(parse_ipv4("0.0.0.0").value == 0);
	assert(parse_ipv4("255.255.255.255").value == 0xFFFFFFFF);

	// IPs inválidas
	assert(!is_valid_ipv4(""));
	assert(!is_valid_ipv4("1.2.3"));
	assert(!is_valid_ipv4("1.2.3.4.5"));
	assert(!is_valid_ipv4("256.0.0.1"));
	assert(!is_valid_ipv4("192.168.01.1"));
	assert(!is_valid_ipv4("192.168.-1.1"));
	assert(!is_valid_ipv4("192.168.1."));
	assert(!is_valid_ipv4("abc.def.ghi.jkl"));

	// Clases y multicast
	assert(ip_class(parse_ipv4("10.0.0.1")) == 'A');
	assert(ip_class(parse_ipv4("172.16.0.1")) == 'B');
	assert(ip_class(parse_ipv4("192.168.1.1")) == 'C');
	assert(ip_class(parse_ipv4("224.0.0.1")) == 'D');
	assert(ip_class(parse_ipv4("240.0.0.1")) == 'E');

	assert(is_multicast(parse_ipv4("224.0.0.1")));
	assert(is_multicast(parse_ipv4("239.255.255.255")));
	assert(!is_multicast(parse_ipv4("223.255.255.255")));
	assert(!is_multicast(parse_ipv4("240.0.0.0")));
}

void test_cidr() {
	// /24 estándar
	CIDR c24 = parse_cidr("192.168.1.42/24");
	assert(ip_to_string(subnet_mask(c24.prefix)) == "255.255.255.0");
	assert(ip_to_string(network_address(c24)) == "192.168.1.0");
	assert(ip_to_string(broadcast_address(c24)) == "192.168.1.255");
	assert(ip_to_string(first_host(c24)) == "192.168.1.1");
	assert(ip_to_string(last_host(c24)) == "192.168.1.254");
	assert(usable_hosts(c24) == 254);
	assert(ip_in_cidr(c24, parse_ipv4("192.168.1.100")));
	assert(!ip_in_cidr(c24, parse_ipv4("192.168.2.1")));

	// Punto a punto /30
	CIDR c30 = parse_cidr("10.0.0.5/30");
	assert(ip_to_string(network_address(c30)) == "10.0.0.4");
	assert(ip_to_string(broadcast_address(c30)) == "10.0.0.7");
	assert(ip_to_string(first_host(c30)) == "10.0.0.5");
	assert(ip_to_string(last_host(c30)) == "10.0.0.6");
	assert(usable_hosts(c30) == 2);

	// Caso borde: /32
	CIDR c32 = parse_cidr("8.8.8.8/32");
	assert(ip_to_string(subnet_mask(32)) == "255.255.255.255");
	assert(ip_to_string(first_host(c32)) == "8.8.8.8");
	assert(ip_to_string(last_host(c32)) == "8.8.8.8");
	assert(usable_hosts(c32) == 1);
	assert(ip_in_cidr(c32, parse_ipv4("8.8.8.8")));
	assert(!ip_in_cidr(c32, parse_ipv4("8.8.8.9")));

	// Caso borde: /0 (ruta por defecto)
	CIDR c0 = parse_cidr("0.0.0.0/0");
	assert(ip_to_string(subnet_mask(0)) == "0.0.0.0");
	assert(ip_to_string(broadcast_address(c0)) == "255.255.255.255");
	assert(usable_hosts(c0) == 4294967294LL);
	assert(ip_in_cidr(c0, parse_ipv4("1.2.3.4")));

	// CIDRs inválidos
	assert(!is_valid_cidr("10.0.0.1"));
	assert(!is_valid_cidr("10.0.0.1/33"));
	assert(!is_valid_cidr("10.0.0.1/-1"));
	assert(!is_valid_cidr("10.0.0.1/"));
	assert(!is_valid_cidr("10.0.0.1/08"));
	assert(!is_valid_cidr("10.0.0.1/24/1"));
}

int main() {
	test_ipv4();
	test_cidr();
	cout << "[PASS] test_net\n";
	return 0;
}

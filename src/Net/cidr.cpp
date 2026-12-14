#include "Net/cidr.hpp"

#include <stdexcept>

using namespace std;

static void check_prefix(int prefix) {
	if (prefix < 0 || prefix > 32) {
		throw runtime_error("CIDR prefix must be between 0 and 32");
	}
}

static int parse_prefix(string part, string full_text) {
	if (part.empty() || part.size() > 2) {
		throw runtime_error("Invalid CIDR prefix: " + full_text);
	}
	if (part.size() > 1 && part[0] == '0') {
		throw runtime_error("Invalid CIDR prefix (leading zero): " + full_text);
	}

	int num = 0;
	for (char ch : part) {
		if (ch < '0' || ch > '9') {
			throw runtime_error("Invalid CIDR prefix: " + full_text);
		}
		num = num * 10 + (ch - '0');
	}

	check_prefix(num);
	return num;
}

CIDR make_cidr(IPv4 ip, int prefix) {
	check_prefix(prefix);
	return CIDR{ip, prefix};
}

CIDR parse_cidr(string text) {
	int slash_pos = -1;
	for (size_t i = 0; i < text.size(); ++i) {
		if (text[i] == '/') {
			if (slash_pos != -1) {
				throw runtime_error("Invalid CIDR (multiple '/'): " + text);
			}
			slash_pos = (int)i;
		}
	}

	if (slash_pos == -1) {
		throw runtime_error("Invalid CIDR (missing '/'): " + text);
	}

	string ip_part = text.substr(0, slash_pos);
	string prefix_part = text.substr(slash_pos + 1);

	IPv4 ip = parse_ipv4(ip_part);
	int prefix = parse_prefix(prefix_part, text);
	return CIDR{ip, prefix};
}

string cidr_to_string(CIDR c) {
	return ip_to_string(c.ip) + "/" + to_string(c.prefix);
}

IPv4 subnet_mask(int prefix) {
	check_prefix(prefix);
	if (prefix == 0) {
		// Caso especial: desplazar un entero de 32 bits por 32 no está permitido en C++
		return IPv4{0};
	}
	// Empezar con 32 1s y desplazar (32 - prefix) 0s desde la derecha
	unsigned int all_ones = 0xFFFFFFFF;
	return IPv4{all_ones << (32 - prefix)};
}

IPv4 network_address(CIDR c) {
	IPv4 mask = subnet_mask(c.prefix);
	return IPv4{c.ip.value & mask.value};
}

IPv4 broadcast_address(CIDR c) {
	IPv4 net = network_address(c);
	IPv4 mask = subnet_mask(c.prefix);
	return IPv4{net.value | (~mask.value)};
}

IPv4 first_host(CIDR c) {
	IPv4 net = network_address(c);
	if (c.prefix >= 31) {
		return net;
	}
	return IPv4{net.value + 1};
}

IPv4 last_host(CIDR c) {
	IPv4 bcast = broadcast_address(c);
	if (c.prefix >= 31) {
		return bcast;
	}
	return IPv4{bcast.value - 1};
}

long long usable_hosts(CIDR c) {
	check_prefix(c.prefix);
	if (c.prefix == 32) {
		return 1; // Dirección de un unico host
	}
	if (c.prefix == 31) {
		return 0; // Solo red + broadcast (2 - 2 = 0)
	}
	// Uso long long porque 2^32 un int se desbordaria
	long long total = 1LL << (32 - c.prefix);
	return total - 2;
}

bool ip_in_cidr(CIDR c, IPv4 ip) {
	IPv4 mask = subnet_mask(c.prefix);
	return (ip.value & mask.value) == (c.ip.value & mask.value);
}

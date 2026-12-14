#pragma once

#include <string>

#include "Net/ipv4.hpp"

struct CIDR {
	IPv4 ip;
	int prefix;
};

CIDR make_cidr(IPv4 ip, int prefix);
CIDR parse_cidr(std::string text);
std::string cidr_to_string(CIDR c);

IPv4 subnet_mask(int prefix);
IPv4 network_address(CIDR c);
IPv4 broadcast_address(CIDR c);

IPv4 first_host(CIDR c);
IPv4 last_host(CIDR c);
long long usable_hosts(CIDR c);

bool ip_in_cidr(CIDR c, IPv4 ip);

#pragma once

#include <string>

struct IPv4 {
	unsigned int value;
};

IPv4 make_ipv4(int a, int b, int c, int d);
int get_octet(IPv4 ip, int index);

IPv4 parse_ipv4(std::string text);
std::string ip_to_string(IPv4 ip);

char ip_class(IPv4 ip);
bool is_multicast(IPv4 ip);

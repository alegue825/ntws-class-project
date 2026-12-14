#pragma once

#include <string>
#include <vector>

#include "Net/cidr.hpp"
#include "Net/ipv4.hpp"

struct RouteEntry {
	CIDR destination;
	IPv4 next_hop;
	std::string out_iface;
	bool is_connected;
};

struct RoutingTable {
	std::vector<RouteEntry> routes;
};

struct LookupResult {
	bool found;
	RouteEntry route;
};

void add_route(RoutingTable& table, CIDR dest, IPv4 next_hop,
			   std::string out_iface, bool is_connected);

LookupResult longest_prefix_match(const RoutingTable& table, IPv4 dest_ip);

std::string route_to_string(RouteEntry r);
std::string routing_table_to_string(const RoutingTable& table);

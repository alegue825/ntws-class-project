#pragma once

#include <string>
#include <vector>

#include "Net/cidr.hpp"
#include "Net/ipv4.hpp"
#include "Routing/table.hpp"

struct Interface {
	std::string name;
	CIDR address;
};

struct Link {
	std::string router_a;
	std::string iface_a;
	std::string router_b;
	std::string iface_b;
	int latency_ms;
};

struct Router {
	std::string name;
	std::vector<Interface> interfaces;
	RoutingTable table;
};

struct Topology {
	std::vector<Router> routers;
	std::vector<Link> links;
};

enum ForwardStatus {
	STATUS_REACHED,
	STATUS_TTL_EXCEEDED,
	STATUS_NO_ROUTE,
	STATUS_UNREACHABLE
};

struct Hop {
	std::string router_name;
	IPv4 ip;
	int cumulative_latency_ms;
};

struct ForwardResult {
	ForwardStatus status;
	std::string last_router;
	int remaining_ttl;
	int total_latency_ms;
	std::vector<Hop> hops;
	std::string detail;
};

struct TraceStep {
	int hop_number;
	ForwardStatus status;
	std::string router_name;
	IPv4 ip;
	int latency_ms;
	std::string detail;
};

int find_router_index(const Topology& topo, std::string name);
int find_interface_index(const Router& router, std::string iface_name);
bool router_owns_ip(const Router& router, IPv4 ip);

ForwardResult simulate_ping(const Topology& topo, std::string src_router,
							IPv4 dest_ip, int ttl);

std::vector<TraceStep> simulate_trace(const Topology& topo, std::string src_router,
									  IPv4 dest_ip, int max_ttl);

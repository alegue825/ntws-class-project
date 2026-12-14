#include "Routing/table.hpp"

using namespace std;

void add_route(RoutingTable& table, CIDR dest, IPv4 next_hop,
			   string out_iface, bool is_connected) {
	// Guarda la dirección de red normalizada (192.168.1.5/24 -> 192.168.1.0/24)
	CIDR normalized = make_cidr(network_address(dest), dest.prefix);
	RouteEntry entry = {normalized, next_hop, out_iface, is_connected};
	table.routes.push_back(entry);
}

LookupResult longest_prefix_match(const RoutingTable& table, IPv4 dest_ip) {
	int best_index = -1;
	int best_prefix = -1;

	for (size_t i = 0; i < table.routes.size(); ++i) {
		RouteEntry current = table.routes[i];

		if (ip_in_cidr(current.destination, dest_ip)) {
			bool is_longer = current.destination.prefix > best_prefix;
			bool same_prefix_prefer_connected =
				(best_index != -1) &&
				(current.destination.prefix == best_prefix) &&
				current.is_connected &&
				!table.routes[best_index].is_connected;

			if (is_longer || same_prefix_prefer_connected) {
				best_prefix = current.destination.prefix;
				best_index = (int)i;
			}
		}
	}

	if (best_index == -1) {
		RouteEntry empty = {CIDR{IPv4{0}, 0}, IPv4{0}, "", false};
		return LookupResult{false, empty};
	}

	return LookupResult{true, table.routes[best_index]};
}

string route_to_string(RouteEntry r) {
	if (r.is_connected) {
		return cidr_to_string(r.destination) + " -> direct via " +
			   r.out_iface + " (connected)";
	}
	return cidr_to_string(r.destination) + " -> " +
		   ip_to_string(r.next_hop) + " via " + r.out_iface + " (static)";
}

string routing_table_to_string(const RoutingTable& table) {
	if (table.routes.empty()) {
		return "(empty routing table)\n";
	}

	string out = "";
	for (size_t i = 0; i < table.routes.size(); ++i) {
		out += route_to_string(table.routes[i]) + "\n";
	}
	return out;
}

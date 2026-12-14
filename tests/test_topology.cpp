#include <cassert>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "Net/ipv4.hpp"
#include "Topology/parser.hpp"
#include "Topology/sim.hpp"

using namespace std;

bool parses_ok(string text) {
	try {
		parse_topology_text(text);
		return true;
	} catch (const runtime_error&) {
		return false;
	}
}

void test_linear_topology() {
	string net_text =
		"# 3-router linear topology\n"
		"router R1\n"
		"router R2\n"
		"router R3\n"
		"\n"
		"iface R1 eth0 192.168.1.1/24\n"
		"iface R1 eth1 10.0.0.1/30\n"
		"iface R2 eth0 10.0.0.2/30\n"
		"iface R2 eth1 10.0.0.5/30\n"
		"iface R3 eth0 10.0.0.6/30\n"
		"iface R3 eth1 192.168.2.1/24\n"
		"\n"
		"link R1:eth1 R2:eth0 5\n"
		"link R2:eth1 R3:eth0 10\n"
		"\n"
		"route R1 192.168.2.0/24 10.0.0.2 eth1\n"
		"route R2 192.168.1.0/24 10.0.0.1 eth0\n"
		"route R2 192.168.2.0/24 10.0.0.6 eth1\n"
		"route R3 192.168.1.0/24 10.0.0.5 eth0\n";

	Topology topo = parse_topology_text(net_text);
	assert(topo.routers.size() == 3);
	assert(topo.links.size() == 2);

	// Ping a sí mismo
	ForwardResult self_ping = simulate_ping(topo, "R1", parse_ipv4("192.168.1.1"), 64);
	assert(self_ping.status == STATUS_REACHED);
	assert(self_ping.hops.size() == 0);
	assert(self_ping.total_latency_ms == 0);

	// Ping a vecino directo a través del enlace
	ForwardResult peer_ping = simulate_ping(topo, "R1", parse_ipv4("10.0.0.2"), 64);
	assert(peer_ping.status == STATUS_REACHED);
	assert(peer_ping.hops.size() == 1);
	assert(peer_ping.total_latency_ms == 5);

	// Ping a interfaz de router remoto (R1 -> R2 -> R3)
	ForwardResult remote_ping = simulate_ping(topo, "R1", parse_ipv4("192.168.2.1"), 64);
	assert(remote_ping.status == STATUS_REACHED);
	assert(remote_ping.hops.size() == 2);
	assert(remote_ping.remaining_ttl == 62);
	assert(remote_ping.total_latency_ms == 15);

	// Ping a host en LAN remota (192.168.2.50 detrás de R3)
	ForwardResult lan_ping = simulate_ping(topo, "R1", parse_ipv4("192.168.2.50"), 64);
	assert(lan_ping.status == STATUS_REACHED);
	assert(lan_ping.hops.size() == 2);
	assert(lan_ping.total_latency_ms == 15);

	// Ping con TTL demasiado bajo (ttl=1 expira en R2)
	ForwardResult low_ttl = simulate_ping(topo, "R1", parse_ipv4("192.168.2.1"), 1);
	assert(low_ttl.status == STATUS_TTL_EXCEEDED);
	assert(low_ttl.last_router == "R2");
	assert(low_ttl.hops.size() == 1);

	// Ping sin ruta coincidente
	ForwardResult no_route = simulate_ping(topo, "R1", parse_ipv4("8.8.8.8"), 64);
	assert(no_route.status == STATUS_NO_ROUTE);
	assert(no_route.last_router == "R1");

	// Traceroute R1 -> 192.168.2.1
	vector<TraceStep> trace = simulate_trace(topo, "R1", parse_ipv4("192.168.2.1"), 30);
	assert(trace.size() == 2);
	assert(trace[0].hop_number == 1);
	assert(trace[0].router_name == "R2");
	assert(ip_to_string(trace[0].ip) == "10.0.0.2");
	assert(trace[0].latency_ms == 5);
	assert(trace[0].status == STATUS_TTL_EXCEEDED);

	assert(trace[1].hop_number == 2);
	assert(trace[1].router_name == "R3");
	assert(ip_to_string(trace[1].ip) == "10.0.0.6");
	assert(trace[1].latency_ms == 15);
	assert(trace[1].status == STATUS_REACHED);
}

void test_routing_loop_caught_by_ttl() {
	string loop_net =
		"router R1\n"
		"router R2\n"
		"iface R1 eth0 10.0.0.1/30\n"
		"iface R2 eth0 10.0.0.2/30\n"
		"link R1:eth0 R2:eth0 2\n"
		"route R1 172.16.0.0/16 10.0.0.2 eth0\n"
		"route R2 172.16.0.0/16 10.0.0.1 eth0\n";

	Topology topo = parse_topology_text(loop_net);
	ForwardResult res = simulate_ping(topo, "R1", parse_ipv4("172.16.0.5"), 5);
	assert(res.status == STATUS_TTL_EXCEEDED);
	assert(res.hops.size() == 5);
	assert(res.total_latency_ms == 10);
}

void test_parser_errors() {
	// Directiva desconocida
	assert(!parses_ok("switch S1\n"));

	// Router duplicado
	assert(!parses_ok("router R1\nrouter R1\n"));

	// Interfaz en un router desconocido
	assert(!parses_ok("iface R1 eth0 10.0.0.1/24\n"));

	// Enlace entre subredes diferentes
	assert(!parses_ok(
		"router R1\n"
		"router R2\n"
		"iface R1 eth0 10.0.0.1/30\n"
		"iface R2 eth0 192.168.1.2/24\n"
		"link R1:eth0 R2:eth0 5\n"
	));

	// Ruta que referencia una interfaz saliente desconocida
	assert(!parses_ok(
		"router R1\n"
		"iface R1 eth0 10.0.0.1/30\n"
		"route R1 0.0.0.0/0 10.0.0.2 eth9\n"
	));
}

int main() {
	test_linear_topology();
	test_routing_loop_caught_by_ttl();
	test_parser_errors();
	cout << "[PASS] test_topology\n";
	return 0;
}

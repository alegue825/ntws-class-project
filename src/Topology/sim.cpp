#include "Topology/sim.hpp"

#include <stdexcept>

using namespace std;

struct Neighbor {
	bool found;
	string router_name;
	string iface_name;
	IPv4 iface_ip;
	int latency_ms;
};

int find_router_index(const Topology& topo, string name) {
	for (size_t i = 0; i < topo.routers.size(); ++i) {
		if (topo.routers[i].name == name) {
			return (int)i;
		}
	}
	return -1;
}

int find_interface_index(const Router& router, string iface_name) {
	for (size_t i = 0; i < router.interfaces.size(); ++i) {
		if (router.interfaces[i].name == iface_name) {
			return (int)i;
		}
	}
	return -1;
}

bool router_owns_ip(const Router& router, IPv4 ip) {
	for (size_t i = 0; i < router.interfaces.size(); ++i) {
		if (router.interfaces[i].address.ip.value == ip.value) {
			return true;
		}
	}
	return false;
}

// Encuentra el router y la interfaz conectados al otro extremo de (router_name:iface_name)
static Neighbor find_neighbor(const Topology& topo, string router_name, string iface_name) {
	for (size_t i = 0; i < topo.links.size(); ++i) {
		Link link = topo.links[i];
		string other_router = "";
		string other_iface = "";

		if (link.router_a == router_name && link.iface_a == iface_name) {
			other_router = link.router_b;
			other_iface = link.iface_b;
		} else if (link.router_b == router_name && link.iface_b == iface_name) {
			other_router = link.router_a;
			other_iface = link.iface_a;
		} else {
			continue;
		}

		int r_idx = find_router_index(topo, other_router);
		int i_idx = find_interface_index(topo.routers[r_idx], other_iface);
		IPv4 peer_ip = topo.routers[r_idx].interfaces[i_idx].address.ip;

		return Neighbor{true, other_router, other_iface, peer_ip, link.latency_ms};
	}

	return Neighbor{false, "", "", IPv4{0}, 0};
}

// Reenvio recursivo de paquetes con control de TTL
static ForwardResult forward_recursive(const Topology& topo,
									   string current_name,
									   IPv4 dest_ip,
									   int ttl,
									   int total_latency_ms,
									   vector<Hop>& hops) {
	int r_idx = find_router_index(topo, current_name);
	const Router& current = topo.routers[r_idx];

	// Caso base 1: la IP de destino pertenece directamente a este router
	if (router_owns_ip(current, dest_ip)) {
		return ForwardResult{
			STATUS_REACHED, current.name, ttl, total_latency_ms, hops,
			"Reached router " + current.name
		};
	}

	// Buscar destino usando LPM
	LookupResult lookup = longest_prefix_match(current.table, dest_ip);

	// Caso base 2: no hay ruta que coincida
	if (!lookup.found) {
		return ForwardResult{
			STATUS_NO_ROUTE, current.name, ttl, total_latency_ms, hops,
			"No route to host at " + current.name
		};
	}

	RouteEntry route = lookup.route;
	Neighbor peer = find_neighbor(topo, current.name, route.out_iface);

	// Caso base 3: subred directamente conectada
	if (route.is_connected) {
		if (!peer.found) {
			// Interfaz LAN local (no conectada a otro router): host alcanzado en la LAN
			return ForwardResult{
				STATUS_REACHED, current.name, ttl, total_latency_ms, hops,
				"Reached local subnet on " + current.name + ":" + route.out_iface
			};
		}

		// Enlace conectado a un router vecino: solo alcanzable si dest_ip es ese vecino
		if (peer.iface_ip.value != dest_ip.value) {
			return ForwardResult{
				STATUS_UNREACHABLE, current.name, ttl, total_latency_ms, hops,
				"Host not found on link " + current.name + ":" + route.out_iface
			};
		}

		if (ttl <= 0) {
			return ForwardResult{
				STATUS_TTL_EXCEEDED, current.name, 0, total_latency_ms, hops,
				"TTL exceeded at " + current.name
			};
		}

		int next_latency = total_latency_ms + peer.latency_ms;
		hops.push_back(Hop{peer.router_name, peer.iface_ip, next_latency});
		return forward_recursive(topo, peer.router_name, dest_ip, ttl - 1, next_latency, hops);
	}

	// Ruta estatica: el paquete debe reenviarse a next_hop
	// Caso base 4: el TTL se agoto antes de reenviar
	if (ttl <= 0) {
		return ForwardResult{
			STATUS_TTL_EXCEEDED, current.name, 0, total_latency_ms, hops,
			"TTL exceeded at " + current.name
		};
	}

	if (!peer.found) {
		return ForwardResult{
			STATUS_UNREACHABLE, current.name, ttl, total_latency_ms, hops,
			"No link connected to " + current.name + ":" + route.out_iface
		};
	}

	if (peer.iface_ip.value != route.next_hop.value) {
		return ForwardResult{
			STATUS_UNREACHABLE, current.name, ttl, total_latency_ms, hops,
			"Next-hop " + ip_to_string(route.next_hop) +
			" does not match neighbor " + ip_to_string(peer.iface_ip) +
			" on " + current.name + ":" + route.out_iface
		};
	}

	// Paso recursivo: decrementar TTL, acumular latencia y continuar en el router vecino
	int next_latency = total_latency_ms + peer.latency_ms;
	hops.push_back(Hop{peer.router_name, peer.iface_ip, next_latency});
	return forward_recursive(topo, peer.router_name, dest_ip, ttl - 1, next_latency, hops);
}

ForwardResult simulate_ping(const Topology& topo, string src_router,
							IPv4 dest_ip, int ttl) {
	if (find_router_index(topo, src_router) == -1) {
		throw runtime_error("Unknown source router: " + src_router);
	}
	if (ttl < 1) {
		throw runtime_error("TTL must be at least 1");
	}

	vector<Hop> hops;
	return forward_recursive(topo, src_router, dest_ip, ttl, 0, hops);
}

vector<TraceStep> simulate_trace(const Topology& topo, string src_router,
								 IPv4 dest_ip, int max_ttl) {
	if (find_router_index(topo, src_router) == -1) {
		throw runtime_error("Unknown source router: " + src_router);
	}
	if (max_ttl < 1) {
		throw runtime_error("max_ttl must be at least 1");
	}

	vector<TraceStep> steps;

	for (int probe_ttl = 1; probe_ttl <= max_ttl; ++probe_ttl) {
		ForwardResult res = simulate_ping(topo, src_router, dest_ip, probe_ttl);

		if (res.hops.empty()) {
			// El destino es local a src_router o, falló inmediatamente en src_router
			steps.push_back(TraceStep{
				0, res.status, src_router, dest_ip, 0, res.detail
			});
			break;
		}

		Hop last_hop = res.hops[res.hops.size() - 1];
		steps.push_back(TraceStep{
			probe_ttl, res.status, last_hop.router_name,
			last_hop.ip, last_hop.cumulative_latency_ms, res.detail
		});

		// Se detiene la traza una vez que alcanzamos el destino o encontramos un error distinto a TTL excedido
		if (res.status != STATUS_TTL_EXCEEDED) {
			break;
		}
	}

	return steps;
}

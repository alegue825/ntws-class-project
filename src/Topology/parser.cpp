#include "Topology/parser.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>

using namespace std;

// Elimina todo desde '#' hasta el final de la linea
static string strip_comment(string line) {
	for (size_t i = 0; i < line.size(); ++i) {
		if (line[i] == '#') {
			return line.substr(0, i);
		}
	}
	return line;
}

// Divide una linea por espacios en blanco en tokens
static vector<string> split_tokens(string line) {
	vector<string> tokens;
	istringstream iss(line);
	string tok;
	while (iss >> tok) {
		tokens.push_back(tok);
	}
	return tokens;
}

// Analiza "R1:eth0" en router_out = "R1" e iface_out = "eth0"
static void parse_endpoint(string token, int line_num,
						   string& router_out, string& iface_out) {
	int colon_pos = -1;
	for (size_t i = 0; i < token.size(); ++i) {
		if (token[i] == ':') {
			if (colon_pos != -1) {
				throw runtime_error("Line " + to_string(line_num) +
									": invalid endpoint '" + token + "'");
			}
			colon_pos = (int)i;
		}
	}

	if (colon_pos <= 0 || colon_pos == (int)token.size() - 1) {
		throw runtime_error("Line " + to_string(line_num) +
							": expected <router>:<iface>, got '" + token + "'");
	}

	router_out = token.substr(0, colon_pos);
	iface_out = token.substr(colon_pos + 1);
}

static int parse_non_negative_int(string token, int line_num) {
	if (token.empty()) {
		throw runtime_error("Line " + to_string(line_num) + ": invalid integer");
	}
	int num = 0;
	for (char ch : token) {
		if (ch < '0' || ch > '9') {
			throw runtime_error("Line " + to_string(line_num) +
								": invalid latency '" + token + "'");
		}
		num = num * 10 + (ch - '0');
	}
	return num;
}

static bool interface_is_linked(const Topology& topo, string router_name, string iface_name) {
	for (size_t i = 0; i < topo.links.size(); ++i) {
		Link l = topo.links[i];
		if ((l.router_a == router_name && l.iface_a == iface_name) ||
			(l.router_b == router_name && l.iface_b == iface_name)) {
			return true;
		}
	}
	return false;
}

Topology parse_topology_text(string content) {
	Topology topo;
	istringstream stream(content);
	string raw_line;
	int line_num = 0;

	while (getline(stream, raw_line)) {
		++line_num;
		string clean = strip_comment(raw_line);
		vector<string> tokens = split_tokens(clean);

		if (tokens.empty()) {
			continue;
		}

		string keyword = tokens[0];

		try {
			if (keyword == "router") {
				if (tokens.size() != 2) {
					throw runtime_error("expected: router <name>");
				}
				string name = tokens[1];
				if (find_router_index(topo, name) != -1) {
					throw runtime_error("duplicate router '" + name + "'");
				}
				Router r;
				r.name = name;
				topo.routers.push_back(r);

			} else if (keyword == "iface") {
				if (tokens.size() != 4) {
					throw runtime_error("expected: iface <router> <iface_name> <ip/prefix>");
				}
				string r_name = tokens[1];
				string i_name = tokens[2];
				CIDR addr = parse_cidr(tokens[3]);

				int r_idx = find_router_index(topo, r_name);
				if (r_idx == -1) {
					throw runtime_error("unknown router '" + r_name + "'");
				}
				if (find_interface_index(topo.routers[r_idx], i_name) != -1) {
					throw runtime_error("duplicate interface '" + i_name + "' on router '" + r_name + "'");
				}

				topo.routers[r_idx].interfaces.push_back(Interface{i_name, addr});
				// Agrega automaticamente la ruta de subred directamente conectada
				add_route(topo.routers[r_idx].table, addr, IPv4{0}, i_name, true);

			} else if (keyword == "link") {
				if (tokens.size() != 3 && tokens.size() != 4) {
					throw runtime_error("expected: link <routerA>:<ifaceA> <routerB>:<ifaceB> [latency_ms]");
				}

				string r_a, i_a, r_b, i_b;
				parse_endpoint(tokens[1], line_num, r_a, i_a);
				parse_endpoint(tokens[2], line_num, r_b, i_b);

				int latency = 1;
				if (tokens.size() == 4) {
					latency = parse_non_negative_int(tokens[3], line_num);
				}

				int idx_a = find_router_index(topo, r_a);
				int idx_b = find_router_index(topo, r_b);
				if (idx_a == -1) throw runtime_error("unknown router '" + r_a + "'");
				if (idx_b == -1) throw runtime_error("unknown router '" + r_b + "'");

				int if_a = find_interface_index(topo.routers[idx_a], i_a);
				int if_b = find_interface_index(topo.routers[idx_b], i_b);
				if (if_a == -1) throw runtime_error("unknown interface '" + i_a + "' on router '" + r_a + "'");
				if (if_b == -1) throw runtime_error("unknown interface '" + i_b + "' on router '" + r_b + "'");

				if (r_a == r_b && i_a == i_b) {
					throw runtime_error("cannot link an interface to itself");
				}
				if (interface_is_linked(topo, r_a, i_a)) {
					throw runtime_error("interface '" + r_a + ":" + i_a + "' is already linked");
				}
				if (interface_is_linked(topo, r_b, i_b)) {
					throw runtime_error("interface '" + r_b + ":" + i_b + "' is already linked");
				}

				CIDR cidr_a = topo.routers[idx_a].interfaces[if_a].address;
				CIDR cidr_b = topo.routers[idx_b].interfaces[if_b].address;
				if (cidr_a.prefix != cidr_b.prefix ||
					network_address(cidr_a).value != network_address(cidr_b).value) {
					throw runtime_error("linked interfaces '" + tokens[1] + "' and '" +
										tokens[2] + "' are not in the same subnet");
				}
				if (cidr_a.ip.value == cidr_b.ip.value) {
					throw runtime_error("linked interfaces '" + tokens[1] + "' and '" +
										tokens[2] + "' share the same IP address");
				}

				topo.links.push_back(Link{r_a, i_a, r_b, i_b, latency});

			} else if (keyword == "route") {
				if (tokens.size() != 5) {
					throw runtime_error("expected: route <router> <dest_cidr> <next_hop_ip> <out_iface>");
				}
				string r_name = tokens[1];
				CIDR dest = parse_cidr(tokens[2]);
				IPv4 next_hop = parse_ipv4(tokens[3]);
				string out_iface = tokens[4];

				int r_idx = find_router_index(topo, r_name);
				if (r_idx == -1) {
					throw runtime_error("unknown router '" + r_name + "'");
				}
				if (find_interface_index(topo.routers[r_idx], out_iface) == -1) {
					throw runtime_error("unknown outgoing interface '" + out_iface +
										"' on router '" + r_name + "'");
				}

				add_route(topo.routers[r_idx].table, dest, next_hop, out_iface, false);

			} else {
				throw runtime_error("unknown directive '" + keyword + "'");
			}
		} catch (const runtime_error& e) {
			string msg = e.what();
			// Evitamos duplicar "Line X:" si parse_endpoint/parse_non_negative_int ya lo agrego
			if (msg.rfind("Line ", 0) == 0) {
				throw;
			}
			throw runtime_error("Line " + to_string(line_num) + ": " + msg);
		}
	}

	return topo;
}

Topology parse_topology_file(string filename) {
	ifstream file(filename);
	if (!file.is_open()) {
		throw runtime_error("Cannot open topology file: " + filename);
	}

	ostringstream buffer;
	buffer << file.rdbuf();
	return parse_topology_text(buffer.str());
}

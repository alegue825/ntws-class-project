#include <climits>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "Net/cidr.hpp"
#include "Net/ipv4.hpp"
#include "Routing/table.hpp"
#include "Topology/parser.hpp"
#include "Topology/sim.hpp"

using namespace std;

enum Action {
	ACTION_NONE,
	ACTION_HELP,
	ACTION_SUBNET,
	ACTION_ROUTES,
	ACTION_ROUTE,
	ACTION_PING,
	ACTION_TRACE
};

struct CliOptions {
	Action action;
	string file_path;
	int ttl;
	int max_ttl;
	vector<string> args;
};

// Mensaje hecho por Gemini Neon, porque no iba hacer cada flag individualmente

void print_usage() {
	cout
		<< "ntws - IPv4 Network Simulator\n"
		<< "\n"
		<< "Usage:\n"
		<< "  ntws -h | --help\n"
		<< "  ntws -s | --subnet <ip/prefix>\n"
		<< "  ntws -R | --routes [-f <file.net>] [<file.net>] <router>\n"
		<< "  ntws -r | --route  [-f <file.net>] [<file.net>] <router> <dest_ip>\n"
		<< "  ntws -p | --ping   [-f <file.net>] [<file.net>] <src_router> <dest_ip> [ttl | -T <ttl>]\n"
		<< "  ntws -t | --trace  [-f <file.net>] [<file.net>] <src_router> <dest_ip> [max_ttl | -m <max_ttl>]\n"
		<< "\n"
		<< "Action flags (choose one):\n"
		<< "  -s, --subnet     Calculate CIDR network, mask, broadcast, host range, class, multicast\n"
		<< "  -R, --routes     Display the routing table of <router> from <file.net>\n"
		<< "  -r, --route      Find matching route for <dest_ip> on <router> (LPM)\n"
		<< "  -p, --ping       Simulate recursive TTL packet forwarding (default ttl: 64)\n"
		<< "  -t, --trace      Emulate traceroute probing TTL = 1..max_ttl (default max_ttl: 30)\n"
		<< "  -h, --help       Show this help message\n"
		<< "\n"
		<< "Option flags:\n"
		<< "  -f, --file <file.net>    Specify topology file explicitly\n"
		<< "  -T, --ttl <N>            Initial TTL for -p/--ping\n"
		<< "  -m, --max-ttl <N>        Maximum TTL for -t/--trace\n";
}

int parse_positive_int(string text, string label) {
	if (text.empty()) {
		throw runtime_error("Invalid " + label + ": " + text);
	}
	int num = 0;
	for (char ch : text) {
		if (ch < '0' || ch > '9') {
			throw runtime_error("Invalid " + label + ": " + text);
		}
		int digit = ch - '0';
		if (num > (INT_MAX - digit) / 10) {
			throw runtime_error(label + " is too large: " + text);
		}
		num = num * 10 + digit;
	}
	if (num < 1) {
		throw runtime_error(label + " must be >= 1");
	}
	return num;
}

// De aqui en adelante, se definen todos losm posibles errores comunes de mal uso

static void set_action(CliOptions& opts, Action next_action) {
	if (opts.action != ACTION_NONE) {
		throw runtime_error("Multiple action flags specified; choose only one (use --help)");
	}
	opts.action = next_action;
}

static CliOptions parse_cli(int argc, char* argv[]) {
	CliOptions opts;
	opts.action = ACTION_NONE;
	opts.file_path = "";
	opts.ttl = -1;
	opts.max_ttl = -1;

	if (argc < 2) {
		opts.action = ACTION_HELP;
		return opts;
	}

	bool options_ended = false;
	for (int i = 1; i < argc; ++i) {
		string arg = argv[i];

		if (!options_ended && arg == "--") {
			options_ended = true;
			continue;
		}

		if (!options_ended && arg.size() >= 2 && arg[0] == '-') {
			string flag = arg;
			string inline_val = "";
			bool has_inline_val = false;

			if (arg.rfind("--", 0) == 0) {
				size_t eq_pos = arg.find('=');
				if (eq_pos != string::npos) {
					flag = arg.substr(0, eq_pos);
					inline_val = arg.substr(eq_pos + 1);
					has_inline_val = true;
				}
			}

			if (flag == "-h" || flag == "--help") {
				if (has_inline_val) {
					throw runtime_error(flag + " does not take a value");
				}
				opts.action = ACTION_HELP;
				return opts;
			} else if (flag == "-s" || flag == "--subnet") {
				set_action(opts, ACTION_SUBNET);
				if (has_inline_val) {
					if (inline_val.empty()) {
						throw runtime_error("Missing value for " + flag);
					}
					opts.args.push_back(inline_val);
				}
			} else if (flag == "-R" || flag == "--routes") {
				if (has_inline_val) {
					throw runtime_error(flag + " does not take an inline value");
				}
				set_action(opts, ACTION_ROUTES);
			} else if (flag == "-r" || flag == "--route") {
				if (has_inline_val) {
					throw runtime_error(flag + " does not take an inline value");
				}
				set_action(opts, ACTION_ROUTE);
			} else if (flag == "-p" || flag == "--ping") {
				if (has_inline_val) {
					throw runtime_error(flag + " does not take an inline value");
				}
				set_action(opts, ACTION_PING);
			} else if (flag == "-t" || flag == "--trace") {
				if (has_inline_val) {
					throw runtime_error(flag + " does not take an inline value");
				}
				set_action(opts, ACTION_TRACE);
			} else if (flag == "-f" || flag == "--file") {
				if (!opts.file_path.empty()) {
					throw runtime_error("Topology file specified more than once");
				}
				if (has_inline_val) {
					if (inline_val.empty()) {
						throw runtime_error("Missing value for " + flag);
					}
					opts.file_path = inline_val;
				} else {
					if (i + 1 >= argc) {
						throw runtime_error("Missing value for " + flag);
					}
					opts.file_path = argv[++i];
				}
			} else if (flag == "-T" || flag == "--ttl") {
				if (opts.ttl != -1) {
					throw runtime_error("TTL specified more than once");
				}
				string val = "";
				if (has_inline_val) {
					val = inline_val;
				} else {
					if (i + 1 >= argc) {
						throw runtime_error("Missing value for " + flag);
					}
					val = argv[++i];
				}
				opts.ttl = parse_positive_int(val, "ttl");
			} else if (flag == "-m" || flag == "--max-ttl") {
				if (opts.max_ttl != -1) {
					throw runtime_error("max_ttl specified more than once");
				}
				string val = "";
				if (has_inline_val) {
					val = inline_val;
				} else {
					if (i + 1 >= argc) {
						throw runtime_error("Missing value for " + flag);
					}
					val = argv[++i];
				}
				opts.max_ttl = parse_positive_int(val, "max_ttl");
			} else {
				throw runtime_error("Unknown option: " + arg + " (use --help for usage)");
			}
		} else {
			opts.args.push_back(arg);
		}
	}

	if (opts.action == ACTION_NONE) {
		throw runtime_error(
			"Missing action flag (use -s/--subnet, -R/--routes, -r/--route, -p/--ping, -t/--trace, or --help)");
	}

	return opts;
}

static bool extract_topology_args(const CliOptions& opts,
								  string& file_out,
								  vector<string>& rest_out) {
	if (!opts.file_path.empty()) {
		file_out = opts.file_path;
		rest_out = opts.args;
		return true;
	}
	if (opts.args.empty()) {
		return false;
	}
	file_out = opts.args[0];
	rest_out.clear();
	for (size_t i = 1; i < opts.args.size(); ++i) {
		rest_out.push_back(opts.args[i]);
	}
	return true;
}

int cmd_subnet(const CliOptions& opts) {
	if (!opts.file_path.empty()) {
		throw runtime_error("-f/--file cannot be used with -s/--subnet");
	}
	if (opts.ttl != -1 || opts.max_ttl != -1) {
		throw runtime_error("-T/--ttl and -m/--max-ttl cannot be used with -s/--subnet");
	}
	if (opts.args.size() != 1) {
		cerr << "Usage: ntws -s <ip/prefix>\n";
		return 1;
	}

	CIDR c = parse_cidr(opts.args[0]);
	IPv4 net = network_address(c);
	IPv4 mask = subnet_mask(c.prefix);
	IPv4 bcast = broadcast_address(c);

	cout << "Input:      " << cidr_to_string(c) << "\n"
		 << "Network:    " << ip_to_string(net) << "/" << c.prefix << "\n"
		 << "Mask:       " << ip_to_string(mask) << "\n"
		 << "Broadcast:  " << ip_to_string(bcast) << "\n"
		 << "Host Range: " << ip_to_string(first_host(c)) << " - "
						   << ip_to_string(last_host(c)) << "\n"
		 << "Usable:     " << usable_hosts(c) << "\n"
		 << "Class:      " << ip_class(c.ip) << "\n"
		 << "Multicast:  " << (is_multicast(c.ip) ? "true" : "false") << "\n";
	return 0;
}

int cmd_routes(const CliOptions& opts) {
	if (opts.ttl != -1 || opts.max_ttl != -1) {
		throw runtime_error("-T/--ttl and -m/--max-ttl cannot be used with -R/--routes");
	}

	string file_path;
	vector<string> rest;
	if (!extract_topology_args(opts, file_path, rest) || rest.size() != 1) {
		cerr << "Usage: ntws -R <file.net> <router>\n";
		return 1;
	}

	Topology topo = parse_topology_file(file_path);
	string router_name = rest[0];
	int idx = find_router_index(topo, router_name);
	if (idx == -1) {
		throw runtime_error("Unknown router: " + router_name);
	}

	cout << "Routing table for " << router_name << ":\n"
		 << routing_table_to_string(topo.routers[idx].table);
	return 0;
}

int cmd_route(const CliOptions& opts) {
	if (opts.ttl != -1 || opts.max_ttl != -1) {
		throw runtime_error("-T/--ttl and -m/--max-ttl cannot be used with -r/--route");
	}

	string file_path;
	vector<string> rest;
	if (!extract_topology_args(opts, file_path, rest) || rest.size() != 2) {
		cerr << "Usage: ntws -r <file.net> <router> <dest_ip>\n";
		return 1;
	}

	Topology topo = parse_topology_file(file_path);
	string router_name = rest[0];
	IPv4 dest_ip = parse_ipv4(rest[1]);

	int idx = find_router_index(topo, router_name);
	if (idx == -1) {
		throw runtime_error("Unknown router: " + router_name);
	}

	LookupResult res = longest_prefix_match(topo.routers[idx].table, dest_ip);
	if (!res.found) {
		cout << "No route to " << ip_to_string(dest_ip) << " from " << router_name << "\n";
		return 0;
	}

	cout << "Match for " << ip_to_string(dest_ip) << " on " << router_name << ":\n"
		 << "  " << route_to_string(res.route) << "\n";
	return 0;
}

int cmd_ping(const CliOptions& opts) {
	if (opts.max_ttl != -1) {
		throw runtime_error("-m/--max-ttl can only be used with -t/--trace");
	}

	string file_path;
	vector<string> rest;
	if (!extract_topology_args(opts, file_path, rest) ||
		(rest.size() != 2 && rest.size() != 3)) {
		cerr << "Usage: ntws -p <file.net> <src_router> <dest_ip> [ttl | -T <ttl>]\n";
		return 1;
	}

	Topology topo = parse_topology_file(file_path);
	string src_router = rest[0];
	IPv4 dest_ip = parse_ipv4(rest[1]);

	int ttl = 64;
	if (rest.size() == 3) {
		if (opts.ttl != -1) {
			throw runtime_error("TTL specified both via flag and positional argument");
		}
		ttl = parse_positive_int(rest[2], "ttl");
	} else if (opts.ttl != -1) {
		ttl = opts.ttl;
	}

	ForwardResult res = simulate_ping(topo, src_router, dest_ip, ttl);

	cout << "PING " << ip_to_string(dest_ip) << " from " << src_router
		 << " (ttl=" << ttl << "):\n";

	if (res.status == STATUS_REACHED) {
		cout << "Reply from " << ip_to_string(dest_ip)
			 << ": hops=" << res.hops.size()
			 << " ttl=" << res.remaining_ttl
			 << " time=" << res.total_latency_ms << "ms"
			 << " (" << res.detail << ")\n";
	} else if (res.status == STATUS_TTL_EXCEEDED) {
		cout << "TTL exceeded at " << res.last_router
			 << " after " << res.hops.size() << " hop(s)"
			 << " (time=" << res.total_latency_ms << "ms)\n";
	} else {
		cout << "Destination unreachable: " << res.detail << "\n";
	}

	return 0;
}

int cmd_trace(const CliOptions& opts) {
	if (opts.ttl != -1) {
		throw runtime_error("-T/--ttl can only be used with -p/--ping");
	}

	string file_path;
	vector<string> rest;
	if (!extract_topology_args(opts, file_path, rest) ||
		(rest.size() != 2 && rest.size() != 3)) {
		cerr << "Usage: ntws -t <file.net> <src_router> <dest_ip> [max_ttl | -m <max_ttl>]\n";
		return 1;
	}

	Topology topo = parse_topology_file(file_path);
	string src_router = rest[0];
	IPv4 dest_ip = parse_ipv4(rest[1]);

	int max_ttl = 30;
	if (rest.size() == 3) {
		if (opts.max_ttl != -1) {
			throw runtime_error("max_ttl specified both via flag and positional argument");
		}
		max_ttl = parse_positive_int(rest[2], "max_ttl");
	} else if (opts.max_ttl != -1) {
		max_ttl = opts.max_ttl;
	}

	vector<TraceStep> steps = simulate_trace(topo, src_router, dest_ip, max_ttl);

	cout << "TRACEROUTE to " << ip_to_string(dest_ip) << " from " << src_router
		 << " (max_ttl=" << max_ttl << "):\n";

	for (size_t i = 0; i < steps.size(); ++i) {
		TraceStep s = steps[i];
		cout << "  " << s.hop_number << "  "
			 << s.router_name << " (" << ip_to_string(s.ip) << ")  "
			 << s.latency_ms << " ms";

		if (s.status == STATUS_REACHED) {
			cout << "  [reached]";
		} else if (s.status == STATUS_NO_ROUTE || s.status == STATUS_UNREACHABLE) {
			cout << "  [unreachable: " << s.detail << "]";
		}
		cout << "\n";
	}

	return 0;
}

// Que la funcion main sea tan pequeña, es hasta cómico

int main(int argc, char* argv[]) {
	try {
		CliOptions opts = parse_cli(argc, argv);

		if (opts.action == ACTION_HELP) {
			print_usage();
			return 0;
		}
		if (opts.action == ACTION_SUBNET) return cmd_subnet(opts);
		if (opts.action == ACTION_ROUTES) return cmd_routes(opts);
		if (opts.action == ACTION_ROUTE)  return cmd_route(opts);
		if (opts.action == ACTION_PING)   return cmd_ping(opts);
		if (opts.action == ACTION_TRACE)  return cmd_trace(opts);

		print_usage();
		return 1;
	} catch (const runtime_error& e) {
		cerr << "Error: " << e.what() << "\n";
		return 1;
	}
}

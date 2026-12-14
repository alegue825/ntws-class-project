#include "Net/ipv4.hpp"

#include <stdexcept>
#include <vector>

using namespace std;

// Convierte una cadena como "192" en un entero (0..255)
static int parse_octet(string part, string full_text) {
	if (part.empty() || part.size() > 3) {
		throw runtime_error("Invalid IPv4 address: " + full_text);
	}

	// Rechaza 0s a la izquierda como "01" (excepto 0 en si)
	if (part.size() > 1 && part[0] == '0') {
		throw runtime_error("Invalid IPv4 address (leading zero): " + full_text);
	}

	int num = 0;
	for (char ch : part) {
		if (ch < '0' || ch > '9') {
			throw runtime_error("Invalid IPv4 address: " + full_text);
		}
		num = num * 10 + (ch - '0');
	}

	if (num < 0 || num > 255) {
		throw runtime_error("IPv4 octet out of range (0..255): " + full_text);
	}
	return num;
}

IPv4 make_ipv4(int a, int b, int c, int d) {
	if (a < 0 || a > 255 || b < 0 || b > 255 ||
		c < 0 || c > 255 || d < 0 || d > 255) {
		throw runtime_error("IPv4 octets must be between 0 and 255");
	}

	// Empaquetamos los 4 octetos (8 bits cada uno) en un único unsigned int de 32 bits:
	// [ a (bits 31..24) | b (23..16) | c (15..8) | d (7..0) ]
	unsigned int raw = ((unsigned int)a << 24) |
					   ((unsigned int)b << 16) |
					   ((unsigned int)c << 8)  |
					   ((unsigned int)d);
	return IPv4{raw};
}

int get_octet(IPv4 ip, int index) {
	if (index < 0 || index > 3) {
		throw runtime_error("Octet index must be between 0 and 3");
	}
	int shift = (3 - index) * 8;
	return (int)((ip.value >> shift) & 255);
}

IPv4 parse_ipv4(string text) {
	vector<string> parts;
	string current = "";

	for (char ch : text) {
		if (ch == '.') {
			parts.push_back(current);
			current = "";
		} else {
			current += ch;
		}
	}
	parts.push_back(current);

	if (parts.size() != 4) {
		throw runtime_error("Invalid IPv4 address (must have 4 octets): " + text);
	}

	int a = parse_octet(parts[0], text);
	int b = parse_octet(parts[1], text);
	int c = parse_octet(parts[2], text);
	int d = parse_octet(parts[3], text);
	return make_ipv4(a, b, c, d);
}

string ip_to_string(IPv4 ip) {
	return to_string(get_octet(ip, 0)) + "." +
		   to_string(get_octet(ip, 1)) + "." +
		   to_string(get_octet(ip, 2)) + "." +
		   to_string(get_octet(ip, 3));
}

char ip_class(IPv4 ip) {
	int first = get_octet(ip, 0);
	if (first <= 127) return 'A';
	if (first <= 191) return 'B';
	if (first <= 223) return 'C';
	if (first <= 239) return 'D';
	return 'E';
}

// Me gusta el multicast como concepto, de hecho, fue mi pregunta hacia Vint Cerf cuando su Q&A

bool is_multicast(IPv4 ip) {
	return ip_class(ip) == 'D'; // 224.0.0.0 - 239.255.255.255
}

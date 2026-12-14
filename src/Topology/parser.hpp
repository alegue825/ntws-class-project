#pragma once

#include <string>

#include "Topology/sim.hpp"

Topology parse_topology_text(std::string content);
Topology parse_topology_file(std::string filename);

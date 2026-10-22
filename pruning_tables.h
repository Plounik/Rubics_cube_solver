#pragma once
#include <cstddef>

bool load_phase_one_pruner_table();
bool load_phase_two_pruner_tables();
int phase_one_distance(std::size_t index);
int phase_two_edge_mid_distance(std::size_t index);
int phase_two_corner_mid_distance(std::size_t index);
int phase_two_corner_edge_distance(std::size_t index);

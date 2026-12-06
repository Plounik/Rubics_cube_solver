#pragma once

#include <cstddef>
#include <cstdint>
#include <array>
#include <vector>

namespace cube_symmetry
{
    constexpr int symmetry_count = 16;

    // [symmetry][old number] gives the new slot or piece number.
    // The corner and edge tables can be used for both slots and piece labels.
    extern const uint8_t face_symmetry[symmetry_count][6];
    extern const uint8_t corner_symmetry[symmetry_count][8];
    extern const uint8_t edge_symmetry[symmetry_count][12];

    // Face order is U, F, R, D, B, L, matching main.cpp.
    constexpr int face_corners[6][4] = {
        {0, 1, 2, 3}, {0, 4, 5, 1}, {0, 3, 7, 4},
        {4, 7, 6, 5}, {3, 2, 6, 7}, {1, 5, 6, 2}};
    constexpr int face_edges[6][4] = {
        {0, 1, 2, 3}, {0, 4, 8, 5}, {3, 7, 11, 4},
        {8, 11, 10, 9}, {2, 6, 10, 7}, {1, 5, 9, 6}};

    uint64_t unpack(int index, int count);
    int pack(uint64_t pos, int count);
    uint64_t expand_corner(uint64_t pos);
    uint64_t compact_corner(uint64_t pos);

    // Convert the eight phase-two outer edges between local 3-bit IDs and cube slots.
    // Expansion fills the four middle slots with solved edges.
    uint64_t expand_edge(uint64_t pos);
    uint64_t compact_edge(uint64_t pos);

    // Returns the transformed corner index, or -1 for an invalid symmetry.
    int get_index_from_corner(uint64_t corner, int symmetry);
    int get_index_from_edge(uint64_t edge, int symmetry);
    // Returns the transformed middle-slice index from a phase-two edge position.
    int get_index_from_mid(uint64_t edge, int symmetry);
    // Returns the first symmetry yielding the smallest outer-edge index.
    int get_best_edge_symmetry(uint64_t edge);
    // Returns indices for edge-middle, corner-middle and corner-edge, in that order.
    std::array<std::size_t, 3> symmetry_phase_2(uint64_t corner, uint64_t edge);
    // Same mapping for positions already converted to permutation indices.
    std::array<std::size_t, 3> symmetry_phase_2_indices(int corner, int edge, int middle);
    constexpr std::array<std::size_t, 3> phase_two_table_sizes = {
        2768 * 24, 2768 * 24, 2768 * 40320};
    void initialize();

    // Positions use the same five-bit slots as main.cpp.
    // Pass nullptr to skip corners or edges. Returns false if both are nullptr,
    // the pointers are the same, or the symmetry index is invalid.
    bool transform(uint64_t *corner, uint64_t *edge, int symmetry);

    bool build_symmetry_maps();
    bool add_symmetry_class(int coordinate, const int transformed[symmetry_count],
                            std::vector<uint16_t> &class_id, std::vector<uint8_t> &symmetry,
                            std::size_t &class_count);
}

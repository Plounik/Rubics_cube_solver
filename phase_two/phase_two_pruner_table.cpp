#include <iostream>
#include <cstdint>
#include "phase_two_pruner_table.h"
#include "phase_two_symetries.h"
#include "../shared/pruning_tables.h"
#include <algorithm>
#include <vector>
#include <fstream>
#include <filesystem>
#include <stdexcept>

using namespace std;

namespace
{
    int compact_edge(uint64_t pos);

    uint64_t solved_corner = 0b111'110'101'100'011'010'001'000;
    uint64_t solved_edge = 0b111'110'101'100'000'000'000'000'011'010'001'000;
    uint64_t solved_mid = 0b000'000'000'000'011'010'001'000'000'000'000'000;

    vector<uint8_t> edge_mid_tables;
    vector<uint8_t> corner_mid_tables;
    vector<uint8_t> corner_edge_tables;

    int U[3][8][2];
    int F[3][8][2];
    int R[3][8][2];
    int D[3][8][2];
    int B[3][8][2];
    int L[3][8][2];

    int (*face1[6])[8][2] = {U, F, R, D, B, L};
    uint64_t masks[6][2];
    uint64_t c_masks[6][2];

    void tables();
    uint64_t turn_piece(uint64_t pos, int p0[2], int p1[2], int p2[2], int p3[2], uint64_t mask, int multi);
    void turn_edge_mid(int move, int index, uint64_t *edge, uint64_t *mid);
    void turn_corner_mid(int move, int index, uint64_t *corner, uint64_t *edge);
    void turn_corner_edge(int move, int index, uint64_t *corner, uint64_t *edge);
    int compact_mid(uint64_t pos);
    int compact_edge(uint64_t pos);
    int compact_corner(uint64_t pos);

    uint64_t unpack(int index, int count)
    {
        int available[8] = {0, 1, 2, 3, 4, 5, 6, 7};
        int factorial[8] = {1, 1, 2, 6, 24, 120, 720, 5040};
        uint64_t pos = 0;

        for (int i = 0; i < count; ++i)
        {
            int weight = factorial[count - i - 1];
            int selected = index / weight;
            index %= weight;

            pos |= uint64_t(available[selected]) << (3 * i);

            for (int j = selected; j < count - i - 1; ++j)
                available[j] = available[j + 1];
        }

        return pos;
    }

    void look_for_depth_edge_mid(int depth)
    {
        constexpr size_t entry_count = size_t(24 * 40'320);
        for (size_t index = 0; index < entry_count; ++index)
        {
            int distance = edge_mid_tables[index];
            if (distance == depth)
            {
                int edge_i = int(index / 24);
                int mid_i = int(index % 24);
                uint64_t mid = unpack(mid_i, 4) << 12;
                uint64_t packed_edge = unpack(edge_i, 8);
                uint64_t edge = (packed_edge & 0xFFF) | ((packed_edge & 0xFFF000) << 12);
                for (int move = 0; move < 18; ++move)
                {
                    if (move % 3 == 2 || (move / 3) % 3 == 0)
                    {
                        uint64_t edge_copy = edge;
                        uint64_t mid_copy = mid;
                        turn_edge_mid(move / 3, move % 3, &edge_copy, &mid_copy);
                        size_t next_index = compact_edge(edge_copy) * 24 + compact_mid(mid_copy);
                        int stored = edge_mid_tables[next_index];
                        if (stored == 255)
                        {
                            edge_mid_tables[next_index] = depth + 1;
                        }
                    }
                }
            }
        }
    }

    void edge_mid_table(int max_depth)
    {
        uint64_t mid = solved_mid;
        uint64_t edge = solved_edge;
        size_t index = compact_edge(edge) * 24 + compact_mid(mid);
        edge_mid_tables[index] = 0;
        for (int depth = 0; depth < max_depth; ++depth)
        {
            look_for_depth_edge_mid(depth);
        }
    }

    void look_for_depth_corner_mid(int depth)
    {
        constexpr size_t entry_count = size_t(24 * 40'320);
        for (size_t index = 0; index < entry_count; ++index)
        {
            int distance = corner_mid_tables[index];
            if (distance == depth)
            {
                int corner_i = int(index / 24);
                int mid_i = int(index % 24);
                uint64_t corner = unpack(corner_i, 8);
                uint64_t mid = unpack(mid_i, 4) << 12;
                for (int move = 0; move < 18; ++move)
                {
                    if (move % 3 == 2 || (move / 3) % 3 == 0)
                    {
                        uint64_t corner_copy = corner;
                        uint64_t mid_copy = mid;
                        turn_corner_mid(move / 3, move % 3, &corner_copy, &mid_copy);
                        size_t next_index = compact_corner(corner_copy) * 24 + compact_mid(mid_copy);
                        int stored = corner_mid_tables[next_index];
                        if (stored == 255)
                        {
                            corner_mid_tables[next_index] = depth + 1;
                        }
                    }
                }
            }
        }
    }

    void corner_mid_table(int max_depth)
    {
        uint64_t mid = solved_mid;
        uint64_t corner = solved_corner;
        size_t index = compact_corner(corner) * 24 + compact_mid(mid);
        corner_mid_tables[index] = 0;
        for (int depth = 0; depth < max_depth; ++depth)
        {
            look_for_depth_corner_mid(depth);
        }
    }

    void look_for_depth_corner_edge(int depth)
    {
        constexpr size_t entry_count = size_t(40'320 * 40'320);
        for (size_t index = 0; index < entry_count; ++index)
        {
            int distance = corner_edge_tables[index];
            if (distance == depth)
            {
                int corner_i = int(index / 40'320);
                int edge_i = int(index % 40'320);
                uint64_t corner = unpack(corner_i, 8);
                uint64_t packed_edge = unpack(edge_i, 8);
                uint64_t edge = (packed_edge & 0xFFF) | ((packed_edge & 0xFFF000) << 12);
                for (int move = 0; move < 18; ++move)
                {
                    if (move % 3 == 2 || (move / 3) % 3 == 0)
                    {
                        uint64_t corner_copy = corner;
                        uint64_t edge_copy = edge;
                        turn_corner_edge(move / 3, move % 3, &corner_copy, &edge_copy);
                        size_t next_index = size_t(compact_corner(corner_copy)) * 40'320 + compact_edge(edge_copy);
                        int stored = corner_edge_tables[next_index];
                        if (stored == 255)
                        {
                            corner_edge_tables[next_index] = depth + 1;
                        }
                    }
                }
            }
        }
    }

    void corner_edge_table(int max_depth)
    {
        uint64_t edge = solved_edge;
        uint64_t corner = solved_corner;
        size_t index = compact_corner(corner) * 40'320 + compact_edge(edge);
        corner_edge_tables[index] = 0;
        for (int depth = 0; depth < max_depth; ++depth)
        {
            look_for_depth_corner_edge(depth);
        }
    }

    void tables()
    {
        int faces[6][8] = {
            {0, 1, 2, 3, 0, 1, 2, 3},
            {0, 4, 5, 1, 0, 4, 8, 5},
            {0, 3, 7, 4, 3, 7, 11, 4},
            {4, 7, 6, 5, 8, 11, 10, 9},
            {3, 2, 6, 7, 2, 6, 10, 7},
            {1, 5, 6, 2, 1, 5, 9, 6}};

        for (int i = 0; i < 6; ++i)
        {
            auto [c0, c1, c2, c3, e0, e1, e2, e3] = faces[i];

            int d = -1;

            int c[4] = {c0, c1, c2, c3};
            int e[4] = {e0, e1, e2, e3};

            uint64_t c_mask;
            for (int j = 0; j < 3; ++j)
            {
                c_mask = 0;
                for (int k = 0; k < 4; ++k)
                {
                    int next = (k + 2 - d) % 4;
                    face1[i][j][k][0] = c[k] * 3;
                    face1[i][j][k][1] = c[next] * 3;

                    face1[i][j][k + 4][0] = e[k] * 3;
                    face1[i][j][k + 4][1] = e[next] * 3;
                    c_mask |= uint64_t{1} << (c[k] * 3);
                }
                d += 2;
                d %= 3;
            }
            c_masks[i][0] = c_mask;
            c_masks[i][1] = c_mask << 1;
            uint64_t mask_c = (uint64_t{1} << 24) - 1;
            uint64_t mask_e = (uint64_t{1} << 36) - 1;
            for (int k = 0; k < 4; ++k)
            {
                mask_c &= ~(uint64_t{7} << c[k] * 3);
                mask_e &= ~(uint64_t{7} << e[k] * 3);
            }
            masks[i][0] = mask_c;
            masks[i][1] = mask_e;
        }
    }

    uint64_t turn_piece(uint64_t pos, int p0[2], int p1[2], int p2[2], int p3[2], uint64_t mask, int multi)
    {
        uint8_t m = (1 << multi) - 1;
        int *P[4] = {p0, p1, p2, p3};
        uint64_t V[4];
        for (int i = 0; i < 4; ++i)
        {
            V[i] = ((pos >> (P[i])[0]) & m) << P[i][1];
        }
        return ((pos & mask) | V[0] | V[1] | V[2] | V[3]);
    }

    void turn_edge_mid(int move, int index, uint64_t *edge, uint64_t *mid)
    {
        auto &[c0, c1, c2, c3, e0, e1, e2, e3] = face1[move][index];
        *edge = turn_piece(*edge, e0, e1, e2, e3, masks[move][1], 3);
        *mid = turn_piece(*mid, e0, e1, e2, e3, masks[move][1], 3);
    }

    void turn_corner_mid(int move, int index, uint64_t *corner, uint64_t *edge)
    {
        auto &[c0, c1, c2, c3, e0, e1, e2, e3] = face1[move][index];
        *corner = turn_piece(*corner, c0, c1, c2, c3, masks[move][0], 3);
        *edge = turn_piece(*edge, e0, e1, e2, e3, masks[move][1], 3);
    }

    void turn_corner_edge(int move, int index, uint64_t *corner, uint64_t *edge)
    {
        auto &[c0, c1, c2, c3, e0, e1, e2, e3] = face1[move][index];
        *corner = turn_piece(*corner, c0, c1, c2, c3, masks[move][0], 3);
        *edge = turn_piece(*edge, e0, e1, e2, e3, masks[move][1], 3);
    }

    int compact_edge(uint64_t pos)
    {
        uint64_t mask_high = ((uint64_t{1} << 12) - 1) << 24;
        uint64_t mask_low = (1 << 12) - 1;
        pos = ((pos & mask_high) >> 12) | (pos & mask_low);
        int index = 0;
        int count = 8;
        for (int i = 0; i < count; ++i)
        {
            index *= count - i;
            for (int j = i + 1; j < count; ++j)
                index += ((pos >> (3 * j)) & 7) < ((pos >> (3 * i)) & 7);
        }
        return index;
    }

    int compact_mid(uint64_t pos)
    {
        uint64_t mask = ((1 << 12) - 1) << 12;
        pos = (pos & mask) >> 12;
        int count = 4;
        int index = 0;
        for (int i = 0; i < count; ++i)
        {
            index *= count - i;
            for (int j = i + 1; j < count; ++j)
                index += ((pos >> (3 * j)) & 7) < ((pos >> (3 * i)) & 7);
        }
        return index;
    }

    int compact_corner(uint64_t pos)
    {
        int index = 0;
        for (int i = 0; i < 8; ++i)
        {
            index *= 8 - i;
            for (int j = i + 1; j < 8; ++j)
                index += ((pos >> (3 * j)) & 7) < ((pos >> (3 * i)) & 7);
        }
        return index;
    }

    vector<uint8_t> compact_for_storage(const vector<uint8_t> &table, int pair)
    {
        vector<uint8_t> reduced(cube_symmetry::phase_two_table_sizes[pair], 255);
        const int width = pair == 2 ? 40'320 : 24;
        for (int first = 0; first < 40'320; ++first)
        {
            for (int second = 0; second < width; ++second)
            {
                int corner = pair == 0 ? 0 : first;
                int edge = pair == 0 ? first : (pair == 2 ? second : 0);
                int middle = pair == 2 ? 0 : second;
                size_t index = cube_symmetry::symmetry_phase_2_indices(corner, edge, middle)[pair];
                uint8_t distance = table[size_t(first) * width + second];
                uint8_t &entry = reduced.at(index);
                if (distance == 255 || (entry != 255 && entry != distance))
                    throw runtime_error("Incomplete or inconsistent phase-two distances");
                entry = distance;
            }
        }
        if (find(reduced.begin(), reduced.end(), uint8_t{255}) != reduced.end())
            throw runtime_error("A symmetry-reduced phase-two entry was not filled");
        return reduced;
    }

    vector<uint8_t> pack_distances(const vector<uint8_t> &table)
    {
        vector<uint8_t> packed(phase_two_packed_size(table.size()), 0);
        for (size_t index = 0; index < table.size(); ++index)
        {
            if (table[index] > 31)
                throw runtime_error("Phase-two distance does not fit in 5 bits");
            size_t bit = index * 5;
            size_t byte = bit / 8;
            unsigned value = unsigned(table[index]) << (bit % 8);
            packed[byte] |= uint8_t(value);
            packed[byte + 1] |= uint8_t(value >> 8);
        }
        return packed;
    }
}

void generate_phase_two_pruner_table()
{
    filesystem::create_directories("pruning_tables");
    cube_symmetry::initialize();
    // The full working tables are only needed while generating distances.
    edge_mid_tables.assign(967'680, 0xFF);
    corner_mid_tables.assign(967'680, 0xFF);
    corner_edge_tables.assign(1'625'702'400, 0xFF);
    tables();
    edge_mid_table(12);
    corner_mid_table(14);
    corner_edge_table(18);

    auto save = [](const char *filename, const vector<uint8_t> &table)
    {
        filesystem::path temporary = string(filename) + ".tmp";
        ofstream file(temporary, ios::binary);

        file.write(reinterpret_cast<const char *>(table.data()),
                   static_cast<streamsize>(table.size()));
        file.close();
        if (!file)
            throw runtime_error(string("Writing failed for ") + filename);

        filesystem::rename(temporary, filename);
        cout << "Saved " << table.size() << " bytes to " << filename << '\n';
    };

    save("pruning_tables/phase_two_edge_mid_sym5.bin", pack_distances(compact_for_storage(edge_mid_tables, 0)));
    save("pruning_tables/phase_two_corner_mid_sym5.bin", pack_distances(compact_for_storage(corner_mid_tables, 1)));
    save("pruning_tables/phase_two_corner_edge_sym5.bin", pack_distances(compact_for_storage(corner_edge_tables, 2)));
}

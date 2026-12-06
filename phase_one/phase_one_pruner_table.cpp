#include <iostream>
#include <cstdint>
#include "phase_one_pruner_table.h"
#include "phase_one_symetries.h"
#include <algorithm>
#include <vector>
#include <fstream>
#include <filesystem>
#include <process.h>
#include <stdexcept>
#include <string>

using namespace std;

namespace
{
    using namespace phase_one_symmetry;

    vector<uint8_t> phase_one_pruner_table;

    int middle_layer_moves[495][18];
    int edge_moves[2048][18];
    int corner_moves[2187][18];

    int U[3][8][2];
    int F[3][8][2];
    int R[3][8][2];
    int D[3][8][2];
    int B[3][8][2];
    int L[3][8][2];

    int (*face1[6])[8][2] = {U, F, R, D, B, L};
    uint16_t masks[6][2];
    uint16_t c_masks[6][2];

    void tables();
    uint16_t turn_piece(uint16_t pos, int p0[2], int p1[2], int p2[2], int p3[2], uint16_t mask,
                        int multi);
    void turn_corner(int move, int index, uint16_t *corner);
    void turn_edge(int move, int index, uint16_t *edge);
    void turn_mid(int move, int index, uint16_t *edge);

    void edge_table()
    {
        for (uint16_t index = 0; index < 2048; ++index)
        {
            uint16_t pos = unpack_edge(index);

            for (int move = 0; move < 18; ++move)
            {
                uint16_t pos_copy = pos;
                turn_edge(move / 3, move % 3, &pos_copy);
                edge_moves[index][move] = compact_edge(pos_copy);
            }
        }
    }

    void middle_layer_table()
    {
        for (int a = 0; a < 9; ++a)
        {
            for (int b = a + 1; b < 10; ++b)
            {
                for (int c = b + 1; c < 11; ++c)
                {
                    for (int d = c + 1; d < 12; ++d)
                    {
                        uint16_t pos = (1 << a) | (1 << b) | (1 << c) | (1 << d);
                        int index = compact_mid(pos);

                        for (int move = 0; move < 18; ++move)
                        {
                            uint16_t pos_copy = pos;
                            turn_mid(move / 3, move % 3, &pos_copy);

                            middle_layer_moves[index][move] = compact_mid(pos_copy);
                        }
                    }
                }
            }
        }
    }

    void corner_table()
    {
        for (int index = 0; index < 2187; ++index)
        {
            uint16_t pos = unpack_corner(index);

            for (int move = 0; move < 18; ++move)
            {
                uint16_t pos_copy = pos;
                turn_corner(move / 3, move % 3, &pos_copy);

                corner_moves[index][move] = compact_corner(pos_copy);
            }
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
            {1, 5, 6, 2, 1, 5, 9, 6}
        };

        for (int i = 0; i < 6; ++i)
        {
            auto [c0, c1, c2, c3, e0, e1, e2, e3] = faces[i];

            int d = -1;

            int c[4] = {c0, c1, c2, c3};
            int e[4] = {e0, e1, e2, e3};

            uint16_t c_mask;
            for (int j = 0; j < 3; ++j)
            {
                c_mask = 0;
                for (int k = 0; k < 4; ++k)
                {
                    int next = (k + 2 - d) % 4;
                    face1[i][j][k][0] = c[k] * 2;
                    face1[i][j][k][1] = c[next] * 2;

                    face1[i][j][k + 4][0] = e[k];
                    face1[i][j][k + 4][1] = e[next];
                    c_mask |= uint16_t{1} << (c[k] * 2);
                }
                d += 2;
                d %= 3;
            }
            c_masks[i][0] = c_mask;
            c_masks[i][1] = c_mask << 1;
            uint16_t mask_c = (uint16_t{1} << 16) - 1;
            uint16_t mask_e = (uint16_t{1} << 12) - 1;
            for (int k = 0; k < 4; ++k)
            {
                mask_c &= ~(uint16_t{3} << c[k] * 2);
                mask_e &= ~(uint16_t{1} << e[k]);
            }
            masks[i][0] = mask_c;
            masks[i][1] = mask_e;
        }
    }

    size_t look_for_depth(int depth)
    {
        size_t found = 0;

        for (size_t index = 0; index < entry_count; ++index)
        {
            size_t byte_index = index / 2;
            int shift = (index % 2) * 4;

            int distance = (phase_one_pruner_table[byte_index] >> shift) & 15;

            if (distance == depth)
            {
                int corner, edge, mid;
                decode_index(index, corner, edge, mid);

                for (int move = 0; move < 18; ++move)
                {
                    int corner_copy = corner_moves[corner][move];
                    int edge_copy = edge_moves[edge][move];
                    int mid_copy = middle_layer_moves[mid][move];
                    size_t next_index = get_index(corner_copy, edge_copy, mid_copy);
                    size_t next_byte = next_index / 2;
                    int next_shift = (next_index % 2) * 4;

                    int stored = (phase_one_pruner_table[next_byte] >> next_shift) & 15;

                    if (stored == 15)
                    {
                        if (depth == 14)
                            throw runtime_error("Phase-one distance does not fit in 4 bits");
                        phase_one_pruner_table[next_byte] =
                            uint8_t((phase_one_pruner_table[next_byte] & ~(15 << next_shift)) |
                                    ((depth + 1) << next_shift));
                        ++found;
                    }
                }
            }
        }
        return found;
    }

    void build_phase_one_pruner_table()
    {
        phase_one_pruner_table.assign(packed_size, uint8_t{0xFF});

        size_t index = get_index(0, 0, compact_mid(0b0000'1111'0000));
        size_t byte_index = index / 2;
        int shift = (index % 2) * 4;

        phase_one_pruner_table[byte_index] =
            uint8_t(phase_one_pruner_table[byte_index] & ~(15 << shift));

        for (int depth = 0; ; ++depth)
        {
            size_t found = look_for_depth(depth);
            if (found == 0)
                break;
            cout << "Phase one depth " << depth + 1 << " has " << found << " positions" << endl;
        }
    }

    uint16_t turn_piece(uint16_t pos, int p0[2], int p1[2], int p2[2], int p3[2], uint16_t mask,
                        int multi)
    {
        uint8_t m = (1 << multi) - 1;
        int *P[4] = {p0, p1, p2, p3};
        uint16_t V[4];
        for (int i = 0; i < 4; ++i)
        {
            V[i] = ((pos >> (P[i])[0]) & m) << P[i][1];
        }
        return ((pos & mask) | V[0] | V[1] | V[2] | V[3]);
    }

    void turn_edge(int move, int index, uint16_t *edge)
    {
        auto &[c0, c1, c2, c3, e0, e1, e2, e3] = face1[move][index];
        *edge = turn_piece(*edge, e0, e1, e2, e3, masks[move][1], 1);
        if (index != 2)
        {
            if (move == 1)
                *edge ^= 0b000100110001;
            else if (move == 4)
                *edge ^= 0b010011000100;
        }
    }

    void turn_mid(int move, int index, uint16_t *edge)
    {
        auto &[c0, c1, c2, c3, e0, e1, e2, e3] = face1[move][index];
        *edge = turn_piece(*edge, e0, e1, e2, e3, masks[move][1], 1);
    }

    void turn_corner(int move, int index, uint16_t *corner)
    {
        auto &[c0, c1, c2, c3, e0, e1, e2, e3] = face1[move][index];
        *corner = turn_piece(*corner, c0, c1, c2, c3, masks[move][0], 2);
        uint16_t low_mask = c_masks[move][0];
        uint16_t high_mask = c_masks[move][1];
        if (index != 2)
        {
            switch (move % 3)
            {
            case 0:
            {
                uint16_t low_bits = *corner & low_mask;
                uint16_t high_bits = *corner & high_mask;

                *corner = (*corner & ~(low_mask | high_mask)) | (low_bits << 1) | (high_bits >> 1);
                break;
            }

            case 1:
                *corner ^= (~*corner & low_mask) << 1;
                break;

            case 2:
                *corner ^= (~*corner & high_mask) >> 1;
                break;
            }
        }
    }

}

void generate_phase_one_pruner_table()
{
    filesystem::create_directories("pruning_tables");
    if (!phase_one_symmetry::initialize())
        throw runtime_error("Could not initialize phase-one symmetry indexes");
    tables();
    edge_table();
    middle_layer_table();
    corner_table();
    build_phase_one_pruner_table();

    const string temporary = string(pruner_filename) + "." + to_string(_getpid()) + ".tmp";
    ofstream file(temporary, ios::binary);
    file.write(reinterpret_cast<const char *>(phase_one_pruner_table.data()),
               static_cast<streamsize>(phase_one_pruner_table.size()));
    file.close();

    if (!file)
    {
        filesystem::remove(temporary);
        throw runtime_error(string("Writing failed for ") + pruner_filename);
    }
    filesystem::rename(temporary, pruner_filename);
    cout << "Saved " << phase_one_pruner_table.size() << " bytes to " << pruner_filename << '\n';
}

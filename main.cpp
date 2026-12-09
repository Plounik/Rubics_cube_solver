#include <algorithm>
#include <array>
#include <immintrin.h>
#include <intrin.h>
#include <cstdint>
#include <iostream>
#include <string>
#include <chrono>
#include <vector>
#include <random>
#include <thread>
#include <functional>
#include "shared/pruning_tables.h"
#include "phase_one/phase_one_symetries.h"
#include "phase_two/phase_two_symetries.h"
#include <atomic>

using namespace std;

int domino_buffer;

uint64_t SOLVED_CORNER = 0b00111'00110'00101'00100'00011'00010'00001'00000;
uint64_t SOLVED_EDGE = 0b01011'01010'01001'01000'00111'00110'00101'00100'00011'00010'00001'00000;

uint64_t corner_position = SOLVED_CORNER;
uint64_t edge_position = SOLVED_EDGE;

struct search_data
{
  bool solved = false;
  vector<int> path;
  vector<int> stored_path;
  int best_path = 0;
  int phase_start = 0;
  bool phase_two_found = false;
  int domino_states = 0;
};

int U[3][8][2];
int F[3][8][2];
int R[3][8][2];
int D[3][8][2];
int B[3][8][2];
int L[3][8][2];

atomic<int> best_distance{-1};
int (*face1[6])[8][2] = {U, F, R, D, B, L};
uint64_t masks[6][2];
uint64_t c_masks[6][2];
thread workers[18];
search_data workers_data[18];

int compact_corner(uint64_t pos);
int compact_edge(uint64_t pos);
int compact_mid(uint64_t pos);
int get_distance_one(uint64_t corner, uint64_t edge);
int compact_corner_two(uint64_t pos);
int compact_edge_two(uint64_t pos);
int compact_mid_two(uint64_t pos);
int get_distance_two(uint64_t corner, uint64_t edge);
int check_domino(uint64_t corner_pos, uint64_t edge_pos, int move_num, search_data &data_set);
int check_position(uint64_t corner_pos, uint64_t edge_pos, int move_num, int remaining, search_data &data_set);
void go_depth_domino(int depth, int max_depth, uint64_t corner_search_pos, uint64_t edge_search_pos, int start, search_data &data_set, int last_move);
void go_depth(int depth, int max_depth, uint64_t corner_search_pos, uint64_t edge_search_pos, int start, int last_move, search_data &data_set);
void search(uint64_t corner_search_pos, uint64_t edge_search_pos, search_data &data_set);
uint64_t turn_piece(uint64_t pos, int p0[2], int p1[2], int p2[2], int p3[2], uint64_t mask);
void turn(int move, int index, uint64_t *corner, uint64_t *edge);
void tables();
void convert_cube(string state);
vector<string> convert_moves(vector<int> path);

int main()
{
  if (!load_pruning_tables())
    return 1;
  tables();
  compact_mid(SOLVED_EDGE);
  string state;
  cin >> state;
  convert_cube(state);
  search_data data;
  search(corner_position, edge_position, data);
  vector<string> moves = convert_moves(data.stored_path);
  return 0;
}

vector<string> convert_moves(vector<int> path)
{
  string faces[6] = {"U", "F", "R", "D", "B", "L"};
  string indexies[3] = {"'", "", "2"};

  vector<string> moves;
  for (int move : path)
  {
    int face = move / 3;
    int index = move % 3;
    moves.push_back(faces[face] + indexies[index]);
  }
  return moves;
}

void convert_cube(string state)
{

  const int edge_map[12][2] = {
      {7, 19}, {3, 37}, {1, 46}, {5, 10}, // UF UL UB UR
      {12, 23},
      {41, 21},
      {39, 50},
      {14, 48}, // RF LF LB RB
      {28, 25},
      {30, 43},
      {34, 52},
      {32, 16}}; // DF DL DB DR
  const int edge_piece[6][6] = {
      // U   R   F   D   L   B
      {-1, 3, 0, -1, 1, 2},   // U
      {3, -1, 4, 11, -1, 7},  // R
      {0, 4, -1, 8, 5, -1},   // F
      {-1, 11, 8, -1, 9, 10}, // D
      {1, -1, 5, 9, -1, 6},   // L
      {2, 7, -1, 10, 6, -1}}; // B
  const int corner_map[8][3] = {
      {8, 20, 9}, {6, 18, 38}, {0, 47, 36}, {2, 45, 11}, // UFR UFL UBL UBR
      {29, 26, 15},
      {27, 24, 44},
      {33, 53, 42},
      {35, 51, 17}}; // DFR DFL DBL DBR
  const string faces = "URFDLB";

  uint64_t edges = 0;
  uint64_t corners = 0;
  for (int edge = 0; edge < 12; ++edge)
  {
    auto [p0, p1] = edge_map[edge];
    char v0 = state[p0];
    char v1 = state[p1];

    int piece = edge_piece[faces.find(v0)][faces.find(v1)];
    bool flipped = v1 == faces[edge_map[piece][0] / 9];

    bool middle_piece = piece >= 4 && piece < 8;
    bool middle_slot = edge >= 4 && edge < 8;
    flipped ^= middle_piece != middle_slot;
    edges |= uint64_t(piece | (flipped << 4)) << (edge * 5);
  }

  for (int corner = 0; corner < 8; ++corner)
  {
    auto [p0, p1, p2] = corner_map[corner];
    char stickers[3] = {state[p0], state[p1], state[p2]};
    int piece = 0;
    int orientation = 0;
    for (; piece < 8; ++piece)
    {
      int matches = 0;
      for (int i = 0; i < 3; ++i)
      {
        char home = faces[corner_map[piece][i] / 9];
        for (int j = 0; j < 3; ++j)
        {
          if (stickers[j] == home)
          {
            ++matches;
            if (i == 0)
              orientation = j;
          }
        }
      }
      if (matches == 3)
        break;
    }
    corners |= uint64_t(piece | (orientation << 3)) << (corner * 5);
  }

  edge_position = edges;
  corner_position = corners;
}

int compact_corner(uint64_t pos)
{
  int index = 0;
  for (int i = 0; i < 7; ++i)
  {
    int orientation = (pos >> (i * 5 + 3)) & 3;
    index = index * 3 + orientation;
  }
  return index;
}

int compact_edge(uint64_t pos)
{
  constexpr uint64_t orientation_mask = 0x42108421084210ULL; // Bit 4 of the first 11 edges.
  return int(_pext_u64(pos, orientation_mask));
}

int compact_mid(uint64_t pos)
{
  static const array<int, 4096> middle_indexes = []
  {
    array<int, 4096> indexes{};
    for (int pattern = 0; pattern < 4096; ++pattern)
      indexes[pattern] = phase_one_symmetry::compact_mid(uint16_t(pattern));
    return indexes;
  }();

  constexpr uint64_t middle_edge_mask = 0x210842108421084ULL; // Bit 2 of all 12 edges.
  int pattern = int(_pext_u64(pos, middle_edge_mask));

  return middle_indexes[pattern];
}

int get_distance_one(uint64_t corner, uint64_t edge)
{
  return phase_one_distance(phase_one_symmetry::get_index(compact_corner(corner), compact_edge(edge), compact_mid(edge)));
}

constexpr uint64_t piece_mask(uint64_t bits, int count)
{
  uint64_t result = 0;
  for (int i = 0; i < count; ++i)
    result |= bits << (5 * i);
  return result;
}

template <int count, int bits>
int permutation_index(uint64_t pieces)
{
  unsigned seen = 0;
  int index = 0;
  for (int i = 0; i < count - 1; ++i)
  {
    unsigned piece = (pieces >> (bits * i)) & ((1u << bits) - 1);
    unsigned bit = 1u << piece;
    // Count smaller pieces that have yet to appear.
    index = index * (count - i) + int(piece) - int(__popcnt(seen & (bit - 1)));
    seen |= bit;
  }
  return index;
}

int compact_corner_two(uint64_t pos)
{
  return permutation_index<8, 3>(_pext_u64(pos, piece_mask(7, 8)));
}

int compact_edge_two(uint64_t pos)
{
  constexpr uint64_t outer = piece_mask(11, 4) | (piece_mask(11, 4) << 40);
  return permutation_index<8, 3>(_pext_u64(pos, outer));
}

int compact_mid_two(uint64_t pos)
{
  return permutation_index<4, 2>(_pext_u64(pos, piece_mask(3, 4) << 20));
}

int get_distance_two(uint64_t corner, uint64_t edge)
{
  int corner_index = compact_corner_two(corner);
  int edge_index = compact_edge_two(edge);
  int mid_index = compact_mid_two(edge);
  auto indexes = cube_symmetry::symmetry_phase_2_indices(corner_index, edge_index, mid_index);
  return max({phase_two_edge_mid_distance(indexes[0]),
              phase_two_corner_mid_distance(indexes[1]),
              phase_two_corner_edge_distance(indexes[2])});
}

int check_domino(uint64_t corner_pos, uint64_t edge_pos, int move_num, search_data &data_set)
{
  int distance = get_distance_one(corner_pos, edge_pos);
  if (distance > data_set.best_path - (move_num - data_set.phase_start))
    return 0;
  if (distance == 0)
    return 2;
  return 1;
}

int check_position(uint64_t corner_pos, uint64_t edge_pos, int move_num, int remaining, search_data &data_set)
{
  if (corner_pos != SOLVED_CORNER || edge_pos != SOLVED_EDGE)
  {
    if (remaining == 0 || get_distance_two(corner_pos, edge_pos) > remaining)
      return 0;
    return 1;
  }

  data_set.phase_two_found = true;
  if (!data_set.solved || move_num < int(data_set.stored_path.size()))
  {
    data_set.solved = true;

    data_set.stored_path.assign(data_set.path.begin(), data_set.path.begin() + move_num);
    {
      int current_best = best_distance.load();
      while ((current_best == -1 || move_num < current_best) &&
             !best_distance.compare_exchange_weak(current_best, move_num))
      {
      }
    }
  }
  return 2;
}

void go_depth_domino(int depth, int max_depth, uint64_t corner_search_pos, uint64_t edge_search_pos, int start, search_data &data_set, int last_move)
{
  int checked = check_domino(corner_search_pos, edge_search_pos, start + depth, data_set);
  if (checked == 0)
    return;

  if (checked == 2)
  {
    ++data_set.domino_states;
    int phase_two_start = start + depth;
    int shared_best = best_distance.load();
    int phase_two_limit = 18;
    if (shared_best != -1)
      phase_two_limit = min(phase_two_limit, shared_best - phase_two_start - 1);
    if (data_set.solved)
      phase_two_limit = min(phase_two_limit, int(data_set.stored_path.size()) - phase_two_start - 1);

    int distance = get_distance_two(corner_search_pos, edge_search_pos);
    int total_distance = phase_two_start + distance;
    if (shared_best == -1 || total_distance < shared_best)
    {
      for (int limit = distance; limit <= phase_two_limit; ++limit)
      {
        data_set.phase_two_found = false;
        go_depth(0, limit, corner_search_pos, edge_search_pos, phase_two_start, -1, data_set);
        if (data_set.phase_two_found)
          break;
      }
    }
  }

  if (depth >= max_depth || (data_set.solved && domino_buffer == -1))
    return;
  for (int move = 0; move < 18; ++move)
  {
    if (((move / 3) % 3 == last_move / 3 || last_move / 3 == move / 3) && last_move >= 0)
    {
      continue;
    }
    data_set.path[start + depth] = move;
    uint64_t corner_copy = corner_search_pos, edge_copy = edge_search_pos;
    turn(move / 3, move % 3, &corner_copy, &edge_copy);
    go_depth_domino(depth + 1, max_depth, corner_copy, edge_copy, start, data_set, move);
    if (data_set.solved && domino_buffer == -1)
      return;
  }
}

void go_depth(int depth, int max_depth, uint64_t corner_search_pos, uint64_t edge_search_pos, int start, int last_move, search_data &data_set)
{
  int checked = check_position(corner_search_pos, edge_search_pos, start + depth, max_depth - depth, data_set);
  if (checked == 0 || checked == 2 || depth >= max_depth)
    return;

  for (int move = 0; move < 6; ++move)
  {
    if (last_move >= 0 && (last_move == move || last_move + 3 == move))
      continue;
    for (int index = 0; index < 3; ++index)
    {
      if (move % 3 != 0 && index != 2)
        continue;
      data_set.path[start + depth] = move * 3 + index;
      uint64_t corner_copy = corner_search_pos, edge_copy = edge_search_pos;
      turn(move, index, &corner_copy, &edge_copy);
      go_depth(depth + 1, max_depth, corner_copy, edge_copy, start, move, data_set);
      if (data_set.phase_two_found)
        return;
    }
  }
}

void search(uint64_t corner_search_pos, uint64_t edge_search_pos, search_data &data_set)
{
  best_distance = -1;
  data_set.path = data_set.stored_path;
  int start = int(data_set.path.size());
  int domino_depth = get_distance_one(corner_search_pos, edge_search_pos);
  bool first_solution_only = domino_buffer == -1;
  int max_depth = domino_depth + (first_solution_only ? 0 : domino_buffer);
  data_set.best_path = max_depth;
  data_set.phase_start = start;
  data_set.solved = false;
  data_set.phase_two_found = false;
  data_set.domino_states = 0;
  data_set.path.resize(start + max_depth + 18);

  if (domino_depth == 0 || domino_buffer == 0 || first_solution_only)
  {
    go_depth_domino(0, max_depth, corner_search_pos, edge_search_pos, start, data_set, -1);
    return;
  }

  for (int move = 0; move < 18; ++move)
  {
    workers_data[move] = data_set;
    workers_data[move].path[start] = move;
    uint64_t corner_copy = corner_search_pos, edge_copy = edge_search_pos;
    turn(move / 3, move % 3, &corner_copy, &edge_copy);
    workers[move] = thread(go_depth_domino, 1, max_depth, corner_copy, edge_copy,
                           start, ref(workers_data[move]), move);
  }
  for (int move = 0; move < 18; ++move)
    workers[move].join();

  int best_worker = -1;
  int domino_states = 0;
  for (int move = 0; move < 18; ++move)
  {
    domino_states += workers_data[move].domino_states;
    if (workers_data[move].solved &&
        (best_worker == -1 || workers_data[move].stored_path.size() < workers_data[best_worker].stored_path.size()))
      best_worker = move;
  }
  if (best_worker != -1)
    data_set = workers_data[best_worker];
  data_set.domino_states = domino_states;
}

uint64_t turn_piece(uint64_t pos, int p0[2], int p1[2], int p2[2], int p3[2], uint64_t mask)
{
  uint8_t m = 31;
  int *P[4] = {p0, p1, p2, p3};
  uint64_t V[4];
  for (int i = 0; i < 4; ++i)
  {
    V[i] = ((pos >> (P[i])[0]) & m) << P[i][1];
  }
  return ((pos & mask) | V[0] | V[1] | V[2] | V[3]);
}

void turn(int move, int index, uint64_t *corner, uint64_t *edge)
{
  uint64_t mask_F = 0b000000000000000100000000000000100001000000000000000000010000; // move 0 = U, 1 = F, 2 = R, 3 = D, 4 = B, 5 = L
  uint64_t mask_B = 0b000001000000000000001000010000000000000000000100000000000000; // index 0 = counterclockwise, 1 = clockwise, 2 = 180
  auto &[c0, c1, c2, c3, e0, e1, e2, e3] = face1[move][index];
  *corner = turn_piece(*corner, c0, c1, c2, c3, masks[move][0]);
  *edge = turn_piece(*edge, e0, e1, e2, e3, masks[move][1]);

  if (index != 2)
  {
    if (move == 1)
      *edge ^= mask_F;
    else if (move == 4)
      *edge ^= mask_B;
    uint64_t low_mask = c_masks[move][0];
    uint64_t high_mask = c_masks[move][1];
    switch (move % 3)
    {
    case 0:
    {
      uint64_t low_bits = *corner & low_mask;
      uint64_t high_bits = *corner & high_mask;

      *corner =
          (*corner & ~(low_mask | high_mask)) | (low_bits << 1) | (high_bits >> 1);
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
        face1[i][j][k][0] = c[k] * 5;
        face1[i][j][k][1] = c[next] * 5;

        face1[i][j][k + 4][0] = e[k] * 5;
        face1[i][j][k + 4][1] = e[next] * 5;
        c_mask |= uint64_t{1} << (5 * c[k] + 3);
      }
      d += 2;
      d %= 3;
    }
    c_masks[i][0] = c_mask;
    c_masks[i][1] = c_mask << 1;
    uint64_t mask_c = (uint64_t{1} << 40) - 1;
    uint64_t mask_e = (uint64_t{1} << 60) - 1;
    for (int k = 0; k < 4; ++k)
    {
      mask_c &= ~(uint64_t{31} << (c[k] * 5));
      mask_e &= ~(uint64_t{31} << (e[k] * 5));
    }
    masks[i][0] = mask_c;
    masks[i][1] = mask_e;
  }
}

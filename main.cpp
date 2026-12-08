#include <algorithm>
#include <array>
#include <immintrin.h>
#include <intrin.h>
#include <cstdint>
#include <iostream>
#include <exception>
#include <string>
#include <chrono>
#include <vector>
#include <random>
#include <thread>
#include <functional>
#include "shared/pruning_tables.h"
#include "phase_one/phase_one_pruner_table.h"
#include "phase_one/phase_one_symetries.h"
#include "phase_two/phase_two_pruner_table.h"
#include "phase_two/phase_two_symetries.h"
#include <atomic>

using namespace std;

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
int domino_buffer = -1;
uint64_t masks[6][2];
uint64_t c_masks[6][2];
thread workers[18];
search_data workers_data[18];

void generate_scramble();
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
void print_benchmark_result(vector<double> times_array, double avg_time, vector<double> move_count_array, double avg_move_count, int repeat, int domino_buffer, int solved_count);
void get_scramble();

int main(int argc, char **argv)
{

  string command = argc == 2 ? argv[1] : "";
  if (command == "--generate-phase-one" || command == "--generate-phase-two")
  {
    try
    {
      if (command == "--generate-phase-one")
        generate_phase_one_pruner_table();
      else
        generate_phase_two_pruner_table();
      return 0;
    }
    catch (const exception &error)
    {
      cerr << error.what() << '\n';
      return 1;
    }
  }
  if (!load_phase_one_pruner_table() || !load_phase_two_pruner_tables())
    return 1;
  tables();
  compact_mid(SOLVED_EDGE);
  int solved_count = 0;
  int repeat;
  int avg_move_count = 0;
  int domino_buffer_answer;
  cout << "Thinking effort? ";
  cin >> domino_buffer_answer;
  cout << "How many repetitions? ";
  cin >> repeat;
  for (int i = 0; i < 1000; ++i)
  {
    search_data data;
    generate_scramble();
    search(corner_position, edge_position, data);
  }
  domino_buffer = domino_buffer_answer;
  vector<double> times_array;
  vector<double> move_count_array;

  double avg_time = 0;

  for (int i = 0; i < repeat; ++i)
  {
    search_data data;
    generate_scramble();
    auto start = chrono::steady_clock::now();
    search(corner_position, edge_position, data);
    chrono::duration<double> elapsed = chrono::steady_clock::now() - start;

    if (data.solved)
    {
      ++solved_count;
      avg_move_count += data.stored_path.size();
      move_count_array.push_back(data.stored_path.size());
    }
    if ((i + 1) % 100 == 0)
    {
      cout << "Finished " << i + 1 << "/" << repeat << ", solved " << solved_count << endl;
    }
    times_array.push_back(elapsed.count());
    avg_time += elapsed.count();
  }
  avg_time /= repeat;

  print_benchmark_result(times_array, avg_time, move_count_array, avg_move_count, repeat, domino_buffer, solved_count);
  return 0;
}

void generate_scramble()
{
  corner_position = SOLVED_CORNER;
  edge_position = SOLVED_EDGE;
  mt19937 generator(random_device{}());
  uniform_int_distribution<int> range(0, 17);
  int last_move = -1;
  int move = -1;
  for (int i = 0; i < 40; ++i)
  {
    while (last_move / 3 == move / 3)
    {
      move = range(generator);
    }
    last_move = move;
    turn(move / 3, move % 3, &corner_position, &edge_position);
  }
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
  if (phase_two_tables_use_symmetry())
  {
    auto indexes = cube_symmetry::symmetry_phase_2_indices(corner_index, edge_index, mid_index);
    return max({phase_two_edge_mid_distance(indexes[0]),
                phase_two_corner_mid_distance(indexes[1]),
                phase_two_corner_edge_distance(indexes[2])});
  }
  return max({phase_two_edge_mid_distance(size_t(edge_index) * 24 + mid_index),
              phase_two_corner_mid_distance(size_t(corner_index) * 24 + mid_index),
              phase_two_corner_edge_distance(size_t(corner_index) * 40320 + edge_index)});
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

void print_benchmark_result(vector<double> times_array, double avg_time, vector<double> move_count_array, double avg_move_count, int repeat, int domino_buffer, int solved_count)
{
  int multiply = 1'000'000;
  string time_unit = "us";

  if (domino_buffer > 0)
  {
    multiply = 1000;
    time_unit = "ms";
  }
  sort(move_count_array.begin(), move_count_array.end());
  sort(times_array.begin(), times_array.end());

  // double fastest = *std::min_element(times_array.begin(), times_array.end());
  // double slowest = *std::max_element(times_array.begin(), times_array.end());
  // int fastest_rounded = int(ceil(fastest * multiply));
  // int slowest_rounded = int(ceil(slowest * multiply));
  // int x = fastest_rounded - 1;
  // int vector_size = fastest_rounded - slowest_rounded + 1;
  // cout << fastest_rounded << "\n";

  // vector<array<int, 2>> time_distribution;

  // for (int i = 0; i < repeat; ++i)
  // {
  //   int time = int(ceil(times_array[i] * multiply));
  //   while (x != time)
  //   {

  //     x = x + 1;
  //     time_distribution.push_back({x, 0});
  //     cout << x << " this " << time << "      " << time_distribution[x - fastest_rounded - 1][1] << "\n";
  //   }
  //   time_distribution[x - fastest_rounded][1] = time_distribution[x - fastest_rounded][1] + 1;
  // }

  int min = *std::min_element(move_count_array.begin(), move_count_array.end());
  int max = *std::max_element(move_count_array.begin(), move_count_array.end());

  int x = min - 1;
  int move_distribution_size = max - min + 1;

  vector<array<int, 2>> move_distribution;

  for (int i = 0; i < repeat; ++i)
  {
    int move_count = move_count_array[i];
    while (x != move_count)
    {

      x += 1;
      move_distribution.push_back({x, 0});
    }
    move_distribution[x - min][1] = move_distribution[x - min][1] + 1;
  }
  cout << "\033[1m" << "\n\nMove distribution:\n\n"
       << "\033[0m\n";
  for (int i = 0; i < move_distribution_size; ++i)
  {
    cout << move_distribution[i][0] << " ";
    for (int block = 0; block < ceil(move_distribution[i][1] * 100.0 / repeat); ++block)
      cout << "█";
    cout << "\n\n";
  }

  if (solved_count != 0)
    cout << "Average move count: " << double(avg_move_count) / solved_count << "\n";
  cout << "Median move count: " << move_count_array[repeat / 2] << "\n\n\n";

  cout << "Average solve time: " << (avg_time * multiply) << " " << time_unit << "\n";
  cout << "Median solve time: " << (times_array[repeat / 2] * multiply) << " " << time_unit << "\n";
}

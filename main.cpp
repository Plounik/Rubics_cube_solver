using namespace std;
#include <iostream>
#include <bitset>
#include <string>
#include <chrono>
#include <vector>
#include <random>
#include <thread>
#include <functional>
#include <utility>
#include "absl/container/flat_hash_set.h"

absl::flat_hash_set<pair<uint64_t, uint64_t>> backward_positions;

uint64_t SOLVED_CORNER = 0b00111'00110'00101'00100'00011'00010'00001'00000;
uint64_t SOLVED_EDGE = 0b01011'01010'01001'01000'00111'00110'00101'00100'00011'00010'00001'00000;

uint64_t corner_position = SOLVED_CORNER;
uint64_t edge_position = SOLVED_EDGE;

struct search_data
{
  uint64_t best_corner_position = 0;
  uint64_t best_edge_position = 0;
  int eval = 0;
  int oriented_edges = 0;
  bool solved = false;
  bool found_better = true;
  bool phase = false;
  bool found = false;
  vector<int> path;
  vector<int> stored_path;
};
bool phase;

char face[6] = {'U', 'F', 'R', 'D', 'B', 'L'};

int U[3][8][2];
int F[3][8][2];
int R[3][8][2];
int D[3][8][2];
int B[3][8][2];
int L[3][8][2];

int (*face1[6])[8][2] = {U, F, R, D, B, L};
uint64_t masks[6][2];
uint64_t c_masks[6][2];
thread workers[18];
search_data workers_data[18];

uint64_t turn_piece(uint64_t pos, int p0[2], int p1[2], int p2[2], int p3[2], uint64_t mask);
void turn(int move, int index, uint64_t *corner, uint64_t *edge);
void turn_string(string move);
void tables();
void go_depth(int depth, int max_depth, uint64_t corner_search_pos, uint64_t edge_search_pos, int start, int last_move, search_data &data_set);
void search(int max_depth, uint64_t corner_search_pos, uint64_t edge_search_pos, search_data &data_set);
void check_position(uint64_t corner_pos, uint64_t edge_pos, int move_num, search_data &data_set);
void generate_scramble();
void backwards_search(int depth, int max_depth, uint64_t corner_search_pos, uint64_t edge_search_pos, int last_move, search_data &data_set);
void check_domino(uint64_t corner_pos, uint64_t edge_pos, int move_num, search_data &data_set);

int main()
{
  search_data back;
  backward_positions.reserve(8'240'087);
  tables();
  backwards_search(0, 7, SOLVED_CORNER, SOLVED_EDGE, 100, back);

  search_data data;
  int depth = 6;
  int max_depth = 8;
  auto start = chrono::steady_clock::now();
  int solved_count = 0;
  int repeat = 1000;
  int auto_depth;
  int avg_move_count = 0;

  for (int i = 0; i < repeat; ++i)
  {
    phase = false;
    data.found = false;
    data.solved = false;
    data.found_better = true;
    data.phase = false;
    data.eval = 0;
    auto_depth = depth;
    data.path.clear();
    data.stored_path.clear();
    generate_scramble();
    data.best_corner_position = corner_position;
    data.best_edge_position = edge_position;

    while (data.found_better)
    {
      data.found_better = false;
      search(auto_depth, data.best_corner_position, data.best_edge_position, data);

      if (data.solved)
      {
        ++solved_count;
        avg_move_count += data.stored_path.size();
        break;
      }

      if (!data.found_better && auto_depth < max_depth)
      {
        ++auto_depth;
        data.found_better = true;
      }
      else
      {
        auto_depth = 6;
      }
    }
    cout << "Finished " << i + 1 << "/" << repeat << ", solved " << solved_count << endl;
  }

  auto end = chrono::steady_clock::now();
  chrono::duration<double> elapsed = end - start;
  cout << "Time: " << elapsed.count() << " seconds\n";
  cout << "average move count: " << double(avg_move_count) / solved_count << "\n";
  return 0;
}

void generate_scramble()
{
  corner_position = SOLVED_CORNER;
  edge_position = SOLVED_EDGE;
  mt19937 generator(random_device{}());
  uniform_int_distribution<int> range(0, 17);
  int move;
  for (int i = 0; i < 20; ++i)
  {
    int move = range(generator);
    turn(move / 3, move % 3, &corner_position, &edge_position);
  }
}

void go_depth(int depth, int max_depth, uint64_t corner_search_pos, uint64_t edge_search_pos, int start, int last_move, search_data &data_set)
{
  uint64_t corner_search_pos_copy = corner_search_pos;
  uint64_t edge_search_pos_copy = edge_search_pos;
  if (phase)
  {
    check_position(corner_search_pos_copy, edge_search_pos_copy, start + depth, data_set);
  }
  else
  {
    check_domino(corner_search_pos_copy, edge_search_pos_copy, start + depth, data_set);
  }
  if (depth < max_depth && !data_set.solved)
  {
    for (int move = 0; move < 6; move++)
    {
      if (!(last_move == move || last_move + 3 == move))
      {
        for (int index = 0; index < 3; index++)
        {
          if (phase && ((move % 3 != 0) && index != 2))
          {
            continue;
          }
          else
          {
            data_set.path[start + depth] = move * 3 + index;
            corner_search_pos_copy = corner_search_pos;
            edge_search_pos_copy = edge_search_pos;
            turn(move, index, &corner_search_pos_copy, &edge_search_pos_copy);

            go_depth(depth + 1, max_depth, corner_search_pos_copy, edge_search_pos_copy, start, move, data_set);
          }
        }
      }
    }
  }
}

void search(int max_depth, uint64_t corner_search_pos, uint64_t edge_search_pos, search_data &data_set)
{
  data_set.path = data_set.stored_path;
  int start = data_set.path.size();
  int d = 0;

  if (phase)
  {
    d = 3;
    check_position(corner_search_pos, edge_search_pos, start, data_set);
  }
  else
  {
    check_domino(corner_search_pos, edge_search_pos, start, data_set);
  }

  data_set.path.resize(start + max_depth + d);

  if (data_set.solved || max_depth == 0)
  {
    return;
  }
  for (int i = 0; i < 18; ++i)
  {
    workers_data[i] = data_set;
    workers_data[i].found_better = false;
    if (phase && (i / 3) % 3 != 0 && i % 3 != 2)
    {
      continue;
    }
    workers_data[i].path[start] = i;
    uint64_t start_corner = corner_search_pos;
    uint64_t start_edge = edge_search_pos;
    turn(i / 3, i % 3, &start_corner, &start_edge);
    workers[i] = thread(go_depth, 1, max_depth + d, start_corner, start_edge, start, i / 3, ref(workers_data[i]));
  }
  for (int i = 0; i < 18; ++i)
  {
    if (workers[i].joinable())
    {
      workers[i].join();
    }
  }
  int best_eval = workers_data[0].eval;
  int best_worker = 0;
  for (int i = 1; i < 18; ++i)
  {
    if (workers_data[i].eval > best_eval)
    {
      best_eval = workers_data[i].eval;
      best_worker = i;
    }
  }
  data_set.solved = workers_data[best_worker].solved;
  data_set.best_corner_position = workers_data[best_worker].best_corner_position;
  data_set.best_edge_position = workers_data[best_worker].best_edge_position;

  data_set.phase = workers_data[best_worker].phase;
  phase = data_set.phase;

  data_set.found = workers_data[best_worker].found;
  data_set.stored_path = workers_data[best_worker].stored_path;
  data_set.found_better = data_set.found_better || workers_data[best_worker].found_better;
  data_set.eval = workers_data[best_worker].eval;
}

void backwards_search(int depth, int max_depth, uint64_t corner_search_pos, uint64_t edge_search_pos, int last_move, search_data &data_set)
{
  uint64_t corner_search_pos_copy;
  uint64_t edge_search_pos_copy;

  for (int move = 0; move < 6; move++)
  {
    if (!(last_move == move || last_move + 3 == move))
    {
      for (int index = 0; index < 3; index++)
      {
        if ((move % 3 == 0) || index == 2)
        {
          corner_search_pos_copy = corner_search_pos;
          edge_search_pos_copy = edge_search_pos;
          turn(move, index, &corner_search_pos_copy, &edge_search_pos_copy);
          backward_positions.insert({corner_search_pos_copy, edge_search_pos_copy});

          if (depth + 1 < max_depth)
          {
            backwards_search(depth + 1, max_depth, corner_search_pos_copy, edge_search_pos_copy, move, data_set);
          }
        }
      }
    }
  }
}

void check_domino(uint64_t corner_pos, uint64_t edge_pos, int move_num, search_data &data_set)
{
  if (data_set.solved)
    return;
  if (corner_pos == SOLVED_CORNER && edge_pos == SOLVED_EDGE)
  {
    data_set.phase = true;
    check_position(corner_pos, edge_pos, move_num, data_set);
    return;
  }

  uint64_t c_mask = 0b01000'01000'01000'01000'01000'01000'01000'01000;
  uint64_t e_mask = 0b10000'10000'10000'10000'10000'10000'10000'10000'10000'10000'10000'10000;
  uint64_t e_middle_mask = 0b00000'00000'00000'00000'00100'00100'00100'00100'00000'00000'00000'00000;

  int oriented_edges = __popcnt64((~edge_pos) & e_mask);
  int oriented_corners = __popcnt64(~(corner_pos | (corner_pos >> 1)) & c_mask);
  int middle_layer = __popcnt64(edge_pos & e_middle_mask);

  bool domino = oriented_edges == 12 && oriented_corners == 8 && middle_layer == 4;

  int eval = 100 * (oriented_edges + oriented_corners + middle_layer) - move_num;

  if (eval > data_set.eval)
  {
    data_set.phase = domino;
    data_set.found_better = true;
    data_set.eval = eval;
    data_set.stored_path.assign(data_set.path.begin(), data_set.path.begin() + move_num);
    data_set.best_corner_position = corner_pos;
    data_set.best_edge_position = edge_pos;
  }
}

void check_position(uint64_t corner_pos, uint64_t edge_pos, int move_num, search_data &data_set)
{
  if (data_set.solved)
  {
    return;
  }
  uint64_t c_mask = 0b00001'00001'00001'00001'00001'00001'00001'00001;
  uint64_t e_mask = 0b00001'00001'00001'00001'00001'00001'00001'00001'00001'00001'00001'00001;
  uint64_t c_difference = corner_pos ^ SOLVED_CORNER;
  uint64_t e_difference = edge_pos ^ SOLVED_EDGE;
  uint64_t c_combined = c_difference | (c_difference >> 1) | (c_difference >> 2) | (c_difference >> 3) | (c_difference >> 4);
  uint64_t e_combined = e_difference | (e_difference >> 1) | (e_difference >> 2) | (e_difference >> 3) | (e_difference >> 4);

  int solved_pieces = __popcnt64((~c_combined) & c_mask) + __popcnt64((~e_combined) & e_mask);

  if (solved_pieces == 20)
  {
    data_set.solved = true;
    data_set.eval = 20000000 - move_num;
    data_set.best_corner_position = corner_pos;
    data_set.best_edge_position = edge_pos;
    data_set.stored_path.assign(data_set.path.begin(), data_set.path.begin() + move_num);
    return;
  }
  int eval = 100 * solved_pieces - move_num + 2400;
  if (!data_set.found) {
    data_set.found = backward_positions.find({corner_pos, edge_pos}) != backward_positions.end();
    if(data_set.found){eval = 1000000;}
  }
  
  if (eval > data_set.eval)
  {
    data_set.found_better = true;
    data_set.eval = eval;
    data_set.stored_path.assign(data_set.path.begin(), data_set.path.begin() + move_num);
    data_set.best_corner_position = corner_pos;
    data_set.best_edge_position = edge_pos;
  }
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

void turn_string(string move)
{
  int m;
  int index;
  switch (move[0])
  {
  case 'U':
    m = 0;
    break;
  case 'F':
    m = 1;
    break;
  case 'R':
    m = 2;
    break;
  case 'D':
    m = 3;
    break;
  case 'B':
    m = 4;
    break;
  case 'L':
    m = 5;
    break;
  }

  switch (move[1])
  {
  case '2':
    index = 2;
    break;
  case '\'':
    index = 0;
    break;
  default:
    index = 1;
    break;
  }
  turn(m, index, &corner_position, &edge_position);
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

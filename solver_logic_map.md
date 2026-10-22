# Logical map of your two-phase solver

This guide explains the saved `main.cpp` as inspected on 21 October 2026. It explains the search, not how coordinates are packed, indexed, loaded, or generated. The solver code was not changed to make this guide.

Every source link jumps to the relevant line. These line numbers describe this version; later edits can move them. The function names remain useful search targets in VS Code (`Ctrl+F`).

## Reading route

Read these sections in order on your first pass:

1. What the solver is trying to do.
2. The logical map.
3. The variables stored in `search_data`.
4. How `search` prepares the work.
5. Phase one: `check_domino` and `go_depth_domino`.
6. Phase two: `check_position` and `go_depth`.
7. The complete worked example.
8. Threads, path handling, and the limits of the search.

## 1. What the solver is trying to do

A complete solution has two parts:

```text
scrambled cube -- phase-one moves --> domino cube -- phase-two moves --> solved cube
```

A domino cube has the orientations required for phase two, and its four middle-slice edges are in the middle slice. The pieces can still be permuted incorrectly. Reaching domino therefore does not usually mean that the cube is solved.

Phase one can use all 18 face moves: three turn amounts for each of six faces.

Phase two uses only U, U', U2, D, D', D2, F2, R2, B2, L2. These moves keep a domino cube inside the phase-two group.

Your solver explores possible phase-one paths. Whenever one reaches domino, it attempts a phase-two finish. It keeps the shortest complete solution it finds among the candidates it explores.

It continues looking for other domino candidates after finding a complete solution.

## 2. Logical map

Source: [search entry point](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:324), [phase-one recursion](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:265), [phase-two recursion](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:300).

```text
main
 |
 | load tables once; prepare turning tables once
 | create a fresh search_data and scramble
 v
search
 |
 | read initial distance to domino
 | add domino_buffer to obtain the phase-one depth limit
 | reserve the working path
 |
 +-- already domino? --> run phase one from depth 0 in this thread
 |
 +-- otherwise ------> split the 18 possible first moves between 18 threads
                         |
                         v
                    go_depth_domino
                         |
                         v
                    check_domino
                         |
                         +-- 0: cannot reach domino within budget --> return
                         |
                         +-- 1: not domino yet --> try phase-one children
                         |
                         +-- 2: domino reached
                                  |
                                  | count this occurrence
                                  | choose maximum useful phase-two length
                                  | read phase-two lower bound
                                  v
                             for increasing phase-two limits
                                  |
                                  v
                               go_depth
                                  |
                                  v
                             check_position
                                  |
                                  +-- 0: lower bound too large --> return
                                  +-- 1: unsolved --> try allowed children
                                  +-- 2: solved --> save if shorter; unwind
                                  |
                             stop increasing limits after success
                                  |
                    return to PHASE ONE and explore more candidates
                         |
search joins all threads, chooses their shortest complete solution
 |
 v
main receives data.solved and data.stored_path
```

A `return` in a recursive function ends just that particular call. The caller resumes immediately after its recursive call. It does not automatically end the entire search.

## 3. The two pieces of cube state

Source: [initial states and search data](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:18).

| Name | Meaning in the search |
| --- | --- |
| `SOLVED_CORNER`, `SOLVED_EDGE` | The exact corner and edge states of the solved cube. |
| `corner_position`, `edge_position` | The globals holding the scramble that `main` passes to `search`. |
| `corner_search_pos`, `edge_search_pos` | The state at the current node in a recursive search. |
| `corner_pos`, `edge_pos` | Shorter parameter names for the same kind of state in the checking functions. |
| `corner_copy`, `edge_copy` | A child state: copies of the current state to which one move is applied. |

The recursive cube-state arguments are passed by value. A child gets its own state values. Turning the child's copies does not change the parent's cube state.

That is why the recursion does not need to undo a move when it returns:

```text
parent cube
  copy -> turn U -> explore -> discard child copies
  copy -> turn F -> explore -> discard child copies
  copy -> turn R -> explore -> discard child copies
```

## 4. Every variable in search_data

Source: [search_data](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:24).

`search_data &data_set` means that the function operates on the caller's actual search record. Changes to flags and vectors remain visible when the call returns. Each worker thread has a separate record; recursive calls within that worker share its record.

### solved

`bool solved = false;`

Means: this worker has saved at least one complete solution during the current search.

It remains true while that worker explores more domino candidates. It allows later candidates to be compared with the already saved solution.

It does not mean that every currently explored cube is solved.

### path

`vector<int> path;`

The working move list. Recursion overwrites entries as it visits different branches.

Only its current prefix is meaningful. Entries after the current move count can contain zeros from resizing or stale moves from previous branches.

For a current move count of 3:

```text
path:      [U, F2, R, ?, ?, ?, ...]
meaning:    current path   unused scratch space
```

`path.size()` is scratch-space capacity expressed as the vector's current length. It is not the length of the current solution.

### stored_path

`vector<int> stored_path;`

The best complete solution saved so far by this worker. Its size is an actual move count.

It is copied from the meaningful prefix of `path` when a shorter solution is found. Subsequent changes to `path` do not change this saved vector.

### best_path

`int best_path = 0;`

Despite the name, this stores the phase-one depth limit for this search. It is assigned `domino_depth + domino_buffer`.

It is not the length of the best complete solution. That length is `stored_path.size()` when `solved` is true.

`check_domino` uses `best_path` to work out how many phase-one moves remain.

### phase_start

`int phase_start = 0;`

The length of any existing saved prefix at the beginning of `search`.

For the normal fresh `search_data` in `main`, it is zero. The code also supports starting with a nonempty `stored_path`, provided the cube passed to `search` is already the cube after applying that prefix.

`check_domino` subtracts `phase_start` from the absolute move count to get the number of phase-one moves used in this search.

### phase_two_found

`bool phase_two_found = false;`

Means: the current phase-two depth-limited attempt found a complete solution.

It is reset to false before each phase-two attempt. When a solved cube is reached, it becomes true. The recursive phase-two callers see it and return without exploring further siblings.

This is different from `solved`:

| Flag | Remembers what? | Reset when? |
| --- | --- | --- |
| `solved` | A complete solution has been saved during this worker's search. | At the beginning of `search`. |
| `phase_two_found` | This particular phase-two attempt found a solution. | Before each phase-two depth-limit attempt. |

A worker can have `solved == true` and `phase_two_found == false`: it has an older saved solution and is now trying to improve it from another domino candidate.

### domino_states

`int domino_states = 0;`

Counts how many visited phase-one nodes were recognized as domino.

This is a count of occurrences, not a count of unique cube states. Different paths can reach the same state, and it is counted again. It is incremented even when the saved solution is already too short for this candidate to improve.

At the end, `search` adds the workers' counts together.

## 5. Buffer and depth vocabulary

Source: [buffer setting](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:15), [search preparation](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:324).

The saved setting when this guide was written is:

```cpp
constexpr int domino_buffer = 2;
```

It adds two moves to the initial shortest distance to domino. For an initial distance of 7, phase one can explore paths of length up to 9.

`static_assert` rejects a negative buffer at compile time.

The buffer does not mean ?always do two more moves after first reaching domino.? It increases the total phase-one budget measured from the search's starting cube. A branch can enter domino, leave it, and enter it again, if its total length fits the budget.

There are two different meanings of `depth` and `max_depth`, because both recursive functions have their own parameters:

| In which function? | `depth` | `max_depth` |
| --- | --- | --- |
| `go_depth_domino` | Phase-one moves already used. | Initial domino distance plus buffer. |
| `go_depth` | Phase-two moves already used from this domino candidate. | The current phase-two attempt's limit. |

Phase-two `depth` starts at zero for every candidate. It does not continue counting from phase one's `depth`.

## 6. search: preparing and dividing the work

Source: [search](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:324).

### Preserve a possible prefix

```cpp
data_set.path = data_set.stored_path;
int start = int(data_set.path.size());
```

Copies a possible existing prefix into the working path. New phase-one moves start at entry `start`.

In normal `main` usage the record is fresh, so both vectors are empty and `start == 0`.

### Set the phase-one budget

```cpp
int domino_depth = phase_one_distance(get_index_one(corner_search_pos, edge_search_pos));
int max_depth = domino_depth + domino_buffer;
data_set.best_path = max_depth;
data_set.phase_start = start;
```

Treat the table lookup as a question: ?What is the shortest distance from this cube to domino?? The indexing inside the call is outside this guide's scope.

`domino_depth` is that starting distance. `max_depth` adds the user's extra exploration allowance. `best_path` stores the same limit where `check_domino` can read it.

### Reset results and create scratch space

```cpp
data_set.solved = false;
data_set.phase_two_found = false;
data_set.domino_states = 0;
data_set.path.resize(start + max_depth + 18);
```

There is room for the existing prefix, the longest permitted phase-one path, and up to 18 phase-two moves.

Resizing does not claim that all those moves belong to a solution. It creates writable entries for recursion.

`stored_path` is not cleared here because it may contain the input prefix. Until `solved` becomes true, it should not be treated as a newly found complete solution.

### Special case: starting cube is already domino

```cpp
if (domino_depth == 0)
{
  go_depth_domino(0, max_depth, corner_search_pos, edge_search_pos, start, data_set);
  return;
}
```

Processes the starting cube itself as a domino candidate. It can still explore further phase-one moves if the buffer is nonzero.

This path uses the current thread instead of creating the 18 workers. Testing only after a first move would miss the zero-move domino candidate.

### Otherwise, split the first 18 moves

For each first move:

1. Copy the prepared `data_set` into that worker's record.
2. Write the first move at `path[start]`.
3. Copy the starting cube and apply that move.
4. Start the worker at phase-one `depth == 1`, because one move was already applied.

`workers[move]` holds the thread. `workers_data[move]` holds its private search record.

`ref(workers_data[move])` passes that actual record to the thread function by reference. Without the reference wrapper, `std::thread` would ordinarily store a copy of the argument rather than bind this non-const reference to the original record.

### Wait and choose the answer

`join()` waits for each worker to finish. Only after all joins does the parent inspect their results.

`best_worker = -1` means that no successful worker has been selected yet. The selection loop ignores unsuccessful workers and chooses the successful worker with the shortest `stored_path`.

On equal lengths, the earlier selected worker remains selected because the comparison uses `<`, not `<=`.

The winning record is copied into `data_set`. Finally, its domino count is replaced by the total across all workers.

## 7. check_domino: decide whether phase one can continue

Source: [check_domino](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:239).

It returns a small status code:

| Return value | Meaning |
| --- | --- |
| `0` | Cannot reach domino within the remaining phase-one budget. Stop this branch. |
| `1` | Not domino yet, but the branch can still fit the budget. |
| `2` | The current cube is domino. |

The central comparison is:

```cpp
distance > data_set.best_path - (move_num - data_set.phase_start)
```

Read the right side from the inside out:

1. `move_num` is the absolute number of meaningful moves in `path` at this node.
2. Subtract `phase_start` to remove any older prefix.
3. The result is the number of phase-one moves used.
4. Subtract that from `best_path` to obtain the remaining phase-one allowance.

Example: limit 9, prefix length 2, current absolute move count 8:

```text
phase-one moves used = 8 - 2 = 6
remaining allowance = 9 - 6 = 3
```

If the table says the current cube needs at least 4 moves to reach domino, this branch cannot fit. Return 0.

Equality is allowed: needing 3 with 3 remaining can still succeed.

If the distance is zero, return 2. Otherwise return 1.

## 8. go_depth_domino: visit phase-one nodes

Source: [go_depth_domino](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:265).

### Check the current node first

```cpp
int checked = check_domino(..., start + depth, data_set);
if (checked == 0)
  return;
```

`start + depth` converts phase-one depth into an absolute path length.

A rejected node produces no children. Its caller moves on to another branch.

### If this node is domino, attempt a finish

`++data_set.domino_states` counts the occurrence.

```cpp
int phase_two_start = start + depth;
```

This is the first path entry that phase two may write. Everything before it is the existing prefix plus this phase-one path.

```cpp
int phase_two_limit = 18;
```

This is the maximum allowed phase-two length before taking an existing solution into account. It is separate from `domino_buffer` and the phase-one depth limit.

### Use an existing solution to reduce work

```cpp
if (data_set.solved)
  phase_two_limit = min(phase_two_limit,
      int(data_set.stored_path.size()) - phase_two_start - 1);
```

Suppose this worker already saved a 20-move solution, and the current prefix through domino takes 9 moves.

An improvement must use at most 19 total moves. Phase two therefore has at most:

```text
20 - 9 - 1 = 10 moves
```

The `-1` requires a strictly shorter complete solution. An equally long answer does not replace the saved one.

`min` also keeps the limit at or below 18.

A negative limit is possible when the prefix is already too long. Then the following loop simply executes zero times.

### Increase the phase-two limit until success

```cpp
int distance = get_distance_two(corner_search_pos, edge_search_pos);
for (int limit = distance; limit <= phase_two_limit; ++limit)
{
  data_set.phase_two_found = false;
  go_depth(0, limit, ..., phase_two_start, -1, data_set);
  if (data_set.phase_two_found)
    break;
}
```

`distance` here is the phase-two lower bound. It is not necessarily the true number of moves needed.

Trying smaller limits would be pointless. Start at that bound; if no solution fits, increase the limit by one.

This is iterative deepening around a depth-first phase-two search.

The `0` passed to `go_depth` starts phase-two depth at zero. `-1` means there is no preceding phase-two face for move-skipping purposes.

`break` exits the loop of phase-two limits for this candidate. It does not exit phase one.

### Continue phase one after processing the candidate

The depth-limit test comes after the domino check:

```cpp
if (depth >= max_depth)
  return;
```

This order matters. A domino cube exactly at the phase-one limit must still be offered to phase two, even though no more phase-one moves are permitted.

If there is budget left, loop over all 18 moves. For each move:

```cpp
data_set.path[start + depth] = move;
uint64_t corner_copy = corner_search_pos, edge_copy = edge_search_pos;
turn(move / 3, move % 3, &corner_copy, &edge_copy);
go_depth_domino(depth + 1, max_depth, corner_copy, edge_copy, start, data_set);
```

Write the child move, create the child cube, and recurse one level deeper. After it returns, the next iteration overwrites the same working path entry with another move.

This phase-one loop does not skip repeated faces or duplicate states. It explores different move sequences, including sequences reaching the same cube.

## 9. What get_distance_two means to the search

Source: [phase-two lower bound](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:229).

It asks three tables for their distances and takes the largest value.

The tables each see only part of the full phase-two problem. Their answers are lower bounds for a complete finish. If they return 8, 10, and 9, the complete solution cannot take fewer than 10 moves.

Use the maximum, not the sum: a single cube move can improve several parts simultaneously.

Even if all three entries are zero, the search still checks the actual cube against the exact solved states. The full-state check is the final success test.

How the three indices are calculated is deliberately omitted here.

## 10. check_position: decide whether phase two can continue

Source: [check_position](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:249).

This function uses the same status convention as `check_domino`:

| Return value | Meaning |
| --- | --- |
| `0` | Lower bound exceeds the remaining phase-two allowance. |
| `1` | Cube is unsolved, but may still be solvable within this attempt. |
| `2` | Cube is fully solved. |

### Reject a branch that cannot fit

```cpp
if (get_distance_two(corner_pos, edge_pos) > remaining)
  return 0;
```

`remaining` is passed as `max_depth - depth` by phase two.

For an attempt limited to 12 moves at depth 5, there are 7 moves left. A lower bound of 8 rejects this branch. A bound of 7 allows it.

### Check the actual cube

```cpp
if (corner_pos != SOLVED_CORNER || edge_pos != SOLVED_EDGE)
  return 1;
```

`||` means OR. If either the corner state or the edge state is wrong, the cube is not completely solved.

Only when both match does execution reach the solution-saving block.

### Tell the current attempt to stop

```cpp
data_set.phase_two_found = true;
```

The phase-two recursion will propagate this success back to the caller. This flag is set even if the found solution would not improve the saved answer.

### Save only an improvement

```cpp
if (!data_set.solved || move_num < int(data_set.stored_path.size()))
```

`!data_set.solved` means no complete answer has yet been saved in this search record. In that case, save the first answer.

Otherwise, save only when `move_num` is smaller than the saved solution length.

Here `move_num` includes the entire meaningful path: any old prefix, phase one, and phase two.

```cpp
data_set.solved = true;
data_set.stored_path.assign(data_set.path.begin(),
                            data_set.path.begin() + move_num);
```

`assign(first, last)` replaces the saved vector with the entries beginning at `first` and ending just before `last`.

For `move_num == 12`, it copies entries 0 through 11. It does not copy entry 12 or the unused tail of the scratch path.

This creates a separate copy. Searching another branch can overwrite `path` without destroying `stored_path`.

Finally, `return 2` reports that this particular cube is solved.

## 11. go_depth: explore a phase-two attempt

Source: [go_depth](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:300).

### Parameters

| Parameter | Meaning |
| --- | --- |
| `depth` | Phase-two moves already applied from this candidate. |
| `max_depth` | Current phase-two attempt's move limit. |
| `corner_search_pos`, `edge_search_pos` | Current full cube state. |
| `start` | Absolute path entry where this phase-two finish begins. |
| `last_move` | Previous phase-two face number, or -1 at the root. |
| `data_set` | This worker's shared search record. |

`last_move` stores a face number 0 through 5, not a full move code 0 through 17.

### Check before expanding

```cpp
int checked = check_position(..., start + depth,
                             max_depth - depth, data_set);
if (checked == 0 || checked == 2 || depth >= max_depth)
  return;
```

Stop for any of these reasons:

1. The lower bound cannot fit.
2. The cube is solved.
3. This attempt's depth limit has been reached.

Checking before the depth-limit return allows a solved cube exactly at the limit to be recognized.

### Loop over faces and amounts

The outer `move` loop runs over face numbers:

| Face number | Face |
| --- | --- |
| 0 | U |
| 1 | F |
| 2 | R |
| 3 | D |
| 4 | B |
| 5 | L |

The inner `index` loop runs over turn amounts: 0 is counterclockwise, 1 is clockwise, 2 is a half turn, following the convention in your turning code.

```cpp
if (last_move >= 0 && (last_move == move || last_move + 3 == move))
  continue;
```

`continue` skips the current face and tries the next one.

The same face twice is unnecessary in a shortest finish: adjacent turns of one face combine into one turn or cancel.

Opposite faces commute. U then D has the same result as D then U. The `last_move + 3 == move` rule skips one ordering of each adjacent opposite pair: U then D, F then B, and R then L. The reverse ordering remains available.

The `last_move >= 0` guard means the root sentinel -1 does not trigger face skipping.

```cpp
if (move % 3 != 0 && index != 2)
  continue;
```

Only face numbers 0 and 3 have `move % 3 == 0`: U and D. Those allow all three turn amounts. Every other face allows only `index == 2`, a half turn.

### Store the move and visit its child

```cpp
data_set.path[start + depth] = move * 3 + index;
```

This converts the face number and turn amount into the same 0?17 move-code format used by the saved solution.

The child cube is copied and turned, then recursion runs with `depth + 1` and `last_move == move`.

```cpp
if (data_set.phase_two_found)
  return;
```

After a successful child returns, this caller also returns. Every ancestor does the same until the search reaches the loop that launched the phase-two attempt.

This is how one success stops the whole current phase-two attempt without stopping the phase-one enumeration.

## 12. A complete worked example

Source: [search](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:324), [phase one](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:265), [phase two](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:300).

Assume a fresh search record, initial domino distance 7, and buffer 2.

### Preparation

```text
start = 0
phase_start = 0
domino_depth = 7
max_depth in phase one = 9
best_path = 9
path.size() = 0 + 9 + 18 = 27
solved = false
```

The solver launches 18 first-move workers. Follow one worker.

### A phase-one branch is rejected

At depth 6, the current table distance is 4:

```text
remaining phase-one allowance = 9 - 6 = 3
4 > 3 --> return 0 --> no children for this node
```

### Another branch reaches domino

At depth 8, the table distance is zero:

```text
checked = 2
domino_states increases by 1
phase_two_start = 0 + 8 = 8
phase_two_limit = 18 because no answer is saved yet
```

Suppose the phase-two lower bound is 9.

The solver tries phase-two limits 9, then 10, and so on until it succeeds or reaches 18. Suppose the first solution appears at 11.

### Save the complete answer

At phase-two depth 11:

```text
move_num = start of phase two + its depth = 8 + 11 = 19
phase_two_found = true
solved = true
stored_path receives path[0] through path[18]
stored_path.size() = 19
```

The phase-two callers unwind. The increasing-limit loop breaks. Phase one continues exploring.

### A later domino candidate has a shorter prefix

Suppose another branch reaches domino after 7 moves. To improve the 19-move saved answer:

```text
phase_two_limit = min(18, 19 - 7 - 1) = 11
```

If this candidate has lower bound 10, try phase-two limits 10 and 11. A 10-move finish produces a 17-move complete answer, which replaces the old 19-move answer.

### A candidate cannot improve

Suppose a later candidate uses 9 phase-one moves, the saved answer is now 17 moves, and its phase-two lower bound is 8:

```text
maximum useful phase-two length = 17 - 9 - 1 = 7
starting limit = 8
8 <= 7 is false
```

The phase-two loop runs zero times. The occurrence is still counted in `domino_states`, and phase one continues if it has any remaining allowance.

### Finish the threaded search

All workers finish their phase-one trees. `search` waits for them and compares complete solution lengths.

If their best answers have lengths 19, 17, and 18, the 17-move worker is selected. A worker with no solution is ignored.

## 13. What start means in each function

Source: [phase-one recursion](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:265), [phase-two recursion](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:300).

The name is reused, but its value has a different role in the two phases:

```text
path: [old prefix] [phase-one moves] [phase-two moves] [unused entries]
       |            |                |
       0            phase-one start  phase-two start
```

In phase one, `start` points just after the old prefix.

In phase two, `start` points just after the old prefix AND the current phase-one path. It receives `phase_two_start` from the caller.

Example with prefix length 2 and phase-one length 7:

```text
phase-one start = 2
phase-two start = 2 + 7 = 9
```

At phase-two depth 3, `start + depth == 12`. That means the cube already has 12 meaningful moves leading to it. If another move is allowed, it is written to `path[12]`, and the child has 13 meaningful moves.

The state at depth zero exists before any new move is written. This is why the same expression can be the current path length and the index where the next move belongs.

## 14. Threads and shared information

Source: [worker storage](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:46), [thread launch and merge](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:347).

There are at most 18 worker threads from this search call, one per possible first phase-one move. Recursive calls do not create more threads.

Each worker:

- Reads the same pruning tables.
- Uses its own `workers_data` record.
- Uses cube-state values local to its recursive calls.
- Saves and improves its own complete answer.

The workers do not share a live best solution length. A 17-move solution found by one worker does not immediately reduce another worker's phase-two limits. Their answers are compared only after joining.

The thread-local solution bounds described earlier therefore apply within a worker.

The global worker arrays also mean the current `search` function is designed for one top-level search call at a time. It is not an interface for launching several independent `search` calls concurrently.

## 15. main: using the answer and recording time

Source: [main](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:71).

Loading happens once, before the repeated searches. `tables()` prepares move operations once.

The loop creates a fresh `search_data data` each time, generates a scramble, and calls `search`.

If `data.solved` is true, `data.stored_path` contains the complete answer for that scramble. This `main` counts it and adds its length; it does not print each move or apply the saved solution to the global scramble.

| Variable in main | Meaning |
| --- | --- |
| `start` | A clock reading, unrelated to the recursive path-offset variable named `start`. |
| `repeat` | Number of scrambles to process; currently 1000. |
| `i` | Which repetition is being processed, starting at zero. |
| `data` | Fresh search record for this scramble. |
| `solved_count` | Number of repetitions reporting a complete saved solution. |
| `avg_move_count` | Sum of saved solution lengths, despite the name suggesting an average. |
| `elapsed` | Duration from the clock reading through the repeated scramble/search/output loop. |

The timer begins after loading and move-table preparation. The printed time excludes those startup steps. It includes scramble generation and the progress output inside the loop.

The final average is the sum divided by `solved_count`. The `if` guard prevents dividing by zero.

## 16. What this search does and does not promise

Source: [phase-one limit](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:328), [phase-two attempts](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:282).

For a chosen phase-one path, phase two increases limits from an admissible lower bound. Its first success is a shortest phase-two finish for that candidate under the allowed phase-two moves. Once a saved answer exists, it may skip candidates or limits that cannot improve it.

The solver retains the shortest complete answer it finds across the phase-one paths it explores and the workers' results.

It does not guarantee the globally shortest unrestricted cube solution. A better complete solution might require a phase-one prefix longer than the initial domino distance plus your buffer. Increasing the buffer expands that search space and can improve the result, at the cost of more work.

Phase one visits domino occurrences throughout its allowed depth range, including the final depth. It can continue after first reaching domino and later leave or re-enter the group. This is possible because the phase-one recursion does not return immediately after attempting phase two.

There is no deduplication of phase-one states. `domino_states` therefore describes visited occurrences, not distinct endpoints.

## 17. Quick lookup table

| If you want to understand? | Read? |
| --- | --- |
| Where extra exploration is configured | [domino_buffer](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:15) |
| Where search results and flags live | [search_data](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:24) |
| How the search starts and chooses a winner | [search](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:324) |
| Why a phase-one branch stops | [check_domino](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:239) |
| Where reaching domino launches phase two | [go_depth_domino](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:265) |
| How the three phase-two distances are combined | [get_distance_two](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:229) |
| Why a phase-two branch stops or saves an answer | [check_position](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:249) |
| Which phase-two moves are explored | [go_depth](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:300) |
| How the final saved path is used | [main](/C:/Users/Dominik/Desktop/solver_c++/main.cpp:71) |

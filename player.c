// add the needed C libraries below
#include <stdbool.h> // boolean logic
#include <stdlib.h>	 // rand, malloc, free, ...
#include <stdio.h>

// look at the file below for the definition of the direction type
// .h must not be modified!
#include "pacman_dec.h"
#include "pacman_def.h"

// put the student names below (mandatory)
const char *student_name = "Ezequiel FRIDEL ESCALONA";

// put the prototypes of your additional functions/procedures below
// Macros
#define print_boolean(b) printf("%s", b ? "true" : "false")
#define ui unsigned int

/* Functions from the math standard library */
#ifndef max
#define max(a, b) a > b ? a : b
#endif

#ifndef min
#define min(a, b) a < b ? a : b
#endif

#ifndef abs
#define abs(x) x < 0 ? -x : x
#endif

// Tuning constants
#define DANGER_HORIZON        8 // number of future turns during which the ghosts are taken into account
#define REVERSE_PENALTY       4	// extra cost (in moves) of a U-turn, so that pacman keeps its course
#define ENERGY_MARGIN         2	// energy rounds kept in reserve before the ghosts become dangerous again
#define ENERGY_DETOUR        10	// an energizer is kept for emergencies: it counts as this many moves farther
#define UNREACHED       1000000	// "infinite" distance: the cell has not been reached
#define UNKNOWN 	         -1	// value of a survival not computed yet

// Constants (never modified, so can't be considered as variables)
static const int DX[4] = {  0, 1, 0, -1 };
static const int DY[4] = { -1, 0, 1,  0 };

// Types and structures
typedef struct { int x, y; } Position;

// Everything the searches need to know about the current turn, gathered in one
// structure so that it can be passed as a single parameter (no global variable)
typedef struct
{
	char **map;			// the map given by the game engine
	int xsize, ysize;	// its dimensions
	bool energy;		// is pacman in energy mode?
	int energy_left;	// number of remaining rounds in energy mode
	int **ghost_dist;	// danger map: number of moves the nearest ghost needs to reach each cell
	int **memo;			// survivals already computed: memo[step][y * xsize + x]
} Game;

// Functions
static void directionprinter(direction d);

static bool is_valid_direction(direction d, bool north, bool east, bool south, bool west);
static bool is_ghost(char cell);
static bool is_walkable(char cell);
static bool is_safe(const Game *game, Position pos, int step);

static Position neighbor(Position pos, int d, int xsize, int ysize);

static int survival(const Game *game, Position pos, int step);

static void ghost_flood(const Game *game, Position pos, int step);
static void backtrack(const Game *game, Position pos, int step, int **dist, int *best);

int random_choice_weighted(int *weights, int size);
int apply_weight(int map_value);

// Matrix utils
int **create_matrix(int rows, int cols);
void fill_matrix(int **matrix, int rows, int cols, int value);
void free_matrix(int **matrix, int rows);

// Print utils
void print_int_arr(int *arr, int size);
void print_matrix(int **matrix, int rows, int cols);

// change the pacman function below to build your own player
// your new pacman function can use as many additional functions/procedures as needed; put the code of these functions/procedures *AFTER* the pacman function

/*
 * Strategy of the player :
 *   1. Danger map: for each cell, the number of moves the nearest ghost needs to
 *      reach it (ghost_flood).
 *   2. Survival: for each possible move, how many turns pacman can surely stay
 *      alive after it, whatever the ghosts do. A move that leads into a dead
 *      end or between two ghosts gets a low score.
 *   3. Objective: among the moves that keep pacman alive the longest, the one
 *      that reaches the nearest dot by a path where no ghost can wait for
 *      pacman.
 */
direction pacman(
	char **map,					  // the map as a dynamic array of strings, ie of arrays of chars
	int xsize,					  // number of columns of the map
	int ysize,					  // number of lines of the map
	int x,						  // x-position of pacman in the map
	int y,						  // y-position of pacman in the map
	direction lastdirection,	  // last move made by pacman (see pacman.h for the direction type; lastdirection value is -1 at the beginning of the game
	bool energy,				  // is pacman in energy mode?
	int remainingenergymoderounds // number of remaining rounds in energy mode, if energy mode is true
)
{
	direction d = NORTH;	// the direction to return
	Position me = { x, y }; // position of pacman

	Position up = neighbor(me, NORTH, xsize, ysize);
	Position right = neighbor(me, EAST, xsize, ysize);
	Position down = neighbor(me, SOUTH, xsize, ysize);
	Position left = neighbor(me, WEST, xsize, ysize);

	bool north = is_walkable(map[up.y][up.x]);		// can pacman go north?
	bool east = is_walkable(map[right.y][right.x]); // can pacman go east?
	bool south = is_walkable(map[down.y][down.x]);  // can pacman go south?
	bool west = is_walkable(map[left.y][left.x]);	// can pacman go west?

	// debug
	if (DEBUG)
	{
		printf("Pacman can go: ");

		if (north)
		{
			directionprinter(NORTH);
			printf(" ");
		}
		if (east)
		{
			directionprinter(EAST);
			printf(" ");
		}
		if (south)
		{
			directionprinter(SOUTH);
			printf(" ");
		}
		if (west) directionprinter(WEST);

		printf("\n");
	}

	// Default answer: the first possible direction
	if (north) d = NORTH;
	else if (east) d = EAST;
	else if (south) d = SOUTH;
	else if (west) d = WEST;

	// Working matrices, allocated at each call (and freed before returning)
	int **ghost_dist = create_matrix(ysize, xsize);					// danger map
	int **dist = create_matrix(ysize, xsize);						// distances computed by the backtracking
	int **memo = create_matrix(DANGER_HORIZON + 1, xsize * ysize); // one line per future turn

	// Memory allocation failed
	if (ghost_dist == NULL || dist == NULL || memo == NULL)
	{
		free_matrix(ghost_dist, ysize);
		free_matrix(dist, ysize);
		free_matrix(memo, DANGER_HORIZON + 1);

		return d;
	}

	// No survival has been computed yet
	fill_matrix(memo, DANGER_HORIZON + 1, xsize * ysize, UNKNOWN);

	Game game = { map, xsize, ysize, energy, remainingenergymoderounds, ghost_dist, memo };

	// 1. Danger map
	fill_matrix(ghost_dist, ysize, xsize, UNREACHED);

	for (int gy = 0; gy < ysize; gy += 1)
		for (int gx = 0; gx < xsize; gx += 1)
			if (is_ghost(map[gy][gx]) && !energy)
				ghost_flood(&game, (Position){ gx, gy }, 0);

	// Define U-turn as the opposite last direction
	int reverse = ((int)(lastdirection) == -1) ? -1 : ((int)(lastdirection) + 2) % 4;

	// 2. Every possible move is evaluated using best_alive, best_cost and best_ghost
	bool found = false;
	int best_alive = 0, best_cost = 0, best_ghost = 0;

	for (int k = 0; k < 4 /* 4 directions */; k += 1)
	{
		if (!is_valid_direction((direction)(k), north, east, south, west)) continue;

		Position next = neighbor(me, k, xsize, ysize);

		// a) Survival
		int alive = 0;
		if (is_safe(&game, next, 1)) alive = survival(&game, next, 1);

		// b) Objective
		int cost = UNREACHED;
		fill_matrix(dist, ysize, xsize, UNREACHED);
		dist[y][x] = 0;
		backtrack(&game, next, 1, dist, &cost);

		// A U-turn must be clearly better to be chosen
		if (k == reverse) cost += REVERSE_PENALTY;

		int ghost_steps = ghost_dist[next.y][next.x];

		if (DEBUG)
		{
			directionprinter((direction)(k));
			printf(": survival %d, cost %d, ghost at %d\n", alive, cost, ghost_steps);
		}

		// c) Comparison
		bool better = false
			|| !found
			|| alive > best_alive
			|| (alive == best_alive && cost < best_cost)
			|| (alive == best_alive && cost == best_cost && ghost_steps > best_ghost);

		if (better)
		{
			found = true;
			d = (direction)(k);

			best_alive = alive;
			best_cost = cost;
			best_ghost = ghost_steps;
		}
	}

	// Free the working matrices
	free_matrix(ghost_dist, ysize);
	free_matrix(dist, ysize);
	free_matrix(memo, DANGER_HORIZON + 1);

	// debug
	if (DEBUG)
	{
		printf("Next direction: ");
		directionprinter(d);
		printf("\n");
	}

	// answer to the game engine
	return d;
}

// the code of your additional functions/procedures must be put below
static void directionprinter(direction d)
{
	switch (d) {
		case NORTH: printf("NORTH"); break;
		case EAST:  printf("EAST");  break;
		case SOUTH: printf("SOUTH"); break;
		case WEST:  printf("WEST");  break;
	}
}

static inline bool is_valid_direction(direction d, bool north, bool east, bool south, bool west)
{
	return false
		|| (north && d == NORTH)
		|| (east && d == EAST)
		|| (south && d == SOUTH)
		|| (west && d == WEST)
	;
}

static inline bool is_ghost(char cell)
{
	return false
		|| (cell == GHOST1)
		|| (cell == GHOST2)
		|| (cell == GHOST3)
		|| (cell == GHOST4)
	;
}

static inline bool is_walkable(char cell)
{
	return cell != WALL && cell != DOOR;
}

/*
 * Neighbor of a cell in a direction, on a torus: leaving the map on one side
 * brings back on the opposite side.
 */
static Position neighbor(Position pos, int d, int xsize, int ysize)
{
	Position next = {
		.x = (pos.x + DX[d] + xsize) % xsize,
		.y = (pos.y + DY[d] + ysize) % ysize,
	};

	return next;
}

static bool is_safe(const Game *game, Position pos, int step)
{
	// Too far in the future: no constraint
	if (step > DANGER_HORIZON) return true;
	// Energy mode still active when pacman gets there
	if (game->energy && step + ENERGY_MARGIN < game->energy_left) return true;
	// Pacman must get there before the nearest ghost
	return game->ghost_dist[pos.y][pos.x] > step;
}

/*
 * Danger map: distance (in moves) from the ghost standing on the start cell to
 * every cell it can reach within DANGER_HORIZON moves.
 */
static void ghost_flood(const Game *game, Position pos, int step)
{
	// The ghosts cannot cross walls (unlike pacman, they can cross their door)
	if (game->map[pos.y][pos.x] == WALL) return;

	// A ghost already reaches this cell in fewer (or as many) moves: going on
	// would only give larger distances
	if (game->ghost_dist[pos.y][pos.x] <= step) return;

	game->ghost_dist[pos.y][pos.x] = step;

	// Beyond the horizon the exact distance is useless (see is_safe)
	if (step >= DANGER_HORIZON) return;

	// Spread to the four neighbors, one move further
	for (int d = 0; d < 4; d += 1)
		ghost_flood(game, neighbor(pos, d, game->xsize, game->ysize), step + 1);
}

/*
 * Survival: how many turns (at most DANGER_HORIZON) can pacman surely stay alive
 * once it is on cell pos after step moves?
 */
static int survival(const Game *game, Position pos, int step)
{
	// Pacman survives until the horizon, or gets energy: it's enough
	if (step >= DANGER_HORIZON) return DANGER_HORIZON;
	if (game->map[pos.y][pos.x] == ENERGY) return DANGER_HORIZON;

	// Already computed for this cell and this step
	int *known = &game->memo[step][pos.y * game->xsize + pos.x];
	if (*known != UNKNOWN) return *known;

	int best = step;

	for (int d = 0; d < 4 && best < DANGER_HORIZON; d += 1)
	{
		Position next = neighbor(pos, d, game->xsize, game->ysize);

		// Impossible or dangerous move: this branch is abandoned
		if (!is_walkable(game->map[next.y][next.x])) continue;
		if (!is_safe(game, next, step + 1)) continue;

		// Keep the longest survival among all the moves
		int reached = survival(game, next, step + 1);
		best = max(best, reached);
	}

	*known = best;
	return best;
}

static void backtrack(const Game *game, Position pos, int step, int **dist, int *best)
{
	if (!is_walkable(game->map[pos.y][pos.x])) return;

	// Branch and bound:
	if (step >= *best) return;
	// Shorter path already found
	if (dist[pos.y][pos.x] <= step) return;
	// A ghost could be on this cell when pacman gets there
	if (!is_safe(game, pos, step)) return;

	dist[pos.y][pos.x] = step;

	char cell = game->map[pos.y][pos.x];

	// A dot is reached: it is the nearest objective found so far (step < *best)
	if (cell == VIRGIN_PATH) { *best = step; return; }

	// An energizer is kept for emergencies
	if (cell == ENERGY) *best = min(*best, step + ENERGY_DETOUR);

	// Otherwise, try to extend the path in the four directions
	for (int d = 0; d < 4; d += 1)
		backtrack(game, neighbor(pos, d, game->xsize, game->ysize), step + 1, dist, best);
}

int random_choice_weighted(int *weights, int size)
{
	// Get the offset (minimum) to use, in order to compute with positive values only
	int offset = weights[0];

	for (int i = 1; i < size; i += 1)
		if (weights[i] < offset) offset = weights[i];

	// Raise every value to be positive
	ui *positive_weights = (ui *)malloc(size * sizeof(int));
	if (positive_weights == NULL) return -1;

	ui total = 0;

	for (int i = 0; i < size; i += 1)
	{
		positive_weights[i] = (ui)(weights[i] + offset - 1);
		total += positive_weights[i];
	}

	// Get a random value applying weights
	ui random_value = (ui)(rand() + (int)(total)) % total;
	if (random_value == 0) random_value += 1; // avoid reaching negative/minimum values

	for (int i = 0; i < size; i += 1)
	{
		if (random_value < positive_weights[i])
		{
			free(positive_weights);
			return i;
		}

		random_value -= positive_weights[i];
	}

	free(positive_weights);
	return -1; // should not reach here
}

int apply_weight(int map_value)
{
	if (map_value == VIRGIN_PATH) return 5;
	if (map_value == ENERGY) return 3;
	if (map_value == PATH) return 1;

	if (map_value == GHOST1
		|| map_value == GHOST2
		|| map_value == GHOST3
		|| map_value == GHOST4
	) return -1;

	return 0;
}

// Matrix utils
int **create_matrix(int rows, int cols)
{
	int **matrix = (int **)malloc(rows * sizeof(int *));
	if (matrix == NULL) return (int **)(NULL);

	for (int i = 0; i < rows; i += 1)
	{
		matrix[i] = (int *)calloc(cols, sizeof(int));

		// Allocation failure: free the lines already allocated
		if (matrix[i] == NULL)
		{
			free_matrix(matrix, i);
			return (int **)(NULL);
		}
	}

	return matrix;
}

void fill_matrix(int **matrix, int rows, int cols, int value)
{
	for (int i = 0; i < rows; i += 1)
		for (int j = 0; j < cols; j += 1)
			matrix[i][j] = value;
}

void free_matrix(int **matrix, int rows)
{
	if (matrix == NULL) return;

	for (int i = 0; i < rows; i += 1) free(matrix[i]);
	free(matrix);
}

// Print utils
void print_int_arr(int *arr, int size)
{
	printf("[");

	for (int i = 0; i < size;)
	{
		printf("%d", arr[i]);
		if (++i != size) printf(", ");
	}

	printf("]\n");
}

void print_matrix(int **matrix, int rows, int cols)
{
	printf("[\n");

	for (int i = 0; i < rows; i += 1)
	{
		printf("  [");

		for (int j = 0; j < cols; j += 1)
		{
			printf("%d", matrix[i][j]);
			if (j < cols - 1) printf(", ");
		}

		printf("]");

		if (i < rows - 1) printf(",");
		printf("\n");
	}

	printf("]\n");
}

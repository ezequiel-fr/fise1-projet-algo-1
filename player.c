// add the needed C libraries below
#include <stdbool.h> // boolean logic
#include <stdlib.h>	 // rand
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
#define max(a, b) ((a) > (b) ? (a) : (b))
#endif

#ifndef min
#define min(a, b) ((a) < (b) ? (a) : (b))
#endif

#ifndef abs
#define abs(a) ((a) < 0 ? -(a) : (a))
#endif

// Types and structures
typedef struct Position { int x, y; } Position;

// Constants (never modified, so can't be considered as variables)
static inline const int DX[4] = {  0, 1, 0, -1 };
static inline const int DY[4] = { -1, 0, 1,  0 };

static inline const ui BACKTRACK_MAX_LEVEL = 10; // maximum number of backtracking levels

// Functions
static void directionprinter(direction d);
static bool is_valid_direction(direction d, bool north, bool east, bool south, bool west);
static bool is_ghost(char cell);

int random_choice_weighted(int *weights, int size);
int apply_weight(int map_value);

bool backtrack(Position pos, Position obj, char **map, int xsize, int ysize, int level,
	           bool **visited, Position *path, ui *path_len);

static Position manhattan_dist(Position a, Position b, int xsize, int ysize);

// Matrix utils
int **create_matrix(int rows, int cols);
void free_matrix(int **matrix, int rows);

// Print utils
void print_int_arr(int *arr, int size);
void print_matrix(int **matrix, int rows, int cols);

// change the pacman function below to build your own player
// your new pacman function can use as many additional functions/procedures as needed; put the code of these functions/procedures *AFTER* the pacman function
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
	direction d;		// the direction to return

	bool north = false; // indicate whether pacman can go north; no by default
	bool east = false;	// indicate whether pacman can go east; no by default
	bool south = false; // indicate whether pacman can go south; no by default
	bool west = false;	// indicate whether pacman can go west; no by default

	bool ok = false;	// turn true when a valid direction is randomly chosen

	// Backtracking variables
	bool **visited = NULL;
	Position path[BACKTRACK_MAX_LEVEL];

	ui path_len = 0;

	// can pacman go north?
	if (y == 0 || (y > 0 && map[y - 1][x] != WALL && map[y - 1][x] != DOOR))
		north = true;
	// can pacman go east?
	if (x == xsize - 1 || (x < xsize - 1 && map[y][x + 1] != WALL && map[y][x + 1] != DOOR))
		east = true;
	// can pacman go south?
	if (y == ysize - 1 || (y < ysize - 1 && map[y + 1][x] != WALL && map[y + 1][x] != DOOR))
		south = true;
	// can pacman go west?
	if (x == 0 || (x > 0 && map[y][x - 1] != WALL && map[y][x - 1] != DOOR))
		west = true;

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

	// Check if there is a ghost in the adjacent cells
	bool ghost_present = false;

	if (north && is_ghost(map[y - 1][x])) ghost_present = true;
	else if (east && is_ghost(map[y][x + 1])) ghost_present = true;
	else if (south && is_ghost(map[y + 1][x])) ghost_present = true;
	else if (west && is_ghost(map[y][x - 1])) ghost_present = true;

	// If there's a ghost in the adjacent cells, pacman will go in the opposite direction
	// of the last move, ignoring the other possible directions.
	if (ghost_present && !energy)
	{
		if (lastdirection == NORTH && south) d = SOUTH;
		else if (lastdirection == EAST && west) d = WEST;
		else if (lastdirection == SOUTH && north) d = NORTH;
		else if (lastdirection == WEST && east) d = EAST;
		// If the opposite direction is not valid, choose a random valid direction
		else do
		{
			d = rand() % 4; // direction = enum compass that C maps NORTH to 0, EAST to 1,...
			if (is_valid_direction(d, north, east, south, west)) ok = true;
		} while (!ok);

		return d; // return the chosen direction immediately
	}

	// guess a direction among the allowed four, until a valid choice is made
	do
	{
		d = rand() % 4; // direction = enum compass that C maps NORTH to 0, EAST to 1,...

		// 1st addition: avoid going back in the opposite direction of the last move

		// 2nd addition: the presence of a ghost or a wall in the opposite direction of the
		// last move is not enough to avoid going back, because the ghost may have moved away

		bool is_opposite = false;

		if (north && lastdirection == NORTH && d == SOUTH) is_opposite = true;
		else if (east && lastdirection == EAST && d == WEST) is_opposite = true;
		else if (south && lastdirection == SOUTH && d == NORTH) is_opposite = true;
		else if (west && lastdirection == WEST && d == EAST) is_opposite = true;

		if (ghost_present && !is_opposite)
		{
			// force pacman to go in the opposite direction of the last move
			d = (lastdirection + 2) % 4;
			ok = true;
		}
		else if (is_opposite)
		{
			// force pacman to go in the same direction as the last move
			d = lastdirection;
			ok = true;
		}

		if (is_valid_direction(d, north, east, south, west)) ok = true;
	} while (!ok);

	// Check that there's no ghost in a radius of n cells around pacman, and if
	// there is, try to escape it by going in the opposite direction of the
	// last move, if possible (if not, try to find an energizer).
	static const ui RADIUS_CONSIDERED = 4;

	Position neighbors_top_left = {
		.x = max(0, x - RADIUS_CONSIDERED),
		.y = (y - RADIUS_CONSIDERED + ysize) % ysize,
	};
	Position neighbors_bottom_right = {
		.x = (x + RADIUS_CONSIDERED) >= xsize ? xsize - 1 : x + RADIUS_CONSIDERED,
		.y = (y + RADIUS_CONSIDERED) % ysize,
	};

	ui width_considered =
		neighbors_bottom_right.x - neighbors_top_left.x + 1;
	ui height_considered =
		(neighbors_bottom_right.y - neighbors_top_left.y + 1 + ysize) % ysize;

	for (int i = 0; i < height_considered * width_considered; i += 1)
	{
		int nx = neighbors_top_left.x + (i % width_considered);
		int ny = (neighbors_top_left.y + (i / width_considered)) % ysize;

		break;

		if (is_ghost(map[ny][nx]) && !energy)
		{
			// If a ghost is found, try to escape it by going in the opposite direction of the last move
			if (lastdirection == NORTH && south) d = SOUTH;
			else if (lastdirection == EAST && west) d = WEST;
			else if (lastdirection == SOUTH && north) d = NORTH;
			else if (lastdirection == WEST && east) d = EAST;
			else
			{
				// If the opposite direction is not valid, try to find an energizer
				d = rand() % 4;

				if (!is_valid_direction(d, north, east, south, west))
				{
					// If the random direction is not valid, choose a valid direction
					if (north) d = NORTH;
					else if (east) d = EAST;
					else if (south) d = SOUTH;
					else if (west) d = WEST;
				}
			}

			// return the chosen direction immediately
			return d;
		}
	}

	// Backtracking method to find the path to the nearest energizer or dot
	visited = (bool **)create_matrix(ysize, xsize);

	// Try to find the nearest object in the region around the player,
	// in a snail pattern, starting from the player's position and expanding outwards
	int i = 0;
	bool object_found = false;

	direction dir = NORTH;
	Position obj_pos = { x, y };

	while (!object_found && i < BACKTRACK_MAX_LEVEL)
	{
		// Move arround the player in a snail pattern, checking each position for an object
		switch (dir)
		{
			case NORTH:
				if (obj_pos.x == 0) dir += 1;
				else obj_pos.x -= 1;
			break;

			case EAST:
				if (obj_pos.y == ysize - 1) dir += 1;
				else obj_pos.y += 1;
			break;

			case SOUTH:
				if (obj_pos.x == xsize - 1) dir += 1;
				else obj_pos.x += 1;
			break;

			case WEST:
				if (obj_pos.y == 0) dir += 1;
				else obj_pos.y -= 1;
			break;

			default: break; // Default guard
		}

		// Check if the current position contains an object (dot or energizer)
		char cell = map[obj_pos.y][obj_pos.x];
		if (cell == VIRGIN_PATH || cell == ENERGY) object_found = true;

		// Increment i and wrap around the direction if it exceeds 3
		i += 1;
		dir %= 4;
	}

	// If an object was found, backtrack to find the path to it
	if (object_found)
	{
		Position start_pos = { x, y };

		if (backtrack(start_pos, obj_pos, map, xsize, ysize, BACKTRACK_MAX_LEVEL, visited, path, &path_len))
		{
			// If a path was found, set the direction to the first step in the path
			if (path_len > 1)
			{
				Position next_step = path[1];

				if (next_step.x < x) d = WEST;
				else if (next_step.x > x) d = EAST;
				else if (next_step.y < y) d = NORTH;
				else if (next_step.y > y) d = SOUTH;
			}
		}
	}

	// Free backtracking variables
	free_matrix((int **)(visited), ysize);
	path_len = 0;

	// debug
	if (DEBUG)
	{
		if (x > 1 && x < xsize - 1 && y > 1 && y < ysize - 1)
		{
			printf("Alentours : %c\n", map[x - 1][y]);
			printf("Alentours : %c\n", map[x][y - 1]);
			printf("Alentours : %c\n", map[x + 1][y]);
			printf("Alentours : %c\n", map[x][y + 1]);
		}

		// printf("Last direction: ");
		// directionprinter(lastdirection);
		// printf("\n");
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

int random_choice_weighted(int *weights, int size)
{
	// Get the offset (minimum) to use, in order to compute with positive values only
	int offset = weights[0];

	for (int i = 1; i < size; i += 1)
		if (weights[i] < offset) offset = weights[i];

	// Raise every value to be positive
	ui *positive_weights = (ui *)malloc(size * sizeof(int));
	ui total = 0;

	for (int i = 0; i < size; i += 1)
	{
		positive_weights[i] = weights[i] + offset - 1;
		total += positive_weights[i];
	}

	// Get a random value applying weights
	int random_value = rand() % total;
	if (random_value == 0) random_value += 1; // avoid reaching negative/minimum values

	for (int i = 0; i < size; i += 1)
	{
		if (random_value < positive_weights[i]) return i;
		random_value -= positive_weights[i];
	}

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

bool backtrack(Position pos, Position obj, char **map, int xsize, int ysize, int level,
			   bool **visited, Position *path, ui *path_len)
{
	// Check if the level of backtracking has reached 0
	if (level <= 0) return false; // (security case)

	visited[pos.y][pos.x] = true;
	path[(*path_len)++] = pos;

	if (pos.x == obj.x && pos.y == obj.y)
		return true;

	for (int i = 0; i < 4; i += 1)
	{
		int nx = (pos.x + DX[i] + xsize) % xsize;
		int ny = (pos.y + DY[i] + ysize) % ysize;

        // skip walls, the ghost door, and cells already on the current path
        if (map[ny][nx] == WALL || map[ny][nx] == DOOR || visited[ny][nx]) continue;

		if (backtrack(
			(Position){ nx, ny }, obj, map, xsize, ysize,
			level - 1, visited, path, path_len
		)) return true;
	}

	// Go back in the backtracking
	(*path_len) -= 1;
	visited[pos.y][pos.x] = false;

	return false;
}

static Position manhattan_dist(Position a, Position b, int xsize, int ysize)
{
	int dist_x = abs(a.x - b.x);
	int dist_y = abs(a.y - b.y);

	return (Position){
		.x = min(dist_x, xsize - dist_x),
		.y = min(dist_y, ysize - dist_y)
	};
}

// Matrix utils
int **create_matrix(int rows, int cols)
{
	int **matrix = (int **)malloc(rows * sizeof(int *));

	for (int i = 0; i < rows; i += 1)
		matrix[i] = (int *)calloc(cols, sizeof(int));

	return matrix;
}

void free_matrix(int **matrix, int rows)
{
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

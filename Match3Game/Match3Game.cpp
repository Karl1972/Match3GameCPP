#include "raylib.h"
#include <vector>
#include <cstdlib>
#include <ctime>

const int GRID_SIZE = 12;
const int CELL_SIZE = 60;
const int SCREEN_WIDTH = GRID_SIZE * CELL_SIZE + 200;
const int SCREEN_HEIGHT = GRID_SIZE * CELL_SIZE + 100;
const int NUM_COLORS = 6;
const float SWAP_SPEED = 0.04f;  // Più lento per effetto Candy Crush
const float FALL_SPEED = 10.0f;

enum GameState { IDLE, SELECTED, SWAPPING, SWAPPING_BACK, MATCHING, DESTROYING, FALLING };

struct Particle {
	float x, y;
	float vx, vy;
	float life;
	float maxLife;
	Color color;
	float size;
};

struct Cell {
	int color;
	float offsetX;
	float offsetY;
	bool marked;
	bool falling;
	float scale;  // Per animazione di distruzione
	float alpha;  // Per fade out
};

struct Selection {
	int row;
	int col;
};

class Match3Game {
private:
	Cell grid[GRID_SIZE][GRID_SIZE];
	GameState state;
	Selection selected;
	Selection target;
	int score;
	float swapProgress;
	float matchDelay;
	float destroyTimer;
	bool validSwap;
	Color colors[NUM_COLORS];
	std::vector<Particle> particles;
	int combo;
	float comboTimer;

	void initColors() {
		colors[0] = RED;
		colors[1] = BLUE;
		colors[2] = GREEN;
		colors[3] = YELLOW;
		colors[4] = PURPLE;
		colors[5] = ORANGE;
	}

	void initGrid() {
		for (int i = 0; i < GRID_SIZE; i++) {
			for (int j = 0; j < GRID_SIZE; j++) {
				grid[i][j].color = rand() % NUM_COLORS;
				grid[i][j].offsetX = 0;
				grid[i][j].offsetY = 0;
				grid[i][j].marked = false;
				grid[i][j].falling = false;
				grid[i][j].scale = 1.0f;
				grid[i][j].alpha = 1.0f;
			}
		}
		// Rimuovi match iniziali
		bool hasMatches = true;
		while (hasMatches) {
			hasMatches = false;
			for (int i = 0; i < GRID_SIZE; i++) {
				for (int j = 0; j < GRID_SIZE; j++) {
					if (checkMatchesAt(i, j)) {
						grid[i][j].color = rand() % NUM_COLORS;
						hasMatches = true;
					}
				}
			}
		}
	}

	void createParticles(int row, int col, Color color) {
		int x = col * CELL_SIZE + CELL_SIZE / 2;
		int y = row * CELL_SIZE + CELL_SIZE / 2;

		// Crea 15-20 particelle per ogni gemma distrutta
		int numParticles = 30 + rand() % 6;
		for (int i = 0; i < numParticles; i++) {
			Particle p;
			p.x = x;
			p.y = y;

			// Velocità casuali in tutte le direzioni
			float angle = (rand() % 360) * DEG2RAD;
			float speed = 50 + rand() % 100;
			p.vx = cos(angle) * speed;
			p.vy = sin(angle) * speed;

			p.life = 1.0f;
			p.maxLife = 0.5f + (rand() % 100) / 200.0f;
			p.color = color;
			p.size = 3 + rand() % 4;

			particles.push_back(p);
		}
	}

	void updateParticles(float dt) {
		for (int i = particles.size() - 1; i >= 0; i--) {
			particles[i].x += particles[i].vx * dt;
			particles[i].y += particles[i].vy * dt;
			particles[i].vy += 300 * dt; // Gravità
			particles[i].life -= dt / particles[i].maxLife;

			if (particles[i].life <= 0) {
				particles.erase(particles.begin() + i);
			}
		}
	}

	bool isValid(int row, int col) {
		return row >= 0 && row < GRID_SIZE && col >= 0 && col < GRID_SIZE;
	}

	bool areAdjacent(Selection a, Selection b) {
		int diffRow = abs(a.row - b.row);
		int diffCol = abs(a.col - b.col);
		return (diffRow == 1 && diffCol == 0) || (diffRow == 0 && diffCol == 1);
	}

	void swap(int r1, int c1, int r2, int c2) {
		int temp = grid[r1][c1].color;
		grid[r1][c1].color = grid[r2][c2].color;
		grid[r2][c2].color = temp;
	}

	bool checkMatchesAt(int row, int col) {
		int color = grid[row][col].color;
		if (color < 0) return false;

		// Controlla orizzontale
		int horizCount = 1;
		int left = col - 1;
		while (left >= 0 && grid[row][left].color == color) {
			horizCount++;
			left--;
		}
		int right = col + 1;
		while (right < GRID_SIZE && grid[row][right].color == color) {
			horizCount++;
			right++;
		}

		// Controlla verticale
		int vertCount = 1;
		int up = row - 1;
		while (up >= 0 && grid[up][col].color == color) {
			vertCount++;
			up--;
		}
		int down = row + 1;
		while (down < GRID_SIZE && grid[down][col].color == color) {
			vertCount++;
			down++;
		}

		return horizCount >= 3 || vertCount >= 3;
	}

	bool checkAllMatches(bool markOnly) {
		bool found = false;

		// Reset marks
		for (int i = 0; i < GRID_SIZE; i++) {
			for (int j = 0; j < GRID_SIZE; j++) {
				grid[i][j].marked = false;
			}
		}

		// Trova tutti i match
		for (int i = 0; i < GRID_SIZE; i++) {
			for (int j = 0; j < GRID_SIZE; j++) {
				int color = grid[i][j].color;
				if (color < 0) continue;

				// Check orizzontale
				if (j <= GRID_SIZE - 3) {
					if (grid[i][j].color == grid[i][j + 1].color &&
						grid[i][j].color == grid[i][j + 2].color) {
						grid[i][j].marked = true;
						grid[i][j + 1].marked = true;
						grid[i][j + 2].marked = true;
						found = true;
					}
				}

				// Check verticale
				if (i <= GRID_SIZE - 3) {
					if (grid[i][j].color == grid[i + 1][j].color &&
						grid[i][j].color == grid[i + 2][j].color) {
						grid[i][j].marked = true;
						grid[i + 1][j].marked = true;
						grid[i + 2][j].marked = true;
						found = true;
					}
				}
			}
		}

		return found;
	}

	void removeMatches() {
		int matchCount = 0;
		for (int i = 0; i < GRID_SIZE; i++) {
			for (int j = 0; j < GRID_SIZE; j++) {
				if (grid[i][j].marked) {
					// Crea particelle
					createParticles(i, j, colors[grid[i][j].color]);

					grid[i][j].color = -1;
					grid[i][j].marked = false;
					grid[i][j].scale = 1.0f;
					grid[i][j].alpha = 1.0f;
					matchCount++;

					// Punteggio con combo
					score += 10 * combo;
				}
			}
		}

		if (matchCount > 0) {
			combo++;
			comboTimer = 2.0f;
		}
	}

	void applyGravity() {
		for (int col = 0; col < GRID_SIZE; col++) {
			int emptyRow = GRID_SIZE - 1;
			for (int row = GRID_SIZE - 1; row >= 0; row--) {
				if (grid[row][col].color != -1) {
					if (row != emptyRow) {
						grid[emptyRow][col].color = grid[row][col].color;
						grid[row][col].color = -1;
					}
					emptyRow--;
				}
			}
		}
	}

	void fillGrid() {
		for (int i = 0; i < GRID_SIZE; i++) {
			for (int j = 0; j < GRID_SIZE; j++) {
				if (grid[i][j].color == -1) {
					grid[i][j].color = rand() % NUM_COLORS;
				}
			}
		}
	}

public:
	Match3Game() {
		srand(time(NULL));
		initColors();
		initGrid();
		state = IDLE;
		score = 0;
		selected.row = -1;
		selected.col = -1;
		swapProgress = 0;
		matchDelay = 0;
		destroyTimer = 0;
		validSwap = false;
		combo = 1;
		comboTimer = 0;
	}

	void Update() {
		float dt = GetFrameTime();

		// Aggiorna particelle
		updateParticles(dt);

		// Aggiorna combo timer
		if (comboTimer > 0) {
			comboTimer -= dt;
			if (comboTimer <= 0) {
				combo = 1;
			}
		}

		if (state == IDLE) {
			if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
				Vector2 mousePos = GetMousePosition();
				int col = mousePos.x / CELL_SIZE;
				int row = mousePos.y / CELL_SIZE;

				if (isValid(row, col)) {
					selected.row = row;
					selected.col = col;
					state = SELECTED;
				}
			}
		}
		else if (state == SELECTED) {
			if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
				Vector2 mousePos = GetMousePosition();
				int col = mousePos.x / CELL_SIZE;
				int row = mousePos.y / CELL_SIZE;

				if (isValid(row, col)) {
					if (row == selected.row && col == selected.col) {
						// Deseleziona
						selected.row = -1;
						selected.col = -1;
						state = IDLE;
					}
					else if (areAdjacent(selected, { row, col })) {
						// Inizia animazione swap
						target.row = row;
						target.col = col;
						swapProgress = 0;
						state = SWAPPING;
					}
				}
			}
		}
		else if (state == SWAPPING) {
			swapProgress += SWAP_SPEED;

			// Calcola offset per animazione
			int dx = target.col - selected.col;
			int dy = target.row - selected.row;

			grid[selected.row][selected.col].offsetX = dx * CELL_SIZE * swapProgress;
			grid[selected.row][selected.col].offsetY = dy * CELL_SIZE * swapProgress;
			grid[target.row][target.col].offsetX = -dx * CELL_SIZE * swapProgress;
			grid[target.row][target.col].offsetY = -dy * CELL_SIZE * swapProgress;

			if (swapProgress >= 1.0f) {
				// Reset offset
				grid[selected.row][selected.col].offsetX = 0;
				grid[selected.row][selected.col].offsetY = 0;
				grid[target.row][target.col].offsetX = 0;
				grid[target.row][target.col].offsetY = 0;

				// Esegui swap
				swap(selected.row, selected.col, target.row, target.col);

				// Controlla se crea match
				if (checkMatchesAt(selected.row, selected.col) ||
					checkMatchesAt(target.row, target.col)) {
					validSwap = true;
					matchDelay = 0.3f;
					state = MATCHING;
				}
				else {
					validSwap = false;
					swapProgress = 0;
					state = SWAPPING_BACK;
				}
			}
		}
		else if (state == SWAPPING_BACK) {
			swapProgress += SWAP_SPEED;

			// Animazione di ritorno
			int dx = target.col - selected.col;
			int dy = target.row - selected.row;

			grid[selected.row][selected.col].offsetX = dx * CELL_SIZE * (1.0f - swapProgress);
			grid[selected.row][selected.col].offsetY = dy * CELL_SIZE * (1.0f - swapProgress);
			grid[target.row][target.col].offsetX = -dx * CELL_SIZE * (1.0f - swapProgress);
			grid[target.row][target.col].offsetY = -dy * CELL_SIZE * (1.0f - swapProgress);

			if (swapProgress >= 1.0f) {
				grid[selected.row][selected.col].offsetX = 0;
				grid[selected.row][selected.col].offsetY = 0;
				grid[target.row][target.col].offsetX = 0;
				grid[target.row][target.col].offsetY = 0;

				// Ri-scambia
				swap(selected.row, selected.col, target.row, target.col);

				selected.row = -1;
				selected.col = -1;
				state = IDLE;
			}
		}
		else if (state == MATCHING) {
			matchDelay -= dt;
			if (matchDelay <= 0) {
				if (checkAllMatches(false)) {
					// Inizia animazione di distruzione
					destroyTimer = 0.4f; // Durata animazione distruzione
					state = DESTROYING;
				}
				else {
					selected.row = -1;
					selected.col = -1;
					state = IDLE;
				}
			}
		}
		else if (state == DESTROYING) {
			destroyTimer -= dt;

			// Anima la scala e alpha delle gemme marcate
			float progress = 1.0f - (destroyTimer / 0.4f);
			for (int i = 0; i < GRID_SIZE; i++) {
				for (int j = 0; j < GRID_SIZE; j++) {
					if (grid[i][j].marked) {
						// Scale da 1.0 a 1.5 poi a 0
						if (progress < 0.3f) {
							grid[i][j].scale = 1.0f + progress * 1.67f; // Da 1 a 1.5
						}
						else {
							grid[i][j].scale = 1.5f - (progress - 0.3f) * 2.14f; // Da 1.5 a 0
						}
						grid[i][j].alpha = 1.0f - progress;
					}
				}
			}

			if (destroyTimer <= 0) {
				// Rimuovi le gemme e crea particelle
				removeMatches();
				applyGravity();
				fillGrid();
				matchDelay = 0.5f;
				state = MATCHING;
			}
		}
	}

	void Draw() {
		BeginDrawing();
		ClearBackground(DARKGRAY);

		// Disegna la griglia
		for (int i = 0; i < GRID_SIZE; i++) {
			for (int j = 0; j < GRID_SIZE; j++) {
				int x = j * CELL_SIZE;
				int y = i * CELL_SIZE;

				DrawRectangle(x + 2, y + 2, CELL_SIZE - 4, CELL_SIZE - 4, GRAY);

				if (grid[i][j].color >= 0) {
					// Applica offset per animazioni
					float drawX = x + CELL_SIZE / 2 + grid[i][j].offsetX;
					float drawY = y + CELL_SIZE / 2 + grid[i][j].offsetY;

					// Disegna gemma con effetto pulsante se selezionata
					float radius = (CELL_SIZE / 2 - 8) * grid[i][j].scale;
					if (state == SELECTED && i == selected.row && j == selected.col) {
						radius += sin(GetTime() * 8) * 3;
					}

					// Applica alpha per fade out
					Color gemColor = colors[grid[i][j].color];
					gemColor.a = (unsigned char)(255 * grid[i][j].alpha);

					DrawCircle(drawX, drawY, radius, gemColor);

					// Bordo bianco per le gemme (se non in distruzione)
					if (grid[i][j].alpha > 0.5f) {
						Color borderColor = WHITE;
						borderColor.a = gemColor.a;
						DrawCircleLines(drawX, drawY, radius, borderColor);
					}
				}

				// Evidenzia la cella selezionata
				if (state == SELECTED && i == selected.row && j == selected.col) {
					DrawRectangleLines(x + 2, y + 2, CELL_SIZE - 4, CELL_SIZE - 4, YELLOW);
					DrawRectangleLines(x + 4, y + 4, CELL_SIZE - 8, CELL_SIZE - 8, YELLOW);
				}
			}
		}

		// Disegna particelle sopra tutto
		for (const auto& p : particles) {
			Color pColor = p.color;
			pColor.a = (unsigned char)(255 * p.life);
			DrawCircle(p.x, p.y, p.size * p.life, pColor);
		}

		// Disegna il punteggio e istruzioni
		DrawText("MATCH-3", GRID_SIZE * CELL_SIZE + 20, 20, 30, WHITE);
		DrawText(TextFormat("Punteggio: %d", score),
			GRID_SIZE * CELL_SIZE + 20, 80, 20, YELLOW);

		// Mostra combo
		if (combo > 1 && comboTimer > 0) {
			float comboScale = 1.0f + sin(GetTime() * 10) * 0.1f;
			DrawText(TextFormat("COMBO x%d!", combo),
				GRID_SIZE * CELL_SIZE + 20, 120, 20 * comboScale, ORANGE);
		}

		DrawText("Come giocare:", GRID_SIZE * CELL_SIZE + 20, 170, 18, WHITE);
		DrawText("1. Clicca una", GRID_SIZE * CELL_SIZE + 20, 200, 16, LIGHTGRAY);
		DrawText("   gemma", GRID_SIZE * CELL_SIZE + 20, 220, 16, LIGHTGRAY);
		DrawText("2. Clicca una", GRID_SIZE * CELL_SIZE + 20, 250, 16, LIGHTGRAY);
		DrawText("   adiacente", GRID_SIZE * CELL_SIZE + 20, 270, 16, LIGHTGRAY);
		DrawText("3. Fai match", GRID_SIZE * CELL_SIZE + 20, 300, 16, LIGHTGRAY);
		DrawText("   di 3+!", GRID_SIZE * CELL_SIZE + 20, 320, 16, LIGHTGRAY);

		// Mostra stato
		const char* stateText = "";
		Color stateColor = GREEN;
		if (state == SELECTED) {
			stateText = "Gemma selezionata!";
			stateColor = YELLOW;
		}
		else if (state == SWAPPING) {
			stateText = "Scambio...";
			stateColor = SKYBLUE;
		}
		else if (state == SWAPPING_BACK) {
			stateText = "Swap non valido!";
			stateColor = RED;
		}
		else if (state == MATCHING || state == DESTROYING) {
			stateText = "Match trovato!";
			stateColor = GREEN;
		}

		if (stateText[0] != '\0') {
			DrawText(stateText, GRID_SIZE * CELL_SIZE + 20, 370, 14, stateColor);
		}

		EndDrawing();
	}
};

int main() {
	InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Match-3 Game");
	SetTargetFPS(60);

	Match3Game game;

	while (!WindowShouldClose()) {
		game.Update();
		game.Draw();
	}

	CloseWindow();
	return 0;
}
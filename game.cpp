// ============================================================================
//  RUSH HOUR (Programming Fundamentals - CS07)
//  Muhammad Rumaan (260201080) & Somia Iqbal (260201018)
//
//  Simple version: only variables, arrays, functions, conditions and loops.
// ============================================================================

#include "util.h"
#include <iostream>
#include <fstream>
#include <string>
#include <cstdlib>

using namespace std;

// ============================================================================
//  CONSTANTS
// ============================================================================

const int GRID_SIZE = 20;
const int CELL_SIZE = 36;
const int BOARD_X = 20;
const int BOARD_Y = 55;
const int HUD_X = 760;

// Board cell types
const int ROAD = 0;
const int BUILDING = 1;
const int TREE = 2;
const int BOX = 3;

// Taxi types
const int YELLOW_TAXI = 0;
const int RED_TAXI = 1;

const int MAX_CARS = 20;
const int MAX_PASSENGERS = 5;
const int MAX_HIGHSCORES = 5;
const int GAME_TIME_MS = 180000;
const int WIN_SCORE = 100;

// Screens
const int MAIN_MENU = 0;
const int LEADERBOARD = 1;
const int SETUP = 2;
const int HELP = 3;
const int PLAYING = 4;
const int GAMEOVER = 5;

// Direction vectors: Up, Right, Down, Left
const int dRow[4] = { -1, 0, 1, 0 };
const int dCol[4] = { 0, 1, 0, -1 };

// ============================================================================
//  GLOBAL VARIABLES
// ============================================================================

int currentScreen = MAIN_MENU;

// Board
int board[GRID_SIZE][GRID_SIZE];

// Player taxi (simple variables)
int taxiRow = 0;
int taxiCol = 0;
int taxiColor = 0;
bool taxiCarrying = false;
int taxiDestRow = -1;
int taxiDestCol = -1;
int taxiHitCooldown = 0;

// Traffic cars (parallel arrays: index i = car i)
int carRow[MAX_CARS];
int carCol[MAX_CARS];
int carDir[MAX_CARS];
int carColor[MAX_CARS];
bool carActive[MAX_CARS];
int carOvertakeTimer[MAX_CARS];

// Passengers (parallel arrays)
int pasRow[MAX_PASSENGERS];
int pasCol[MAX_PASSENGERS];
int pasDestRow[MAX_PASSENGERS];
int pasDestCol[MAX_PASSENGERS];
bool pasActive[MAX_PASSENGERS];

// Leaderboard
string highNames[MAX_HIGHSCORES];
int highScores[MAX_HIGHSCORES];
int highCount = 0;

// Game stats
string playerName = "";
int selectedColorChoice = 0;   // 0 = Yellow, 1 = Red, 2 = Random
int score = 0;
int passengersDropped = 0;
int overtakesCount = 0;
int activeCarCount = 4;
int elapsedMs = 0;
bool autoMode = false;
bool scoreSaved = false;

int trafficMoveInterval = 6;
int trafficTickCounter = 0;
int autoTickCounter = 0;

string statusMessage = "Welcome! Pick up passengers with SPACE.";
int statusTimer = 0;

// Auto-drive shortest path
int pathRows[400];
int pathCols[400];
int pathLength = 0;

// ============================================================================
//  FUNCTION PROTOTYPES
// ============================================================================

void loadHighScores();
void saveHighScores(string name, int newScore);
bool boardIsConnected();
void generateBoard();
bool isCarAt(int r, int c, int ignoreIndex);
bool isPassengerAt(int r, int c);
bool isCellFree(int r, int c);
int countPassengers();
void spawnPassenger(int index);
void spawnCar(int index);
void updateStatus(string msg);
void initNewGame();
void checkOvertake();
void movePlayer(int dr, int dc);
void handleSpace();
void moveTrafficCars();
bool findPath(int startR, int startC, int goalR, int goalC, bool avoidCars);
void autoDriveStep();

int screenX(int col);
int screenY(int row);
void drawBoard();
void drawAutoPath();
void drawObstacles();
void drawPassengers();
void drawCars();
void drawTaxi();
void drawHUD();
void drawMainMenu();
void drawLeaderboard();
void drawSetup();
void drawHelp();
void drawGameOver();

// ============================================================================
//  HIGH SCORES (file handling)
// ============================================================================

void loadHighScores() {
    highCount = 0;
    for (int i = 0; i < MAX_HIGHSCORES; i++) {
        highNames[i] = "---";
        highScores[i] = 0;
    }

    ifstream inFile("highscores.txt");
    if (!inFile.is_open()) {
        return;
    }

    string n;
    int s;
    while (highCount < MAX_HIGHSCORES && (inFile >> n >> s)) {
        highNames[highCount] = n;
        highScores[highCount] = s;
        highCount++;
    }
    inFile.close();
}

void saveHighScores(string name, int newScore) {
    if (name == "") {
        name = "Driver";
    }
    for (int i = 0; i < (int)name.size(); i++) {
        if (name[i] == ' ') {
            name[i] = '_';
        }
    }

    // Temporary arrays with room for one extra entry
    string tempNames[MAX_HIGHSCORES + 1];
    int tempScores[MAX_HIGHSCORES + 1];
    int total = highCount;

    for (int i = 0; i < total; i++) {
        tempNames[i] = highNames[i];
        tempScores[i] = highScores[i];
    }
    tempNames[total] = name;
    tempScores[total] = newScore;
    total++;

    // Bubble sort (highest first)
    for (int i = 0; i < total - 1; i++) {
        for (int j = 0; j < total - i - 1; j++) {
            if (tempScores[j] < tempScores[j + 1]) {
                int t = tempScores[j];
                tempScores[j] = tempScores[j + 1];
                tempScores[j + 1] = t;

                string tn = tempNames[j];
                tempNames[j] = tempNames[j + 1];
                tempNames[j + 1] = tn;
            }
        }
    }

    if (total > MAX_HIGHSCORES) {
        highCount = MAX_HIGHSCORES;
    } else {
        highCount = total;
    }
    for (int i = 0; i < highCount; i++) {
        highNames[i] = tempNames[i];
        highScores[i] = tempScores[i];
    }

    ofstream outFile("highscores.txt");
    if (outFile.is_open()) {
        for (int i = 0; i < highCount; i++) {
            outFile << highNames[i] << " " << highScores[i] << "\n";
        }
        outFile.close();
    }
}

// ============================================================================
//  BOARD GENERATION (35% buildings, every road cell reachable)
// ============================================================================

// Checks that all 4 corners are roads and all road cells connect to (0,0)
bool boardIsConnected() {
    if (board[0][0] != ROAD || board[0][GRID_SIZE - 1] != ROAD ||
        board[GRID_SIZE - 1][0] != ROAD || board[GRID_SIZE - 1][GRID_SIZE - 1] != ROAD) {
        return false;
    }

    bool visited[GRID_SIZE][GRID_SIZE];
    int qR[400];
    int qC[400];
    for (int r = 0; r < GRID_SIZE; r++) {
        for (int c = 0; c < GRID_SIZE; c++) {
            visited[r][c] = false;
        }
    }

    int front = 0;
    int rear = 0;
    qR[rear] = 0;
    qC[rear] = 0;
    rear++;
    visited[0][0] = true;

    while (front < rear) {
        int cr = qR[front];
        int cc = qC[front];
        front++;

        for (int d = 0; d < 4; d++) {
            int nr = cr + dRow[d];
            int nc = cc + dCol[d];
            if (nr >= 0 && nr < GRID_SIZE && nc >= 0 && nc < GRID_SIZE) {
                if (!visited[nr][nc] && board[nr][nc] == ROAD) {
                    visited[nr][nc] = true;
                    qR[rear] = nr;
                    qC[rear] = nc;
                    rear++;
                }
            }
        }
    }

    for (int r = 0; r < GRID_SIZE; r++) {
        for (int c = 0; c < GRID_SIZE; c++) {
            if (board[r][c] == ROAD && !visited[r][c]) {
                return false;
            }
        }
    }
    return true;
}

void generateBoard() {
    for (int r = 0; r < GRID_SIZE; r++) {
        for (int c = 0; c < GRID_SIZE; c++) {
            board[r][c] = ROAD;
        }
    }

    // List of cells where a building may go (not corners / start area)
    int candR[400];
    int candC[400];
    int candCount = 0;
    for (int r = 0; r < GRID_SIZE; r++) {
        for (int c = 0; c < GRID_SIZE; c++) {
            if ((r == 0 && c == 0) || (r == 0 && c == 1) || (r == 1 && c == 0) ||
                (r == 0 && c == GRID_SIZE - 1) ||
                (r == GRID_SIZE - 1 && c == 0) ||
                (r == GRID_SIZE - 1 && c == GRID_SIZE - 1)) {
                continue;
            }
            candR[candCount] = r;
            candC[candCount] = c;
            candCount++;
        }
    }

    // Shuffle the list
    for (int i = candCount - 1; i > 0; i--) {
        int j = (int)GetRandInRange(0, i + 1);
        int tr = candR[i];
        candR[i] = candR[j];
        candR[j] = tr;
        int tc = candC[i];
        candC[i] = candC[j];
        candC[j] = tc;
    }

    // Place 140 buildings (35% of 400) if the board stays connected
    int placed = 0;
    for (int i = 0; i < candCount && placed < 140; i++) {
        board[candR[i]][candC[i]] = BUILDING;
        if (boardIsConnected()) {
            placed++;
        } else {
            board[candR[i]][candC[i]] = ROAD;
        }
    }

    // Place 14 obstacles (alternating tree and box)
    int obsPlaced = 0;
    int tries = 0;
    while (obsPlaced < 14 && tries < 300) {
        tries++;
        int r = (int)GetRandInRange(0, GRID_SIZE);
        int c = (int)GetRandInRange(0, GRID_SIZE);
        if (r + c <= 2 ||
            (r == 0 && c == GRID_SIZE - 1) ||
            (r == GRID_SIZE - 1 && c == 0) ||
            (r == GRID_SIZE - 1 && c == GRID_SIZE - 1)) {
            continue;
        }
        if (board[r][c] == ROAD) {
            if (obsPlaced % 2 == 0) {
                board[r][c] = TREE;
            } else {
                board[r][c] = BOX;
            }
            if (boardIsConnected()) {
                obsPlaced++;
            } else {
                board[r][c] = ROAD;
            }
        }
    }
}
// ============================================================================
//  HELPERS & SPAWNING
// ============================================================================

bool isCarAt(int r, int c, int ignoreIndex) {
    for (int i = 0; i < activeCarCount; i++) {
        if (i == ignoreIndex) continue;
        if (carActive[i] && carRow[i] == r && carCol[i] == c) {
            return true;
        }
    }
    return false;
}

bool isPassengerAt(int r, int c) {
    for (int i = 0; i < MAX_PASSENGERS; i++) {
        if (pasActive[i] && pasRow[i] == r && pasCol[i] == c) {
            return true;
        }
    }
    return false;
}

bool isCellFree(int r, int c) {
    if (r < 0 || r >= GRID_SIZE || c < 0 || c >= GRID_SIZE) return false;
    if (board[r][c] != ROAD) return false;
    if (taxiRow == r && taxiCol == c) return false;
    if (isCarAt(r, c, -1)) return false;
    if (isPassengerAt(r, c)) return false;
    return true;
}

int countPassengers() {
    int count = 0;
    for (int i = 0; i < MAX_PASSENGERS; i++) {
        if (pasActive[i]) count++;
    }
    return count;
}

void spawnPassenger(int index) {
    int pr = 0;
    int pc = 0;
    for (int tries = 0; tries < 500; tries++) {
        pr = (int)GetRandInRange(0, GRID_SIZE);
        pc = (int)GetRandInRange(0, GRID_SIZE);
        if (isCellFree(pr, pc)) break;
    }

    int dr = 0;
    int dc = 0;
    for (int tries = 0; tries < 500; tries++) {
        dr = (int)GetRandInRange(0, GRID_SIZE);
        dc = (int)GetRandInRange(0, GRID_SIZE);
        if (board[dr][dc] == ROAD && !(dr == pr && dc == pc)) break;
    }

    pasRow[index] = pr;
    pasCol[index] = pc;
    pasDestRow[index] = dr;
    pasDestCol[index] = dc;
    pasActive[index] = true;
}

void spawnCar(int index) {
    // Traffic cars are never RED or YELLOW
    int allowedColors[6] = { BLUE, CYAN, PURPLE, DARK_ORANGE, MAGENTA, TEAL };

    int cr = 0;
    int cc = 0;
    for (int tries = 0; tries < 500; tries++) {
        cr = (int)GetRandInRange(0, GRID_SIZE);
        cc = (int)GetRandInRange(0, GRID_SIZE);
        if (cr + cc <= 2) continue;
        if (isCellFree(cr, cc)) break;
    }

    carRow[index] = cr;
    carCol[index] = cc;
    carDir[index] = (int)GetRandInRange(0, 4);
    carColor[index] = allowedColors[index % 6];
    carActive[index] = true;
    carOvertakeTimer[index] = 0;
}

void updateStatus(string msg) {
    statusMessage = msg;
    statusTimer = 60;
}

void initNewGame() {
    generateBoard();

    int finalColor = selectedColorChoice;
    if (finalColor == 2) {
        finalColor = (int)GetRandInRange(0, 2);
    }

    taxiRow = 0;
    taxiCol = 0;
    taxiColor = finalColor;
    taxiCarrying = false;
    taxiDestRow = -1;
    taxiDestCol = -1;
    taxiHitCooldown = 0;

    score = 0;
    passengersDropped = 0;
    overtakesCount = 0;
    activeCarCount = 4;
    elapsedMs = 0;
    autoMode = false;
    scoreSaved = false;
    trafficMoveInterval = 6;
    trafficTickCounter = 0;
    autoTickCounter = 0;
    pathLength = 0;

    for (int i = 0; i < MAX_CARS; i++) {
        carActive[i] = false;
    }
    for (int i = 0; i < MAX_PASSENGERS; i++) {
        pasActive[i] = false;
    }

    for (int i = 0; i < activeCarCount; i++) {
        spawnCar(i);
    }
    for (int i = 0; i < 4; i++) {
        spawnPassenger(i);
    }

    updateStatus("Drive! Press SPACE near a passenger.");
}
// ============================================================================
//  GAMEPLAY
// ============================================================================

void checkOvertake() {
    for (int i = 0; i < activeCarCount; i++) {
        if (!carActive[i] || carOvertakeTimer[i] > 0) continue;

        int dr = ABS(taxiRow - carRow[i]);
        int dc = ABS(taxiCol - carCol[i]);

        if ((dr == 1 && dc == 0) || (dr == 0 && dc == 1)) {
            score += 1;
            overtakesCount++;
            carOvertakeTimer[i] = 25;
            updateStatus("Overtake! +1 point");
        }
    }
}

void movePlayer(int dr, int dc) {
    int nr = taxiRow + dr;
    int nc = taxiCol + dc;

    if (nr < 0 || nr >= GRID_SIZE || nc < 0 || nc >= GRID_SIZE) {
        return;
    }
    if (board[nr][nc] == BUILDING) {
        return;
    }

    // Tree or box
    if (board[nr][nc] == TREE || board[nr][nc] == BOX) {
        if (taxiHitCooldown == 0) {
            int penalty = 4;
            if (taxiColor == RED_TAXI) penalty = 2;
            score -= penalty;
            taxiHitCooldown = 8;
            updateStatus("Hit obstacle! -" + Num2Str(penalty) + " pts");
        }
        return;
    }
     // Passenger
    if (isPassengerAt(nr, nc)) {
        if (taxiHitCooldown == 0) {
            score -= 5;
            taxiHitCooldown = 10;
            updateStatus("Hit passenger! -5 pts");
        }
        return;
    }

    // Another car
    if (isCarAt(nr, nc, -1)) {
        if (taxiHitCooldown == 0) {
            int penalty = 2;
            if (taxiColor == RED_TAXI) penalty = 3;
            score -= penalty;
            taxiHitCooldown = 10;
            updateStatus("Hit another car! -" + Num2Str(penalty) + " pts");
        }
        return;
    }

    taxiRow = nr;
    taxiCol = nc;
    checkOvertake();
}

void handleSpace() {
    if (!taxiCarrying) {
        // Pick up a passenger standing next to the taxi
        for (int i = 0; i < MAX_PASSENGERS; i++) {
            if (!pasActive[i]) continue;
            int dist = ABS(taxiRow - pasRow[i]) + ABS(taxiCol - pasCol[i]);
            if (dist <= 1) {
                taxiCarrying = true;
                taxiDestRow = pasDestRow[i];
                taxiDestCol = pasDestCol[i];
                pasActive[i] = false;
                updateStatus("Picked up! Go to GREEN cell.");
                return;
            }
        }
        updateStatus("Move next to a passenger first!");
    } else {
        if (taxiRow == taxiDestRow && taxiCol == taxiDestCol) {
            taxiCarrying = false;
            taxiDestRow = -1;
            taxiDestCol = -1;
            score += 10;
            passengersDropped++;
            updateStatus("Passenger dropped! +10 pts");

    // Keep passengers waiting on the board
            int needed = 4 - countPassengers();
            for (int i = 0; i < MAX_PASSENGERS && needed > 0; i++) {
                if (!pasActive[i]) {
                    spawnPassenger(i);
                    needed--;
                }
            }

            // Every 2 drops: one more car and faster traffic
            if (passengersDropped % 2 == 0) {
                if (activeCarCount < MAX_CARS) {
                    spawnCar(activeCarCount);
                    activeCarCount++;
                }
                if (trafficMoveInterval > 2) {
                    trafficMoveInterval--;
                }
                updateStatus("Drop +10! Traffic increased!");
            }
        } else {
            updateStatus("Drop only at the GREEN destination!");
        }
    }
}
void moveTrafficCars() {
    for (int i = 0; i < activeCarCount; i++) {
        if (!carActive[i]) continue;

        int r = carRow[i];
        int c = carCol[i];
        int d = carDir[i];

        // Directions to try: straight, right, left, back
        int tryList[4];
        tryList[0] = d;
        tryList[1] = (d + 1) % 4;
        tryList[2] = (d + 3) % 4;
        tryList[3] = (d + 2) % 4;

        // 20% chance to turn instead of going straight
        if (GetRandInRange(0, 10) < 2) {
            int tmp = tryList[0];
            tryList[0] = tryList[1];
            tryList[1] = tmp;
        }

        for (int k = 0; k < 4; k++) {
            int nr = r + dRow[tryList[k]];
            int nc = c + dCol[tryList[k]];

            if (nr < 0 || nr >= GRID_SIZE || nc < 0 || nc >= GRID_SIZE) continue;
            if (board[nr][nc] != ROAD) continue;
            if (isPassengerAt(nr, nc)) continue;
            if (isCarAt(nr, nc, i)) continue;

            // Car runs into the player's taxi
            if (taxiRow == nr && taxiCol == nc) {
                if (taxiHitCooldown == 0) {
                    int penalty = 2;
                    if (taxiColor == RED_TAXI) penalty = 3;
                    score -= penalty;
                    taxiHitCooldown = 10;
                    updateStatus("Traffic hit you! -" + Num2Str(penalty) + " pts");
                }
                continue;
            }

            carRow[i] = nr;
            carCol[i] = nc;
            carDir[i] = tryList[k];
            break;
        }
    }
}

// ============================================================================
//  AUTO-DRIVE (BFS shortest path)
// ============================================================================

bool findPath(int startR, int startC, int goalR, int goalC, bool avoidCars) {
    bool visited[GRID_SIZE][GRID_SIZE];
    int parentR[GRID_SIZE][GRID_SIZE];
    int parentC[GRID_SIZE][GRID_SIZE];
    int qR[400];
    int qC[400];

    for (int r = 0; r < GRID_SIZE; r++) {
        for (int c = 0; c < GRID_SIZE; c++) {
            visited[r][c] = false;
            parentR[r][c] = -1;
            parentC[r][c] = -1;
        }
    }

    int front = 0;
    int rear = 0;
    qR[rear] = startR;
    qC[rear] = startC;
    rear++;
    visited[startR][startC] = true;

    bool found = false;
    while (front < rear) {
        int cr = qR[front];
        int cc = qC[front];
        front++;

        if (cr == goalR && cc == goalC) {
            found = true;
            break;
        }

        for (int d = 0; d < 4; d++) {
            int nr = cr + dRow[d];
            int nc = cc + dCol[d];

            if (nr < 0 || nr >= GRID_SIZE || nc < 0 || nc >= GRID_SIZE) continue;
            if (visited[nr][nc]) continue;
            if (board[nr][nc] != ROAD) continue;
            if (isPassengerAt(nr, nc)) continue;
            if (avoidCars && isCarAt(nr, nc, -1)) continue;

            visited[nr][nc] = true;
            parentR[nr][nc] = cr;
            parentC[nr][nc] = cc;
            qR[rear] = nr;
            qC[rear] = nc;
            rear++;
        }
    }

    if (!found) {
        pathLength = 0;
        return false;
    }

    // Walk back from goal to start, then reverse into pathRows/pathCols
    int revR[400];
    int revC[400];
    int len = 0;
    int tr = goalR;
    int tc = goalC;
    while (!(tr == startR && tc == startC)) {
        revR[len] = tr;
        revC[len] = tc;
        len++;
        int pr = parentR[tr][tc];
        int pc = parentC[tr][tc];
        tr = pr;
        tc = pc;
    }

    pathLength = len;
    for (int i = 0; i < len; i++) {
        pathRows[i] = revR[len - 1 - i];
        pathCols[i] = revC[len - 1 - i];
    }
    return true;
}
void autoDriveStep() {
    if (!autoMode) {
        pathLength = 0;
        return;
    }

    if (taxiCarrying) {
        // Arrived? Drop the passenger.
        if (taxiRow == taxiDestRow && taxiCol == taxiDestCol) {
            handleSpace();
            pathLength = 0;
            return;
        }
        bool ok = findPath(taxiRow, taxiCol, taxiDestRow, taxiDestCol, true);
        if (!ok) {
            ok = findPath(taxiRow, taxiCol, taxiDestRow, taxiDestCol, false);
        }
        if (ok && pathLength > 0) {
            int nextR = pathRows[0];
            int nextC = pathCols[0];
            if (!isCarAt(nextR, nextC, -1)) {
                movePlayer(nextR - taxiRow, nextC - taxiCol);
            }
        }
    } else {
        // Already next to a passenger? Pick up.
        for (int i = 0; i < MAX_PASSENGERS; i++) {
            if (!pasActive[i]) continue;
            int dist = ABS(taxiRow - pasRow[i]) + ABS(taxiCol - pasCol[i]);
            if (dist <= 1) {
                handleSpace();
                pathLength = 0;
                return;
            }
        }
  // Find the shortest path to any cell next to a passenger
        int bestLen = 9999;
        int bestPathR[400];
        int bestPathC[400];

        for (int i = 0; i < MAX_PASSENGERS; i++) {
            if (!pasActive[i]) continue;
            for (int d = 0; d < 4; d++) {
                int ar = pasRow[i] + dRow[d];
                int ac = pasCol[i] + dCol[d];
                if (ar < 0 || ar >= GRID_SIZE || ac < 0 || ac >= GRID_SIZE) continue;
                if (board[ar][ac] != ROAD || isPassengerAt(ar, ac)) continue;

                if (findPath(taxiRow, taxiCol, ar, ac, true)) {
                    if (pathLength > 0 && pathLength < bestLen) {
                        bestLen = pathLength;
                        for (int k = 0; k < pathLength; k++) {
                            bestPathR[k] = pathRows[k];
                            bestPathC[k] = pathCols[k];
                        }
                    }
                }
            }
        }

        if (bestLen < 9999) {
            pathLength = bestLen;
            for (int k = 0; k < bestLen; k++) {
                pathRows[k] = bestPathR[k];
                pathCols[k] = bestPathC[k];
            }
            if (!isCarAt(pathRows[0], pathCols[0], -1)) {
                movePlayer(pathRows[0] - taxiRow, pathCols[0] - taxiCol);
            }
        }
    }
}

// ============================================================================
//  DRAWING
// ============================================================================

int screenX(int col) {
    return BOARD_X + col * CELL_SIZE;
}

int screenY(int row) {
    return BOARD_Y + (GRID_SIZE - 1 - row) * CELL_SIZE;
}

void drawBoard() {
    DrawRectangle(BOARD_X - 4, BOARD_Y - 4,
                  GRID_SIZE * CELL_SIZE + 8, GRID_SIZE * CELL_SIZE + 8,
                  colors[DARK_SLATE_GRAY]);

    for (int r = 0; r < GRID_SIZE; r++) {
        for (int c = 0; c < GRID_SIZE; c++) {
            int sx = screenX(c);
            int sy = screenY(r);

            if (board[r][c] == BUILDING) {
                DrawSquare(sx, sy, CELL_SIZE, colors[BLACK]);
                DrawRectangle(sx + 6, sy + 6, CELL_SIZE - 12, CELL_SIZE - 12, colors[DIM_GRAY]);
                DrawSquare(sx + 10, sy + 10, CELL_SIZE - 20, colors[BLACK]);
            } else {
                DrawSquare(sx, sy, CELL_SIZE, colors[WHITE]);
                DrawLine(sx, sy, sx + CELL_SIZE, sy, 1, colors[LIGHT_GRAY]);
                DrawLine(sx, sy, sx, sy + CELL_SIZE, 1, colors[LIGHT_GRAY]);
            }
        }
    }

    // Green destination cell
    if (taxiCarrying && taxiDestRow >= 0) {
        int dx = screenX(taxiDestCol);
        int dy = screenY(taxiDestRow);
        DrawSquare(dx + 2, dy + 2, CELL_SIZE - 4, colors[GREEN]);
        DrawSquare(dx + 9, dy + 9, CELL_SIZE - 18, colors[LIME_GREEN]);
    }
}

void drawAutoPath() {
    if (!autoMode || pathLength <= 0) return;
    for (int i = 0; i < pathLength; i++) {
        int sx = screenX(pathCols[i]);
        int sy = screenY(pathRows[i]);
        DrawCircle(sx + CELL_SIZE / 2.0f, sy + CELL_SIZE / 2.0f, 4.0f, colors[DODGER_BLUE]);
    }
}

void drawObstacles() {
    for (int r = 0; r < GRID_SIZE; r++) {
        for (int c = 0; c < GRID_SIZE; c++) {
            if (board[r][c] != TREE && board[r][c] != BOX) continue;

            int sx = screenX(c);
            int sy = screenY(r);

            if (board[r][c] == TREE) {
                DrawRectangle(sx + 15, sy + 4, 6, 12, colors[SADDLE_BROWN]);
                DrawCircle(sx + 18, sy + 22, 10, colors[FOREST_GREEN]);
            } else {
                DrawSquare(sx + 6, sy + 6, CELL_SIZE - 12, colors[PERU]);
                DrawLine(sx + 6, sy + 6, sx + CELL_SIZE - 6, sy + CELL_SIZE - 6, 2, colors[SADDLE_BROWN]);
                DrawLine(sx + 6, sy + CELL_SIZE - 6, sx + CELL_SIZE - 6, sy + 6, 2, colors[SADDLE_BROWN]);
            }
        }
    }
}

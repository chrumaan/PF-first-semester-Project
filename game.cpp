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
const int CELL_SIZE = 32;
const int BOARD_X = 20;
const int BOARD_Y = 46;
const int HUD_X = 695;

// Board cell types
const int ROAD = 0;
const int BUILDING = 1;
const int TREE = 2;
const int BOX = 3;

// Taxi types
const int YELLOW_TAXI = 0;
const int RED_TAXI = 1;

const int MAX_CARS = 144;       // Four traffic loops, 36 cells each
const int MAX_PASSENGERS = 4;   // Four people waiting at all times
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
const int ENTER_NAME = 6;

// Direction vectors: Up, Right, Down, Left
const int dRow[4] = { -1, 0, 1, 0 };
const int dCol[4] = { 0, 1, 0, -1 };

//  GLOBAL VARIABLES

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
int activeCarCount = 0;

// Passengers (parallel arrays)
int pasRow[MAX_PASSENGERS];
int pasCol[MAX_PASSENGERS];
int pasDestRow[MAX_PASSENGERS];
int pasDestCol[MAX_PASSENGERS];

// Leaderboard
string highNames[MAX_HIGHSCORES];
int *highScores;   // Allocated in main and released when the game closes
int highCount = 0;

// Game stats
string playerName = "";
int selectedColorChoice = 0;   // 0 yellow, 1 red, 2 random
int score = 0, passengersDropped = 0, overtakesCount = 0;
bool autoMode = false;
int heldDir = -1, lastDir = -1;
int startTime, nextMove, nextTraffic, secondsLeft;
string statusMessage, scoreMessage;
int statusTimer;
int pathRows[400], pathCols[400], pathLength;

// 1. Keep names and scores in the same order, highest first.
void addScore(string name, int value) {
    int pos = 0;
    while (pos < highCount && highScores[pos] >= value) pos++;
    if (pos == MAX_HIGHSCORES) return;

    if (highCount < MAX_HIGHSCORES) highCount++;
    for (int i = highCount - 1; i > pos; i--) {
        highNames[i] = highNames[i - 1];
        highScores[i] = highScores[i - 1];
    }
    highNames[pos] = name;
    highScores[pos] = value;
}

void loadHighScores() {
    highCount = 0;
    ifstream inFile("highscores.txt");
    string name;
    int value;
    while (inFile >> name >> value) {
        for (int i = 0; i < (int)name.size(); i++)
            if (name[i] == '_') name[i] = ' ';
        addScore(name, value);
    }
    inFile.close();
}

void saveHighScores() {
    scoreMessage = "Your score was outside the top five.";
    if (highCount == MAX_HIGHSCORES && score <= highScores[highCount - 1]) return;

    addScore(playerName, score);
    ofstream outFile("highscores.txt");
    for (int i = 0; i < highCount; i++) {
        string name = highNames[i];
        // Keep the original file format: one name and one number per line.
        for (int j = 0; j < (int)name.size(); j++)
            if (name[j] == ' ') name[j] = '_';
        outFile << name << " " << highScores[i] << "\n";
    }
    outFile.close();
    if (outFile) scoreMessage = "Saved in the top five!";
    else scoreMessage = "Unable to write highscores.txt";
}

// 2. Board and positions. Row 0 is at the top. Column 0 is on the left.
bool inside(int r, int c) {
    return r >= 0 && r < GRID_SIZE && c >= 0 && c < GRID_SIZE;
}

bool edge(int n) {
    return n % 10 == 0 || n % 10 == 9;
}

bool street(int n) {
    return edge(n) || n % 10 == 4;
}
bool isCarAt(int r, int c) {
    for (int i = 0; i < activeCarCount; i++)
        if (carRow[i] == r && carCol[i] == c) return true;
    return false;
}

bool isPassengerAt(int r, int c) {
    for (int i = 0; i < MAX_PASSENGERS; i++)
        if (pasRow[i] == r && pasCol[i] == c) return true;
    return false;
}

int passengerNear(int r, int c) {
    for (int i = 0; i < MAX_PASSENGERS; i++) {
        int distance = abs(r - pasRow[i]) + abs(c - pasCol[i]);
        if (distance == 1) return i;   // No diagonal pickups
    }
    return -1;
}

void generateBoard() {
    // Split the city into four areas. Each has four road rows and columns.
    for (int top = 0; top < GRID_SIZE; top += 10) {
        for (int left = 0; left < GRID_SIZE; left += 10) {
            int laneRow = top + 1;
            int laneCol = left + 1;
            if (GetRandInRange(0, 2) == 1) laneRow = top + 8;
            if (GetRandInRange(0, 2) == 1) laneCol = left + 8;

            for (int r = top; r < top + 10; r++) {
                for (int c = left; c < left + 10; c++) {
                    if (street(r) || street(c) || r == laneRow || c == laneCol)
                        board[r][c] = ROAD;
                    else
                        board[r][c] = BUILDING;
                }
            }
            // Open one of 36 buildings next to a street: 35 per area, 140 total.
            int col = left + GetRandInRange(2, 7);
            if (col >= left + 4) col++;
            board[top + 3][col] = ROAD;
        }
    }

    // Trees and boxes go on side roads. Main streets stay connected.
    for (int i = 0; i < 14; i++) {
        int r, c;
        do {
            r = GetRandInRange(0, GRID_SIZE);
            c = GetRandInRange(0, GRID_SIZE);
        } while (street(r) || street(c) || board[r][c] != ROAD);
        if (i % 2 == 0) board[r][c] = TREE;
        else board[r][c] = BOX;
    }
}

void spawnPassenger(int i) {
    int r, c;
    do {
        r = GetRandInRange(0, GRID_SIZE);
        c = GetRandInRange(0, GRID_SIZE);
    } while (street(r) || street(c) || board[r][c] != ROAD ||
             isPassengerAt(r, c) || (r == taxiRow && c == taxiCol));
    pasRow[i] = r;
    pasCol[i] = c;

    // Choose a middle street, away from traffic and the pickup point.
    do {
        r = GetRandInRange(0, GRID_SIZE);
        c = GetRandInRange(0, GRID_SIZE);
    } while (edge(r) || edge(c) || (r % 10 != 4 && c % 10 != 4) ||
             abs(r - pasRow[i]) + abs(c - pasCol[i]) < 8);
    pasDestRow[i] = r;
    pasDestCol[i] = c;
}

// Leave space between cars so the taxi has room to pass.
bool tooClose(int r, int c) {
    for (int i = 0; i < activeCarCount; i++) {
        if (r / 10 != carRow[i] / 10 || c / 10 != carCol[i] / 10) continue;
        if (abs(r - carRow[i]) + abs(c - carCol[i]) < 3) return true;
    }
    return false;
}
void spawnCar() {
    if (activeCarCount >= MAX_CARS - 4) return;  // Leave a free tile in each loop
    int r, c;
    // Take turns between the four areas and pick a random edge in each.
    int area = activeCarCount % 4;
    int tries = 0;
    do {
        tries++;
        r = (area / 2) * 10 + GetRandInRange(0, 10);
        c = (area % 2) * 10 + GetRandInRange(0, 10);
    } while ((!edge(r) && !edge(c)) || isCarAt(r, c) ||
             (r == taxiRow && c == taxiCol) || (tries < 100 && tooClose(r, c)));
    carRow[activeCarCount] = r;
    carCol[activeCarCount] = c;
    activeCarCount++;
}

void updateStatus(string msg) {
    statusMessage = msg;
    statusTimer = glutGet(GLUT_ELAPSED_TIME) + 1800;
}

void initNewGame() {
    taxiColor = selectedColorChoice;
    if (taxiColor == 2) taxiColor = GetRandInRange(0, 2);
    taxiRow = taxiCol = 0;
    taxiCarrying = false;
    taxiDestRow = taxiDestCol = -1;
    score = passengersDropped = overtakesCount = 0;
    taxiHitCooldown = pathLength = 0;
    heldDir = lastDir = -1;
    autoMode = false;

    generateBoard();
    activeCarCount = 0;
    for (int i = 0; i < 4; i++) spawnCar();
    for (int i = 0; i < MAX_PASSENGERS; i++) pasRow[i] = -1;
    for (int i = 0; i < MAX_PASSENGERS; i++) spawnPassenger(i);

    secondsLeft = GAME_TIME_MS / 1000;
    startTime = glutGet(GLUT_ELAPSED_TIME);
    nextMove = startTime;
    nextTraffic = startTime + 550;
    currentScreen = PLAYING;
    updateStatus("Stop beside a passenger and press Space.");
}

// 3. Picking up, dropping off and driving
bool atDestination() {
    return taxiRow == taxiDestRow && taxiCol == taxiDestCol;
}

void handleSpace() {
    if (!taxiCarrying) {
        int i = passengerNear(taxiRow, taxiCol);
        if (i == -1) {
            updateStatus("Move next to a passenger first.");
            return;
        }
        taxiCarrying = true;
        taxiDestRow = pasDestRow[i];
        taxiDestCol = pasDestCol[i];
        spawnPassenger(i);
        updateStatus("Passenger on board. Drive to the green square.");
    } else if (atDestination()) {
        taxiCarrying = false;
        taxiDestRow = taxiDestCol = -1;
        score += 10;
        passengersDropped++;
        updateStatus("Trip complete! +10 points");
        if (passengersDropped % 2 == 0) {
            spawnCar();
            updateStatus("Trip complete! +10 points. Traffic is faster now.");
        }
    } else {
        updateStatus("Drop off only on the green square.");
    }
}
// Avoid charging the same collision on every timer update.
void hit(int loss) {
    int now = glutGet(GLUT_ELAPSED_TIME);
    if (now < taxiHitCooldown) return;
    score -= loss;
    taxiHitCooldown = now + 500;
    updateStatus("Collision! -" + Num2Str(loss) + " points");
}

void hitCar() {
    if (taxiColor == RED_TAXI) hit(3);
    else hit(2);
}

// Directions match dRow and dCol: up, right, down, left.
int carDirection(int i) {
    int r = carRow[i] % 10;
    int c = carCol[i] % 10;
    if (r == 0 && c < 9) return 1;
    if (c == 9 && r < 9) return 2;
    if (r == 9 && c > 0) return 3;
    return 0;
}

void moveTrafficCars() {
    for (int i = 0; i < activeCarCount; i++) {
        int d = carDirection(i);
        carRow[i] += dRow[d];
        carCol[i] += dCol[d];
        if (carRow[i] == taxiRow && carCol[i] == taxiCol) hitCar();
    }
}

void checkOvertake(int d) {
    // The taxi must move straight from beside a car to ahead of it.
    if (!taxiCarrying || lastDir != d) return;
    for (int i = 0; i < activeCarCount; i++) {
        if (carDirection(i) != d) continue;
        int rows = abs(taxiRow - carRow[i]);
        int cols = abs(taxiCol - carCol[i]);
        if (rows + cols != 1) continue;
        if (dRow[d] != 0 && rows != 0) continue;
        if (dCol[d] != 0 && cols != 0) continue;
        score++;
        overtakesCount++;
        updateStatus("Overtake! +1 point");
    }
}

void movePlayer(int d) {
    int r = taxiRow + dRow[d];
    int c = taxiCol + dCol[d];
    if (!inside(r, c) || board[r][c] == BUILDING) return;

    if (board[r][c] == TREE || board[r][c] == BOX) {
        if (taxiColor == RED_TAXI) hit(2);
        else hit(4);
    } else if (isPassengerAt(r, c)) {
        hit(5);
    } else if (isCarAt(r, c)) {
        hitCar();
    } else {
        checkOvertake(d);
        taxiRow = r;
        taxiCol = c;
        lastDir = d;
    }
}

// 4. Auto mode. Visit the nearest squares first, using only arrays and loops.
void findPath() {
    bool seen[GRID_SIZE][GRID_SIZE] = {};
    int row[400], col[400], parent[400];
    int count = 1;
    row[0] = taxiRow;
    col[0] = taxiCol;
    seen[taxiRow][taxiCol] = true;
    pathLength = 0;

    bool incoming = false;
    // Mark current traffic and avoid entering a car's next square.
    for (int i = 0; i < activeCarCount; i++) {
        seen[carRow[i]][carCol[i]] = true;
        if (nextTraffic <= nextMove + 20) {
            int d = carDirection(i);
            int r = carRow[i] + dRow[d];
            int c = carCol[i] + dCol[d];
            if (abs(r - taxiRow) + abs(c - taxiCol) == 1) seen[r][c] = true;
            if (r == taxiRow && c == taxiCol) incoming = true;
        }
    }
 // Each new square remembers the index of the square that led to it.
    for (int i = 0; i < count; i++) {
        bool goal;
        if (taxiCarrying) goal = row[i] == taxiDestRow && col[i] == taxiDestCol;
        else goal = passengerNear(row[i], col[i]) != -1;

        if (goal && (i > 0 || !incoming)) {
            // Walking backwards puts the first step at the end of the path.
            while (i > 0) {
                pathRows[pathLength] = row[i];
                pathCols[pathLength] = col[i];
                pathLength++;
                i = parent[i];
            }
            return;
        }

        for (int d = 0; d < 4; d++) {
            int r = row[i] + dRow[d];
            int c = col[i] + dCol[d];
            if (!inside(r, c) || seen[r][c]) continue;
            if (board[r][c] != ROAD || isPassengerAt(r, c)) continue;
            seen[r][c] = true;
            row[count] = r;
            col[count] = c;
            parent[count] = i;
            count++;
        }
    }
    // If there is no complete route, take a safe step out of traffic.
    if (incoming && count > 1) {
        pathRows[0] = row[1];
        pathCols[0] = col[1];
        pathLength = 1;
    }
}

void autoDriveStep() {
    if (taxiCarrying && atDestination()) handleSpace();
    else if (!taxiCarrying && passengerNear(taxiRow, taxiCol) != -1) handleSpace();

    findPath();
    if (pathLength == 0) return;  // Try again after traffic moves.
    pathLength--;
    for (int d = 0; d < 4; d++) {
        if (taxiRow + dRow[d] == pathRows[pathLength] &&
            taxiCol + dCol[d] == pathCols[pathLength]) {
            movePlayer(d);
            return;
        }
    }
}

// 5. Drawing with the supplied utility functions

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
                DrawRectangle(sx + 6, sy + 6, CELL_SIZE - 12, CELL_SIZE - 12, colors[BLACKO]);
                DrawSquare(sx + 10, sy + 10, CELL_SIZE - 20, colors[BLACK]);
            } else {
                DrawSquare(sx, sy, CELL_SIZE, colors[WHITE]);
                DrawLine(sx, sy, sx + CELL_SIZE, sy, 1, colors[GAINSBORO]);
                DrawLine(sx, sy, sx, sy + CELL_SIZE, 1, colors[GAINSBORO]);
            }
        }
    }

    // Green destination cell
    if (taxiCarrying && taxiDestRow >= 0) {
        int dx = screenX(taxiDestCol);
        int dy = screenY(taxiDestRow);
        DrawSquare(dx + 2, dy + 2, CELL_SIZE - 4, colors[GREEN]);
        DrawSquare(dx + 9, dy + 9, CELL_SIZE - 18, colors[SPRING_GREEN]);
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

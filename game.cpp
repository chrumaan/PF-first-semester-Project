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
void drawObstacles() {
    for (int r = 0; r < GRID_SIZE; r++) {
        for (int c = 0; c < GRID_SIZE; c++) {
            if (board[r][c] != TREE && board[r][c] != BOX) continue;

            int sx = screenX(c);
            int sy = screenY(r);

            if (board[r][c] == TREE) {
                DrawRectangle(sx + 15, sy + 4, 6, 12, colors[SADDLE_BROWN]);
                DrawCircle(sx + 16, sy + 21, 10, colors[FOREST_GREEN]);
            } else {
                DrawSquare(sx + 6, sy + 6, CELL_SIZE - 12, colors[PERU]);
                DrawLine(sx + 6, sy + 6, sx + CELL_SIZE - 6, sy + CELL_SIZE - 6, 2, colors[SADDLE_BROWN]);
                DrawLine(sx + 6, sy + CELL_SIZE - 6, sx + CELL_SIZE - 6, sy + 6, 2, colors[SADDLE_BROWN]);
            }
        }
    }
}

void drawPassengers() {
    for (int i = 0; i < MAX_PASSENGERS; i++) {
        int cx = screenX(pasCol[i]) + CELL_SIZE / 2;
        int cy = screenY(pasRow[i]) + CELL_SIZE / 2;

        // Stick figure
        DrawCircle(cx, cy + 9, 4.5f, colors[BLACK]);
        DrawLine(cx, cy + 4, cx, cy - 6, 4, colors[CRIMSON]);
        DrawLine(cx - 7, cy + 1, cx + 7, cy + 1, 3, colors[CRIMSON]);
        DrawLine(cx, cy - 6, cx - 5, cy - 14, 2, colors[BLACK]);
        DrawLine(cx, cy - 6, cx + 5, cy - 14, 2, colors[BLACK]);
    }
}

// x and y are the centre of the car. Use a larger scale on the menu.
void drawCar(int x, int y, int color, int scale) {
    int s = scale;
    DrawRectangle(x-9*s, y, 18*s, 9*s, colors[BLACK]);
    DrawRectangle(x-7*s, y, 14*s, 7*s, colors[LIGHT_STEEL_BLUE]);
    DrawRectangle(x-14*s, y-7*s, 28*s, 10*s, colors[BLACK]);
    DrawRectangle(x-13*s, y-6*s, 26*s, 8*s, colors[color]);
    for (int i = -8; i <= 8; i += 16) {
        DrawCircle(x+i*s, y-6*s, 4*s, colors[BLACK]);
        DrawCircle(x+i*s, y-6*s, 2*s, colors[WHITE]);
    }
    if (color == RED || color == YELLOW) {
        DrawRectangle(x-4*s, y+9*s, 8*s, 3*s, colors[color]);
        for (int i = -5; i <= 3; i += 4)
            DrawSquare(x+i*s, y-3*s, 2*s+1, colors[BLACK]);
    }
}

void drawCars() {
    int paint[4] = {BLUE, TEAL, ROYAL_BLUE, MAGENTA};
    for (int i = 0; i < activeCarCount; i++)
        drawCar(screenX(carCol[i])+16, screenY(carRow[i])+16, paint[i%4], 1);

    int color = YELLOW;
    if (taxiColor == RED_TAXI) color = RED;
    drawCar(screenX(taxiCol)+16, screenY(taxiRow)+16, color, 1);
}

void drawHUD() {
    string clockText = Num2Str(secondsLeft / 60) + ":";
    if (secondsLeft % 60 < 10) clockText += "0";
    clockText += Num2Str(secondsLeft % 60);

    DrawString(20, 701, "RUSH HOUR", colors[GOLD]);
    DrawString(210, 701, playerName, colors[WHITE]);
    DrawString(HUD_X, 665, "Time left     " + clockText, colors[WHITE]);
    DrawString(HUD_X, 615, "Score          " + Num2Str(score) + " / 100", colors[GOLD]);
    DrawString(HUD_X, 565, "Trips           " + Num2Str(passengersDropped), colors[WHITE]);
    DrawString(HUD_X, 520, "Overtakes   " + Num2Str(overtakesCount), colors[WHITE]);
    DrawString(HUD_X, 475, "Traffic        " + Num2Str(activeCarCount), colors[WHITE]);
    DrawLine(HUD_X, 445, 965, 445, 2, colors[SLATE_GRAY]);

    if (taxiCarrying) DrawString(HUD_X, 400, "Go to the green square", colors[SPRING_GREEN]);
    else DrawString(HUD_X, 400, "Find a passenger", colors[GOLD]);
    if (autoMode) DrawString(HUD_X, 335, "Auto drive on", colors[SPRING_GREEN]);
    else DrawString(HUD_X, 335, "Manual driving", colors[WHITE]);

    DrawString(HUD_X, 265, "Arrows    Drive", colors[WHITE]);
    DrawString(HUD_X, 220, "Space      Pick up / drop", colors[WHITE]);
    DrawString(HUD_X, 175, "A             Auto on / off", colors[WHITE]);
    DrawString(HUD_X, 130, "M            Main menu", colors[WHITE]);
    DrawString(HUD_X, 85,  "Esc          Exit", colors[WHITE]);
    if (glutGet(GLUT_ELAPSED_TIME) < statusTimer)
        DrawString(20, 12, statusMessage, colors[GOLD]);
}

// Share the left side across the menu, setup, rules and results screens.
void drawPanel(string title) {
    DrawRectangle(410, 0, 591, 731, colors[ALICE_BLUE]);
    for (int i = 0; i < 12; i++) {
        DrawSquare(44 + 20*i, 644 + 10*(i%2), 11, colors[GOLD]);
        DrawSquare(54 + 20*i, 654 - 10*(i%2), 11, colors[GOLD]);
    }
    DrawString(44, 583, "R U S H   H O U R", colors[WHITE]);
    DrawString(44, 537, "100 points in 3 minutes", colors[GOLD]);
    int color = YELLOW;
    if (selectedColorChoice == RED_TAXI) color = RED;
    if (currentScreen == GAMEOVER && taxiColor == RED_TAXI) color = RED;
    drawCar(196, 348, color, 8);
    DrawLine(40, 258, 365, 258, 3, colors[SLATE_GRAY]);
    DrawString(44, 143, "Muhammad Rumaan (260201080)", colors[WHITE]);
    DrawString(44, 98, "Somia Iqbal (260201018)", colors[WHITE]);
    DrawString(460, 607, title, colors[BLACK]);
    DrawLine(460, 580, 946, 580, 2, colors[TEAL]);
}

void drawMainMenu() {
    drawPanel("MAIN MENU");
    DrawString(460, 495, "1     Start new game", colors[BLACK]);
    DrawString(460, 425, "2     Top five drivers", colors[BLACK]);
    DrawString(460, 355, "3     How to play", colors[BLACK]);
    DrawString(460, 285, "4     Exit", colors[BLACK]);
    DrawString(460, 100, "Press a number to choose.", colors[TEAL]);
}

void drawLeaderboard() {
    drawPanel("TOP FIVE DRIVERS");
    if (highCount == 0) DrawString(460, 440, "No scores yet.", colors[BLACK]);
    for (int i = 0; i < highCount; i++) {
        int y = 500 - 65*i;
        DrawString(460, y, Num2Str(i+1), colors[TEAL]);
        DrawString(515, y, highNames[i], colors[BLACK]);
        DrawString(873, y, Num2Str(highScores[i]), colors[BLACK]);
    }
    DrawString(460, 100, "B or Esc     Main menu", colors[TEAL]);
}

void drawSetup() {
    if (currentScreen == SETUP) {
        drawPanel("CHOOSE YOUR TAXI");
        DrawString(460, 490, "1     Yellow taxi     Faster", colors[BLACK]);
        DrawString(460, 420, "2     Red taxi          Lower obstacle penalty", colors[BLACK]);
        DrawString(460, 350, "3     Random colour", colors[BLACK]);
    } else {
        drawPanel("ENTER YOUR NAME");
        DrawString(460, 463, playerName + "_", colors[BLACK]);
        DrawLine(460, 445, 946, 445, 2, colors[SLATE_GRAY]);
        DrawString(460, 385, "Enter up to 16 characters.", colors[BLACK]);
        DrawString(460, 290, "Press Enter to drive.", colors[TEAL]);
    }
    DrawString(460, 100, "Esc     Back", colors[TEAL]);
}

void drawHelp() {
    drawPanel("HOW TO PLAY");
    DrawString(460, 515, "Use the arrow keys to drive.", colors[BLACK]);
    DrawString(460, 465, "Press Space beside a passenger to pick up.", colors[BLACK]);
    DrawString(460, 415, "Press Space on the green square for +10.", colors[BLACK]);
    DrawString(460, 365, "Pass a car with a passenger for +1.", colors[BLACK]);
    DrawString(460, 315, "Person -5       Tree or box -4 yellow, -2 red", colors[BLACK]);
    DrawString(460, 265, "Car -2 yellow, -3 red", colors[BLACK]);
    DrawString(460, 215, "A toggles automatic driving.", colors[BLACK]);
    DrawString(460, 100, "B or Esc     Main menu", colors[TEAL]);
}

void drawGameOver() {
    if (score >= WIN_SCORE) drawPanel("YOU WIN!");
    else drawPanel("TIME IS UP");
    DrawString(460, 515, playerName, colors[BLACK]);
    DrawString(460, 455, "Final score     " + Num2Str(score), colors[BLACK]);
    DrawString(460, 395, "Trips               " + Num2Str(passengersDropped), colors[BLACK]);
    DrawString(460, 335, "Overtakes       " + Num2Str(overtakesCount), colors[BLACK]);
    DrawString(460, 245, scoreMessage, colors[TEAL]);
    DrawString(460, 100, "R     Play again           M     Main menu", colors[TEAL]);
}

// 6. FreeGLUT calls these functions for drawing, keys and time.

void SetCanvasSize(int width, int height) {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, width, 0, height, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

void GameDisplay() {
    glClearColor(0.055f, 0.105f, 0.17f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    switch (currentScreen) {
        case MAIN_MENU:   drawMainMenu(); break;
        case LEADERBOARD: drawLeaderboard(); break;
        case SETUP:
        case ENTER_NAME:  drawSetup(); break;
        case HELP:        drawHelp(); break;
        case GAMEOVER:    drawGameOver(); break;
        case PLAYING:
            drawBoard();
            drawAutoPath();
            drawObstacles();
            drawPassengers();
            drawCars();
            drawHUD();
            break;
    }
    glutSwapBuffers();
}

int arrowDirection(int key) {
    switch (key) {
        case GLUT_KEY_UP:    return 0;
        case GLUT_KEY_RIGHT: return 1;
        case GLUT_KEY_DOWN:  return 2;
        case GLUT_KEY_LEFT:  return 3;
    }
    return -1;
}

void drive(int now) {
    if (now < nextMove) return;
    if (!autoMode && heldDir == -1) return;

    if (taxiColor == YELLOW_TAXI) nextMove = now + 100;
    else nextMove = now + 150;
    if (autoMode) autoDriveStep();
    else movePlayer(heldDir);
}

void NonPrintableKeys(int key, int x, int y) {
    if (currentScreen == PLAYING && !autoMode) {
        heldDir = arrowDirection(key);
        drive(glutGet(GLUT_ELAPSED_TIME));
    }
}

void releaseKey(int key, int x, int y) {
    if (heldDir == arrowDirection(key)) heldDir = -1;
}

void PrintableKeys(unsigned char key, int x, int y) {
    if (key == KEY_ESC) {
        if (currentScreen == MAIN_MENU || currentScreen == PLAYING || currentScreen == GAMEOVER)
            glutLeaveMainLoop();
        else if (currentScreen == ENTER_NAME) currentScreen = SETUP;
        else currentScreen = MAIN_MENU;
    } else if (currentScreen == MAIN_MENU) {
        switch (key) {
            case '1': currentScreen = SETUP; break;
            case '2': currentScreen = LEADERBOARD; break;
            case '3': currentScreen = HELP; break;
            case '4': glutLeaveMainLoop(); break;
        }
    } else if (currentScreen == HELP || currentScreen == LEADERBOARD) {
        if (key == 'b' || key == 'B') currentScreen = MAIN_MENU;
    } else if (currentScreen == SETUP) {
        if (key >= '1' && key <= '3') {
            selectedColorChoice = key - '1';
            playerName = "";
            currentScreen = ENTER_NAME;
        }
    } else if (currentScreen == ENTER_NAME) {
        if (key == 13 && playerName != "") initNewGame();
        else if (key == 8 && playerName != "") playerName.erase(playerName.size()-1);
        else if (playerName.size() < 16) {
            if ((key >= 'a' && key <= 'z') || (key >= 'A' && key <= 'Z') ||
                (key >= '0' && key <= '9') || (key == ' ' && playerName != ""))
                playerName += key;
        }
    } else if (currentScreen == PLAYING) {
        if (key == ' ') handleSpace();
        if (key == 'm' || key == 'M') currentScreen = MAIN_MENU;
        if (key == 'a' || key == 'A') {
            autoMode = !autoMode;
            heldDir = -1;
            pathLength = 0;
        }
    } else if (currentScreen == GAMEOVER) {
        if (key == 'r' || key == 'R') initNewGame();
        if (key == 'm' || key == 'M') currentScreen = MAIN_MENU;
    }
    glutPostRedisplay();
}

void Timer(int unused) {
    if (currentScreen == PLAYING) {
        int now = glutGet(GLUT_ELAPSED_TIME);
        int elapsed = now - startTime;
        secondsLeft = GAME_TIME_MS / 1000 - elapsed / 1000;
        if (secondsLeft <= 0) {
            currentScreen = GAMEOVER;
            saveHighScores();
        } else {
            if (now >= nextTraffic) {
                moveTrafficCars();
                // A shorter delay makes the cars faster after each pair of trips.
                nextTraffic = now + 200 + 700 / (2 + passengersDropped / 2);
            }
            drive(now);
        }
        glutPostRedisplay();
    }
    glutTimerFunc(20, Timer, 0);
}

// Fix the mismatched colour names in the supplied palette for this file.
void setColor(int color, int red, int green, int blue) {
    colors[color][0] = red / 255.0;
    colors[color][1] = green / 255.0;
    colors[color][2] = blue / 255.0;
}

int main(int argc, char* argv[]) {
    int windowWidth = 1000;
    int windowHeight = 730;
    setColor(YELLOW, 255, 222, 24);
    setColor(GOLD, 255, 195, 45);
    setColor(TEAL, 0, 107, 106);
    setColor(FOREST_GREEN, 17, 139, 83);
    setColor(SPRING_GREEN, 52, 248, 143);
    setColor(DODGER_BLUE, 20, 127, 224);
    setColor(BLACKO, 37, 54, 68);
    setColor(GAINSBORO, 222, 227, 231);

    InitRandomizer();
    highScores = new int[MAX_HIGHSCORES];
    loadHighScores();

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glutInitWindowPosition(30, 15);
    glutInitWindowSize(windowWidth, windowHeight);
    glutCreateWindow("Rush Hour - Muhammad Rumaan & Somia Iqbal");
    SetCanvasSize(windowWidth, windowHeight);

    glutDisplayFunc(GameDisplay);
    glutSpecialFunc(NonPrintableKeys);
    glutKeyboardFunc(PrintableKeys);
    glutSpecialUpFunc(releaseKey);
    glutIgnoreKeyRepeat(1);
    glutTimerFunc(20, Timer, 0);

    glutMainLoop();
    delete[] highScores;
    return 0;
}

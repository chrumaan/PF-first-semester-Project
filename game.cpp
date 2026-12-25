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

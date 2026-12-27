// RUSH HOUR | Programming Fundamentals - CS07 | Rumaan & Somia
// ================ PART 1 OF 2 - MUHAMMAD RUMAAN (260201080) ================
// Lines 1-512 | Game data, scores, board, trips, traffic, collisions and BFS.
#include "util.h"
#include <iostream>
#include <fstream>
#include <string>
#include <cstdlib>

using namespace std;

// Rumaan | Shared settings. Somia uses these values for the window and controls.
const int GRID_SIZE=20;
const int CELL_SIZE=32;
const int BOARD_X=20;
const int BOARD_Y=46;
const int HUD_X=695;

// Each board square holds one of these four values.
const int ROAD=0;
const int BUILDING=1;
const int TREE=2;
const int BOX=3;

// Taxi choices
const int YELLOW_TAXI=0;
const int RED_TAXI=1;

const int MAX_CARS=144; // Four traffic loops of 36 squares each
const int MAX_PASSENGERS=4; // Four passengers wait on the board
const int MAX_HIGHSCORES=5;
const int GAME_TIME_MS=180000; // 180,000 milliseconds = 3 minutes
const int WIN_SCORE=100;

// Screen numbers used by currentScreen
const int MAIN_MENU=0;
const int LEADERBOARD=1;
const int SETUP=2;
const int HELP=3;
const int PLAYING=4;
const int GAMEOVER=5;
const int ENTER_NAME=6;

// Direction numbers are 0 up, 1 right, 2 down and 3 left.
const int dRow[4]={-1,0,1,0};
const int dCol[4]={0,1,0,-1};

// Shared game variables
int currentScreen=MAIN_MENU;

// Row 0 is at the top and column 0 is on the left.
int board[GRID_SIZE][GRID_SIZE];

// Taxi position, colour and current trip
int taxiRow=0;
int taxiCol=0;
int taxiColor=0;
bool taxiCarrying=false;
int taxiDestRow=-1;
int taxiDestCol=-1;
int taxiHitCooldown=0; // Time in milliseconds when the next penalty is allowed

// carRow[i] and carCol[i] store the position of the same car.
int carRow[MAX_CARS];
int carCol[MAX_CARS];
int activeCarCount=0;

// Index i links each passenger to their pickup square and destination.
int pasRow[MAX_PASSENGERS];
int pasCol[MAX_PASSENGERS];
int pasDestRow[MAX_PASSENGERS];
int pasDestCol[MAX_PASSENGERS];

// Rumaan | Each name and score use the same index. Somia allocates the scores in main().
string highNames[MAX_HIGHSCORES];
int *highScores; // Points to the score array created in main()
int highCount=0;

// Player, score and timing
string playerName="";
int selectedColorChoice=0; // 0 yellow, 1 red, 2 random
int score=0,passengersDropped=0,overtakesCount=0;
bool autoMode=false;
int heldDir=-1,lastDir=-1; // -1 means no direction

// startTime, nextMove and nextTraffic use milliseconds. secondsLeft is the countdown.
int startTime,nextMove,nextTraffic,secondsLeft;
string statusMessage,scoreMessage;
int statusTimer;

// Rumaan | Store the route here so Somia can draw the remaining steps as blue dots.
int pathRows[400],pathCols[400],pathLength;

// Rumaan 1. High scores and file handling

// Inserts a name and score into the top five, highest score first.
// An earlier player keeps their place if the scores are equal.
void addScore(string name,int value){
    int pos=0;
    while(pos<highCount && highScores[pos]>=value) pos++;
    if(pos==MAX_HIGHSCORES) return;

    if(highCount<MAX_HIGHSCORES) highCount++;
    // Shift lower scores down from the bottom up to make room for the new entry.
    for(int i=highCount-1;i>pos;i--){
        highNames[i]=highNames[i-1];
        highScores[i]=highScores[i-1];
    }
    highNames[pos]=name;
    highScores[pos]=value;
}

// Reads names and scores from highscores.txt to rebuild the leaderboard.
// If the file is missing, the list stays empty.
void loadHighScores(){
    highCount=0;
    ifstream inFile("highscores.txt");
    string name;
    int value;
    while(inFile>>name>>value){
        // Restore the spaces in names like "Ali_Khan" before displaying them.
        for(int i=0;i<(int)name.size();i++)
            if(name[i]=='_') name[i]=' ';
        addScore(name,value);
    }
    inFile.close();
}

// Writes the top five to highscores.txt if the new score qualifies.
// Sets scoreMessage so the results screen can tell the player what happened.
void saveHighScores(){
    scoreMessage="Your score was outside the top five.";
    if(highCount==MAX_HIGHSCORES && score<=highScores[highCount-1]) return;

    addScore(playerName,score);
    ofstream outFile("highscores.txt");
    for(int i=0;i<highCount;i++){
        string name=highNames[i];
        // Save spaces as underscores so >> reads the full name as one word.
        for(int j=0;j<(int)name.size();j++)
            if(name[j]==' ') name[j]='_';
        outFile<<name<<" "<<highScores[i]<<"\n";
    }
    outFile.close();
    if(outFile) scoreMessage="Saved in the top five!";
    else scoreMessage="Unable to write highscores.txt";
}

// Rumaan 2. Board layout and position checks

// Returns true if row r and column c are both between 0 and 19.
bool inside(int r,int c){
    return r>=0 && r<GRID_SIZE && c>=0 && c<GRID_SIZE;
}

// Returns true if n is the first or last row or column of a 10x10 area.
bool edge(int n){
    return n%10==0 || n%10==9;
}

// Checks if row or column n is a fixed street, at position 0, 4 or 9 in its area.
bool street(int n){
    return edge(n) || n%10==4;
}

// Returns true if any traffic car occupies the square (r,c).
bool isCarAt(int r,int c){
    for(int i=0;i<activeCarCount;i++)
        if(carRow[i]==r && carCol[i]==c) return true;
    return false;
}

// Returns true if a passenger is waiting on the square (r,c).
bool isPassengerAt(int r,int c){
    for(int i=0;i<MAX_PASSENGERS;i++)
        if(pasRow[i]==r && pasCol[i]==c) return true;
    return false;
}

// Returns the index of the first passenger one step up, down, left or right.
// Returns -1 if nobody is close enough for pickup.
int passengerNear(int r,int c){
    for(int i=0;i<MAX_PASSENGERS;i++){
        int distance=abs(r-pasRow[i])+abs(c-pasCol[i]);
        if(distance==1) return i; // A diagonal step has a distance of 2.
    }
    return -1;
}

// Builds the 20x20 city with roads and buildings, then places 7 trees and 7 boxes.
void generateBoard(){
    // Each 10x10 area gets one extra road row and one extra road column.
    for(int top=0;top<GRID_SIZE;top+=10){
        for(int left=0;left<GRID_SIZE;left+=10){
            int laneRow=top+1;
            int laneCol=left+1;
            if(GetRandInRange(0,2)==1) laneRow=top+8;
            if(GetRandInRange(0,2)==1) laneCol=left+8;

            for(int r=top;r<top+10;r++){
                for(int c=left;c<left+10;c++){
                    if(street(r) || street(c) || r==laneRow || c==laneCol)
                        board[r][c]=ROAD;
                    else
                        board[r][c]=BUILDING;
                }
            }
            // Turn one building into a road, leaving 35 buildings in each area.
            int col=left+GetRandInRange(2,7);
            if(col>=left+4) col++;
            board[top+3][col]=ROAD;
        }
    }

    // Keep the main streets clear by choosing only side roads for obstacles.
    for(int i=0;i<14;i++){
        int r,c;
        do {
            r=GetRandInRange(0,GRID_SIZE);
            c=GetRandInRange(0,GRID_SIZE);
        } while(street(r) || street(c) || board[r][c]!=ROAD);
        if(i%2==0) board[r][c]=TREE;
        else board[r][c]=BOX;
    }
}

// Rumaan 3. Placing passengers and traffic

// Places passenger i on a free side road and picks a destination
// at least 8 grid steps away, counting horizontal and vertical steps.
void spawnPassenger(int i){
    int r,c;
    do {
        r=GetRandInRange(0,GRID_SIZE);
        c=GetRandInRange(0,GRID_SIZE);
    } while(street(r) || street(c) || board[r][c]!=ROAD ||
            isPassengerAt(r,c) || (r==taxiRow && c==taxiCol));
    pasRow[i]=r;
    pasCol[i]=c;

    // Choose a middle street away from the loops used by traffic.
    do {
        r=GetRandInRange(0,GRID_SIZE);
        c=GetRandInRange(0,GRID_SIZE);
    } while(edge(r) || edge(c) || (r%10!=4 && c%10!=4) ||
            abs(r-pasRow[i])+abs(c-pasCol[i])<8);
    pasDestRow[i]=r;
    pasDestCol[i]=c;
}

// Returns true if a car in the same 10x10 area is fewer than 3 grid steps away.
bool tooClose(int r,int c){
    for(int i=0;i<activeCarCount;i++){
        if(r/10!=carRow[i]/10 || c/10!=carCol[i]/10) continue;
        if(abs(r-carRow[i])+abs(c-carCol[i])<3) return true;
    }
    return false;
}

// Adds one traffic car to a free square on the edge of a 10x10 area.
// Each new car goes to the next of the four areas in turn.
void spawnCar(){
    if(activeCarCount>=MAX_CARS-4) return; // Leave one free square per loop.
    int r,c;
    int area=activeCarCount%4;
    int tries=0;
    // From attempt 100 onward, cars can start closer together but cannot overlap.
    do {
        tries++;
        r=(area/2)*10+GetRandInRange(0,10);
        c=(area%2)*10+GetRandInRange(0,10);
    } while((!edge(r) && !edge(c)) || isCarAt(r,c) ||
            (r==taxiRow && c==taxiCol) || (tries<100 && tooClose(r,c)));
    carRow[activeCarCount]=r;
    carCol[activeCarCount]=c;
    activeCarCount++;
}

// Rumaan 4. Starting a round and handling trips

// Sets the message shown below the board and makes it last 1.8 seconds.
void updateStatus(string msg){
    statusMessage=msg;
    statusTimer=glutGet(GLUT_ELAPSED_TIME)+1800;
}

// Resets the taxi and score, creates the city, adds cars and passengers,
// then starts the three-minute countdown.
void initNewGame(){
    taxiColor=selectedColorChoice;
    if(taxiColor==2) taxiColor=GetRandInRange(0,2);
    taxiRow=taxiCol=0;
    taxiCarrying=false;
    taxiDestRow=taxiDestCol=-1;
    score=passengersDropped=overtakesCount=0;
    taxiHitCooldown=pathLength=0;
    heldDir=lastDir=-1;
    autoMode=false;

    generateBoard();
    activeCarCount=0;
    for(int i=0;i<4;i++) spawnCar();
    // A row of -1 removes old passengers from the board before placing new ones.
    for(int i=0;i<MAX_PASSENGERS;i++) pasRow[i]=-1;
    for(int i=0;i<MAX_PASSENGERS;i++) spawnPassenger(i);

    secondsLeft=GAME_TIME_MS/1000;
    startTime=glutGet(GLUT_ELAPSED_TIME);
    nextMove=startTime;
    nextTraffic=startTime+550;
    currentScreen=PLAYING;
    updateStatus("Stop beside a passenger and press Space.");
}

// Returns true when the taxi is exactly on the passenger's green square.
bool atDestination(){
    return taxiRow==taxiDestRow && taxiCol==taxiDestCol;
}

// Picks up a passenger beside the taxi or drops one off on the green square.
// A completed trip earns 10 points. Auto-drive uses this same function.
void handleSpace(){
    if(!taxiCarrying){
        int i=passengerNear(taxiRow,taxiCol);
        if(i==-1){
            updateStatus("Move next to a passenger first.");
            return;
        }
        taxiCarrying=true;
        taxiDestRow=pasDestRow[i];
        taxiDestCol=pasDestCol[i];
        // The taxi now has the destination, so reuse slot i for another waiting passenger.
        spawnPassenger(i);
        updateStatus("Passenger on board. Drive to the green square.");
    } else if(atDestination()){
        taxiCarrying=false;
        taxiDestRow=taxiDestCol=-1;
        score+=10;
        passengersDropped++;
        updateStatus("Trip complete! +10 points");
        // After every two trips, add a car if there is room. Timer() controls its speed.
        if(passengersDropped%2==0){
            spawnCar();
            updateStatus("Trip complete! +10 points. Traffic is faster now.");
        }
    } else {
        updateStatus("Drop off only on the green square.");
    }
}

// Rumaan 5. Collisions, traffic and taxi movement

// Deducts the given number of points, then ignores collisions for 500 ms.
// This keeps one long collision from taking points on every timer update.
void hit(int loss){
    int now=glutGet(GLUT_ELAPSED_TIME);
    if(now<taxiHitCooldown) return;
    score-=loss;
    taxiHitCooldown=now+500;
    updateStatus("Collision! -"+Num2Str(loss)+" points");
}

// Chooses the car collision penalty and lets hit() check the cooldown.
// The red taxi loses 3 points and the yellow taxi loses 2.
void hitCar(){
    if(taxiColor==RED_TAXI) hit(3);
    else hit(2);
}

// Returns the direction that keeps car i moving clockwise around its area.
int carDirection(int i){
    // The remainder gives the local position from 0 to 9 inside this area.
    int r=carRow[i]%10;
    int c=carCol[i]%10;
    if(r==0 && c<9) return 1;
    if(c==9 && r<9) return 2;
    if(r==9 && c>0) return 3;
    return 0;
}

// Moves each traffic car one square and checks whether it hits the taxi.
void moveTrafficCars(){
    for(int i=0;i<activeCarCount;i++){
        int d=carDirection(i);
        carRow[i]+=dRow[d];
        carCol[i]+=dCol[d];
        if(carRow[i]==taxiRow && carCol[i]==taxiCol) hitCar();
    }
}

// Awards 1 point per car passed while carrying a passenger.
// The taxi must keep going straight beside a car moving in the same direction.
void checkOvertake(int d){
    if(!taxiCarrying || lastDir!=d) return;
    for(int i=0;i<activeCarCount;i++){
        if(carDirection(i)!=d) continue;
        int rows=abs(taxiRow-carRow[i]);
        int cols=abs(taxiCol-carCol[i]);
        if(rows+cols!=1) continue;
        // For up or down, compare rows. For left or right, compare columns.
        if(dRow[d]!=0 && rows!=0) continue;
        if(dCol[d]!=0 && cols!=0) continue;
        score++;
        overtakesCount++;
        updateStatus("Overtake! +1 point");
    }
}

// Tries to move the taxi one square in direction d. It stops at buildings and the board boundary.
// A collision can cost points. The taxi moves only if the next square is clear.
void movePlayer(int d){
    int r=taxiRow+dRow[d];
    int c=taxiCol+dCol[d];
    if(!inside(r,c) || board[r][c]==BUILDING) return;

    if(board[r][c]==TREE || board[r][c]==BOX){
        if(taxiColor==RED_TAXI) hit(2);
        else hit(4);
    } else if(isPassengerAt(r,c)){
        hit(5);
    } else if(isCarAt(r,c)){
        hitCar();
    } else {
        checkOvertake(d);
        taxiRow=r;
        taxiCol=c;
        lastDir=d;
    }
}

// Rumaan 6. Automatic driving with breadth-first search (BFS)

// Uses breadth-first search (BFS) to find a shortest route on the current board.
// An empty taxi aims for a square beside a passenger. A full taxi aims for the drop-off.
void findPath(){
    bool seen[GRID_SIZE][GRID_SIZE]={};
    // FIFO queue. Read the oldest waiting square at i. Add each new one at count.
    int row[400],col[400],parent[400];
    int count=1;
    row[0]=taxiRow;
    col[0]=taxiCol;
    seen[taxiRow][taxiCol]=true;
    pathLength=0;

    bool incoming=false;
    // Skip occupied squares. If traffic is about to move, also avoid its next squares near the taxi.
    for(int i=0;i<activeCarCount;i++){
        seen[carRow[i]][carCol[i]]=true;
        if(nextTraffic<=nextMove+20){
            int d=carDirection(i);
            int r=carRow[i]+dRow[d];
            int c=carCol[i]+dCol[d];
            if(abs(r-taxiRow)+abs(c-taxiCol)==1) seen[r][c]=true;
            if(r==taxiRow && c==taxiCol) incoming=true;
        }
    }
    // Check all squares one step away before those two steps away, and so on.
    for(int i=0;i<count;i++){
        bool goal;
        if(taxiCarrying) goal=row[i]==taxiDestRow && col[i]==taxiDestCol;
        else goal=passengerNear(row[i],col[i])!=-1;

        if(goal && (i>0 || !incoming)){
            // Follow parent indexes to the start. The last saved cell is the first move.
            while(i>0){
                pathRows[pathLength]=row[i];
                pathCols[pathLength]=col[i];
                pathLength++;
                i=parent[i];
            }
            return;
        }

        for(int d=0;d<4;d++){
            int r=row[i]+dRow[d];
            int c=col[i]+dCol[d];
            if(!inside(r,c) || seen[r][c]) continue;
            if(board[r][c]!=ROAD || isPassengerAt(r,c)) continue;
            // Mark each square as soon as it joins the queue so it cannot be added twice.
            seen[r][c]=true;
            row[count]=r;
            col[count]=c;
            parent[count]=i; // Remember which square led here.
            count++;
        }
    }
    // If a car is coming and no route was found, try the first available escape square.
    if(incoming && count>1){
        pathRows[0]=row[1];
        pathCols[0]=col[1];
        pathLength=1;
    }
}

// Somia calls this from drive(). Handle the passenger, then try one automatic step.
// Plan again before each step because traffic can move.
void autoDriveStep(){
    if(taxiCarrying && atDestination()) handleSpace();
    else if(!taxiCarrying && passengerNear(taxiRow,taxiCol)!=-1) handleSpace();

    findPath();
    if(pathLength==0) return; // Wait until the next driving attempt.
    // The last stored square is the next step. Remove it from the remaining route.
    pathLength--;
    for(int d=0;d<4;d++){
        if(taxiRow+dRow[d]==pathRows[pathLength] &&
           taxiCol+dCol[d]==pathCols[pathLength]){
            movePlayer(d);
            return;
        }
    }
}
// ================== PART 2 OF 2 - SOMIA IQBAL (260201018) ==================
// Lines 513-956 | Drawing, menus, keyboard input, timer and program startup.
// Somia 7. Drawing the city and the taxi
// Converts a board column to the x-coordinate of the square's left edge in pixels.
int screenX(int col){
    return BOARD_X+col*CELL_SIZE;
}

// Converts a board row to the y-coordinate of the square's bottom edge.
// Rows count down from the top, but OpenGL measures y up from the bottom.
int screenY(int row){
    return BOARD_Y+(GRID_SIZE-1-row)*CELL_SIZE;
}

// Draws the city border, buildings and roads. During a trip it also marks
// the passenger's destination with a green square.
void drawBoard(){
    DrawRectangle(BOARD_X-4,BOARD_Y-4,
                  GRID_SIZE*CELL_SIZE+8,GRID_SIZE*CELL_SIZE+8,
                  colors[DARK_SLATE_GRAY]);

    for(int r=0;r<GRID_SIZE;r++){
        for(int c=0;c<GRID_SIZE;c++){
            int sx=screenX(c);
            int sy=screenY(r);

            if(board[r][c]==BUILDING){
                DrawSquare(sx,sy,CELL_SIZE,colors[BLACK]);
                DrawRectangle(sx+6,sy+6,CELL_SIZE-12,CELL_SIZE-12,colors[BLACKO]);
                DrawSquare(sx+10,sy+10,CELL_SIZE-20,colors[BLACK]);
            } else {
                DrawSquare(sx,sy,CELL_SIZE,colors[WHITE]);
                DrawLine(sx,sy,sx+CELL_SIZE,sy,1,colors[GAINSBORO]);
                DrawLine(sx,sy,sx,sy+CELL_SIZE,1,colors[GAINSBORO]);
            }
        }
    }

    if(taxiCarrying && taxiDestRow>=0){
        int dx=screenX(taxiDestCol);
        int dy=screenY(taxiDestRow);
        DrawSquare(dx+2,dy+2,CELL_SIZE-4,colors[GREEN]);
        DrawSquare(dx+9,dy+9,CELL_SIZE-18,colors[SPRING_GREEN]);
    }
}

// Show the unused steps from Rumaan's path arrays as blue dots in auto mode.
void drawAutoPath(){
    if(!autoMode || pathLength<=0) return;
    for(int i=0;i<pathLength;i++){
        int sx=screenX(pathCols[i]);
        int sy=screenY(pathRows[i]);
        DrawCircle(sx+CELL_SIZE/2.0f,sy+CELL_SIZE/2.0f,4.0f,colors[DODGER_BLUE]);
    }
}

// Looks for TREE and BOX cells and draws a tree or wooden box on each one.
void drawObstacles(){
    for(int r=0;r<GRID_SIZE;r++){
        for(int c=0;c<GRID_SIZE;c++){
            if(board[r][c]!=TREE && board[r][c]!=BOX) continue;

            int sx=screenX(c);
            int sy=screenY(r);

            if(board[r][c]==TREE){
                DrawRectangle(sx+15,sy+4,6,12,colors[SADDLE_BROWN]);
                DrawCircle(sx+16,sy+21,10,colors[FOREST_GREEN]);
            } else {
                DrawSquare(sx+6,sy+6,CELL_SIZE-12,colors[PERU]);
                DrawLine(sx+6,sy+6,sx+CELL_SIZE-6,sy+CELL_SIZE-6,2,colors[SADDLE_BROWN]);
                DrawLine(sx+6,sy+CELL_SIZE-6,sx+CELL_SIZE-6,sy+6,2,colors[SADDLE_BROWN]);
            }
        }
    }
}

// Draws a stick figure in the centre of each waiting passenger's square.
void drawPassengers(){
    for(int i=0;i<MAX_PASSENGERS;i++){
        int cx=screenX(pasCol[i])+CELL_SIZE/2;
        int cy=screenY(pasRow[i])+CELL_SIZE/2;

        DrawCircle(cx,cy+9,4.5f,colors[BLACK]);
        DrawLine(cx,cy+4,cx,cy-6,4,colors[CRIMSON]);
        DrawLine(cx-7,cy+1,cx+7,cy+1,3,colors[CRIMSON]);
        DrawLine(cx,cy-6,cx-5,cy-14,2,colors[BLACK]);
        DrawLine(cx,cy-6,cx+5,cy-14,2,colors[BLACK]);
    }
}

// Draws one car centred at (x,y). The colour and size come from color and scale.
// The board uses scale 1 and the menu uses scale 8.
void drawCar(int x,int y,int color,int scale){
    int s=scale;
    DrawRectangle(x-9*s,y,18*s,9*s,colors[BLACK]);
    DrawRectangle(x-7*s,y,14*s,7*s,colors[LIGHT_STEEL_BLUE]);
    DrawRectangle(x-14*s,y-7*s,28*s,10*s,colors[BLACK]);
    DrawRectangle(x-13*s,y-6*s,26*s,8*s,colors[color]);
    for(int i=-8;i<=8;i+=16){
        DrawCircle(x+i*s,y-6*s,4*s,colors[BLACK]);
        DrawCircle(x+i*s,y-6*s,2*s,colors[WHITE]);
    }
    // Only the taxis get a roof sign and a chequered stripe.
    if(color==RED || color==YELLOW){
        DrawRectangle(x-4*s,y+9*s,8*s,3*s,colors[color]);
        for(int i=-5;i<=3;i+=4)
            DrawSquare(x+i*s,y-3*s,2*s+1,colors[BLACK]);
    }
}

// Draws all traffic cars first, then draws the player's taxi in its chosen colour.
void drawCars(){
    int paint[4]={BLUE,TEAL,ROYAL_BLUE,MAGENTA};
    for(int i=0;i<activeCarCount;i++)
        drawCar(screenX(carCol[i])+16,screenY(carRow[i])+16,paint[i%4],1);

    int color=YELLOW;
    if(taxiColor==RED_TAXI) color=RED;
    drawCar(screenX(taxiCol)+16,screenY(taxiRow)+16,color,1);
}

// Draws the on-screen information, including the timer, score, trips,
// driving mode, controls and any message that has not expired.
void drawHUD(){
    // Add a leading zero for seconds below 10, so the clock reads 2:05 instead of 2:5.
    string clockText=Num2Str(secondsLeft/60)+":";
    if(secondsLeft%60<10) clockText+="0";
    clockText+=Num2Str(secondsLeft%60);

    DrawString(20,701,"RUSH HOUR",colors[GOLD]);
    DrawString(210,701,playerName,colors[WHITE]);
    DrawString(HUD_X,665,"Time left     "+clockText,colors[WHITE]);
    DrawString(HUD_X,615,"Score          "+Num2Str(score)+" / 100",colors[GOLD]);
    DrawString(HUD_X,565,"Trips           "+Num2Str(passengersDropped),colors[WHITE]);
    DrawString(HUD_X,520,"Overtakes   "+Num2Str(overtakesCount),colors[WHITE]);
    DrawString(HUD_X,475,"Traffic        "+Num2Str(activeCarCount),colors[WHITE]);
    DrawLine(HUD_X,445,965,445,2,colors[SLATE_GRAY]);

    if(taxiCarrying) DrawString(HUD_X,400,"Go to the green square",colors[SPRING_GREEN]);
    else DrawString(HUD_X,400,"Find a passenger",colors[GOLD]);
    if(autoMode) DrawString(HUD_X,335,"Auto drive on",colors[SPRING_GREEN]);
    else DrawString(HUD_X,335,"Manual driving",colors[WHITE]);

    DrawString(HUD_X,265,"Arrows    Drive",colors[WHITE]);
    DrawString(HUD_X,220,"Space      Pick up / drop",colors[WHITE]);
    DrawString(HUD_X,175,"A             Auto on / off",colors[WHITE]);
    DrawString(HUD_X,130,"M            Main menu",colors[WHITE]);
    DrawString(HUD_X,85,"Esc          Exit",colors[WHITE]);
    if(glutGet(GLUT_ELAPSED_TIME)<statusTimer)
        DrawString(20,12,statusMessage,colors[GOLD]);
}

// Somia 8. Menus and results

// Draws the shared menu background, large taxi and credits.
// The title argument supplies the heading for the current screen.
void drawPanel(string title){
    DrawRectangle(410,0,591,731,colors[ALICE_BLUE]);
    for(int i=0;i<12;i++){
        DrawSquare(44+20*i,644+10*(i%2),11,colors[GOLD]);
        DrawSquare(54+20*i,654-10*(i%2),11,colors[GOLD]);
    }
    DrawString(44,583,"R U S H   H O U R",colors[WHITE]);
    DrawString(44,537,"100 points in 3 minutes",colors[GOLD]);
    int color=YELLOW;
    if(selectedColorChoice==RED_TAXI) color=RED;
    if(currentScreen==GAMEOVER && taxiColor==RED_TAXI) color=RED;
    drawCar(196,348,color,8);
    DrawLine(40,258,365,258,3,colors[SLATE_GRAY]);
    DrawString(44,143,"Muhammad Rumaan (260201080)",colors[WHITE]);
    DrawString(44,98,"Somia Iqbal (260201018)",colors[WHITE]);
    DrawString(460,607,title,colors[BLACK]);
    DrawLine(460,580,946,580,2,colors[TEAL]);
}

// Shows the four numbered choices for starting, viewing scores, reading help or exiting.
void drawMainMenu(){
    drawPanel("MAIN MENU");
    DrawString(460,495,"1     Start new game",colors[BLACK]);
    DrawString(460,425,"2     Top five drivers",colors[BLACK]);
    DrawString(460,355,"3     How to play",colors[BLACK]);
    DrawString(460,285,"4     Exit",colors[BLACK]);
    DrawString(460,100,"Press a number to choose.",colors[TEAL]);
}

// Displays each player's rank, name and score, or a message if the list is empty.
void drawLeaderboard(){
    drawPanel("TOP FIVE DRIVERS");
    if(highCount==0) DrawString(460,440,"No scores yet.",colors[BLACK]);
    for(int i=0;i<highCount;i++){
        int y=500-65*i;
        DrawString(460,y,Num2Str(i+1),colors[TEAL]);
        DrawString(515,y,highNames[i],colors[BLACK]);
        DrawString(873,y,Num2Str(highScores[i]),colors[BLACK]);
    }
    DrawString(460,100,"B or Esc     Main menu",colors[TEAL]);
}

// Shows the taxi choices first, then the name entry screen with a typing cursor.
void drawSetup(){
    if(currentScreen==SETUP){
        drawPanel("CHOOSE YOUR TAXI");
        DrawString(460,490,"1     Yellow taxi     Faster",colors[BLACK]);
        DrawString(460,420,"2     Red taxi          Lower obstacle penalty",colors[BLACK]);
        DrawString(460,350,"3     Random colour",colors[BLACK]);
    } else {
        drawPanel("ENTER YOUR NAME");
        DrawString(460,463,playerName+"_",colors[BLACK]);
        DrawLine(460,445,946,445,2,colors[SLATE_GRAY]);
        DrawString(460,385,"Enter up to 16 characters.",colors[BLACK]);
        DrawString(460,290,"Press Enter to drive.",colors[TEAL]);
    }
    DrawString(460,100,"Esc     Back",colors[TEAL]);
}

// Explains the driving keys, passenger controls, rewards and collision penalties.
void drawHelp(){
    drawPanel("HOW TO PLAY");
    DrawString(460,515,"Use the arrow keys to drive.",colors[BLACK]);
    DrawString(460,465,"Press Space beside a passenger to pick up.",colors[BLACK]);
    DrawString(460,415,"Press Space on the green square for +10.",colors[BLACK]);
    DrawString(460,365,"Pass a car with a passenger for +1.",colors[BLACK]);
    DrawString(460,315,"Person -5       Tree or box -4 yellow, -2 red",colors[BLACK]);
    DrawString(460,265,"Car -2 yellow, -3 red",colors[BLACK]);
    DrawString(460,215,"A toggles automatic driving.",colors[BLACK]);
    DrawString(460,100,"B or Esc     Main menu",colors[TEAL]);
}

// Shows a win for 100 or more points when time runs out.
// Also displays the final statistics and whether the score was saved.
void drawGameOver(){
    if(score>=WIN_SCORE) drawPanel("YOU WIN!");
    else drawPanel("TIME IS UP");
    DrawString(460,515,playerName,colors[BLACK]);
    DrawString(460,455,"Final score     "+Num2Str(score),colors[BLACK]);
    DrawString(460,395,"Trips               "+Num2Str(passengersDropped),colors[BLACK]);
    DrawString(460,335,"Overtakes       "+Num2Str(overtakesCount),colors[BLACK]);
    DrawString(460,245,scoreMessage,colors[TEAL]);
    DrawString(460,100,"R     Play again           M     Main menu",colors[TEAL]);
}

// Somia 9. Window and display

// Sets up 2D drawing so (0,0) is the bottom-left corner of the window
// and (width,height) is the top-right corner.
void SetCanvasSize(int width,int height){
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0,width,0,height,-1,1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

// FreeGLUT calls this to redraw the window. It chooses a screen using currentScreen,
// draws its contents and displays the finished frame.
void GameDisplay(){
    glClearColor(0.055f,0.105f,0.17f,1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    switch(currentScreen){
        case MAIN_MENU: drawMainMenu(); break;
        case LEADERBOARD: drawLeaderboard(); break;
        case SETUP:
        case ENTER_NAME: drawSetup(); break;
        case HELP: drawHelp(); break;
        case GAMEOVER: drawGameOver(); break;
        case PLAYING:
            drawBoard();
            drawAutoPath();
            drawObstacles();
            drawPassengers();
            drawCars();
            drawHUD();
            break;
    }
    // Show the completed frame in one swap to prevent flicker.
    glutSwapBuffers();
}

// Somia 10. Keyboard input and timing

// Converts an arrow key to a direction number from 0 to 3.
// Returns -1 for any other key.
int arrowDirection(int key){
    switch(key){
        case GLUT_KEY_UP: return 0;
        case GLUT_KEY_RIGHT: return 1;
        case GLUT_KEY_DOWN: return 2;
        case GLUT_KEY_LEFT: return 3;
    }
    return -1;
}

// When a move is due, call Rumaan's autoDriveStep() or movePlayer().
// The yellow taxi waits 100 ms between attempts. The red taxi waits 150 ms.
void drive(int now){
    if(now<nextMove) return;
    if(!autoMode && heldDir==-1) return;

    if(taxiColor==YELLOW_TAXI) nextMove=now+100;
    else nextMove=now+150;
    if(autoMode) autoDriveStep();
    else movePlayer(heldDir);
}

// When an arrow key is pressed in manual mode, remembers the direction
// and asks drive() to try a move immediately.
void NonPrintableKeys(int key,int x,int y){
    if(currentScreen==PLAYING && !autoMode){
        heldDir=arrowDirection(key);
        drive(glutGet(GLUT_ELAPSED_TIME));
    }
}

// Stops manual movement when the player releases the active arrow key.
void releaseKey(int key,int x,int y){
    if(heldDir==arrowDirection(key)) heldDir=-1;
}

// Handles keyboard input according to the current screen, including menu choices,
// name entry, Space for passengers, A for auto-drive and R to play again.
void PrintableKeys(unsigned char key,int x,int y){
    if(key==KEY_ESC){
        if(currentScreen==MAIN_MENU || currentScreen==PLAYING || currentScreen==GAMEOVER)
            glutLeaveMainLoop();
        else if(currentScreen==ENTER_NAME) currentScreen=SETUP;
        else currentScreen=MAIN_MENU;
    } else if(currentScreen==MAIN_MENU){
        switch(key){
            case '1': currentScreen=SETUP; break;
            case '2': currentScreen=LEADERBOARD; break;
            case '3': currentScreen=HELP; break;
            case '4': glutLeaveMainLoop(); break;
        }
    } else if(currentScreen==HELP || currentScreen==LEADERBOARD){
        if(key=='b' || key=='B') currentScreen=MAIN_MENU;
    } else if(currentScreen==SETUP){
        if(key>='1' && key<='3'){
            // Convert the keys 1, 2 and 3 into the choices 0, 1 and 2.
            selectedColorChoice=key-'1';
            playerName="";
            currentScreen=ENTER_NAME;
        }
    } else if(currentScreen==ENTER_NAME){
        // Key code 13 means Enter and 8 means Backspace.
        if(key==13 && playerName!="") initNewGame();
        else if(key==8 && playerName!="") playerName.erase(playerName.size()-1);
        else if(playerName.size()<16){
            if((key>='a' && key<='z') || (key>='A' && key<='Z') ||
               (key>='0' && key<='9') || (key==' ' && playerName!=""))
                playerName+=key;
        }
    } else if(currentScreen==PLAYING){
        if(key==' ') handleSpace();
        if(key=='m' || key=='M') currentScreen=MAIN_MENU;
        if(key=='a' || key=='A'){
            autoMode=!autoMode;
            // Clear the old direction and route whenever the driving mode changes.
            heldDir=-1;
            pathLength=0;
        }
    } else if(currentScreen==GAMEOVER){
        if(key=='r' || key=='R') initNewGame();
        if(key=='m' || key=='M') currentScreen=MAIN_MENU;
    }
    glutPostRedisplay();
}

// Update time and traffic, then call drive(). When time runs out,
// show the result and call Rumaan's saveHighScores() once.
void Timer(int unused){
    if(currentScreen==PLAYING){
        int now=glutGet(GLUT_ELAPSED_TIME);
        int elapsed=now-startTime;
        secondsLeft=GAME_TIME_MS/1000-elapsed/1000;
        if(secondsLeft<=0){
            currentScreen=GAMEOVER;
            saveHighScores();
        } else {
            if(now>=nextTraffic){
                moveTrafficCars();
                // Every two completed trips shorten the delay between traffic moves.
                nextTraffic=now+200+700/(2+passengersDropped/2);
            }
            drive(now);
        }
        glutPostRedisplay();
    }
    // Ask FreeGLUT to call Timer again in 20 milliseconds.
    glutTimerFunc(20,Timer,0);
}

// Somia 11. Colours and program startup

// Stores a colour in the palette. Dividing each red, green and blue value
// by 255 converts the range 0 to 255 into the range 0 to 1 used by OpenGL.
void setColor(int color,int red,int green,int blue){
    colors[color][0]=red/255.0;
    colors[color][1]=green/255.0;
    colors[color][2]=blue/255.0;
}

// Starts the program. It loads scores, creates the window and tells FreeGLUT
// which functions to call for drawing, keyboard input and timed updates.
int main(int argc,char *argv[]){
    int windowWidth=1000;
    int windowHeight=730;
    setColor(YELLOW,255,222,24);
    setColor(GOLD,255,195,45);
    setColor(TEAL,0,107,106);
    setColor(FOREST_GREEN,17,139,83);
    setColor(SPRING_GREEN,52,248,143);
    setColor(DODGER_BLUE,20,127,224);
    setColor(BLACKO,37,54,68);
    setColor(GAINSBORO,222,227,231);

    InitRandomizer();
    // Allocate five score slots before calling loadHighScores() from Part 1.
    highScores=new int[MAX_HIGHSCORES];
    loadHighScores();

    glutInit(&argc,argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE,GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glutInitWindowPosition(30,15);
    glutInitWindowSize(windowWidth,windowHeight);
    glutCreateWindow("Rush Hour - Muhammad Rumaan & Somia Iqbal");
    SetCanvasSize(windowWidth,windowHeight);

    // Register the functions FreeGLUT will call when each event happens.
    glutDisplayFunc(GameDisplay);
    glutSpecialFunc(NonPrintableKeys);
    glutKeyboardFunc(PrintableKeys);
    glutSpecialUpFunc(releaseKey);
    glutIgnoreKeyRepeat(1);
    glutTimerFunc(20,Timer,0);

    // Process events until the player closes the game.
    glutMainLoop();
    // Release the array that was allocated with new[] on line 932.
    delete[] highScores;
    return 0;
}

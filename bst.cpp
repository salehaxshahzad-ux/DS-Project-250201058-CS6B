#include <iostream>
#include <fstream>
#include <conio.h>
#include <windows.h>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <iomanip>

using namespace std;
using namespace std::chrono;

const int NUM_LANES = 5;
const int ROAD_ROWS = 15;
const int METERS_PER_ROW = 5;

struct TrackObject { int id, lane, distance, type; char symbol; int color; };
struct BSTNode {
    TrackObject data;
    BSTNode *left, *right;
    BSTNode(TrackObject d) : data(d), left(nullptr), right(nullptr) {}
};

class BSTEngine {
private:
    BSTNode* root;
    int nodeCount;
    long long comparisons;

    int cmpKey(const TrackObject& a, const TrackObject& b) {
        comparisons++; if (a.distance != b.distance) return (a.distance < b.distance) ? -1 : 1;
        comparisons++; if (a.lane != b.lane) return (a.lane < b.lane) ? -1 : 1;
        comparisons++; if (a.id != b.id) return (a.id < b.id) ? -1 : 1;
        return 0;
    }

    BSTNode* findMinNode(BSTNode* n, BSTNode*& parent) {
        parent = nullptr;
        while (n && n->left) { comparisons++; parent = n; n = n->left; }
        return n;
    }

public:
    BSTEngine() : root(nullptr), nodeCount(0), comparisons(0) {}
    ~BSTEngine() { clear(); }

    const char* name() const { return "BST"; }
    void resetMetrics() { comparisons = 0; }
    long long getComparisons() const { return comparisons; }
    int size() const { return nodeCount; }
    double memoryMB() const {
        return (double)(sizeof(BSTEngine) + (long long)nodeCount * sizeof(BSTNode)) / (1024.0 * 1024.0);
    }

    void clear() {
        if (!root) { nodeCount = 0; return; }
        BSTNode* stk[4096];
        int top = 0;
        stk[top++] = root;
        while (top > 0) {
            BSTNode* c = stk[--top];
            if (c->left && top < 4096) stk[top++] = c->left;
            if (c->right && top < 4096) stk[top++] = c->right;
            delete c;
        }
        root = nullptr;
        nodeCount = 0;
    }

    void spawn(int id, int lane, int distance, int type) {
        if (lane < 0 || lane >= NUM_LANES) return;
        TrackObject obj = {id, lane, distance, type, (char)('A' + (rand() % 26)), 9 + (rand() % 6)};
        BSTNode* newNode = new BSTNode(obj);
        if (!root) { root = newNode; nodeCount++; return; }
        BSTNode* cur = root;
        BSTNode* parent = nullptr;
        while (cur) {
            parent = cur;
            if (cmpKey(obj, cur->data) < 0) cur = cur->left;
            else cur = cur->right;
        }
        if (cmpKey(obj, parent->data) < 0) parent->left = newNode;
        else parent->right = newNode;
        nodeCount++;
    }

    bool findNextObject(int lane, int currentDist, TrackObject& outObj) {
        if (!root) return false;
        bool found = false;
        int bestDist = 2147483647;
        BSTNode* stk[512];
        int top = 0;
        stk[top++] = root;
        while (top > 0) {
            BSTNode* cur = stk[--top];
            comparisons++;
            if (cur->data.lane == lane && cur->data.distance >= currentDist) {
                comparisons++;
                if (cur->data.distance < bestDist) { bestDist = cur->data.distance; outObj = cur->data; found = true; }
            }
            if (cur->left && cur->data.distance >= currentDist && top < 512) stk[top++] = cur->left;
            if (cur->right && top < 512) stk[top++] = cur->right;
        }
        return found;
    }

    bool collide(int lane, int carDist, int hitWindow, TrackObject& hitObj) {
        if (!root) return false;
        int minD = carDist - hitWindow, maxD = carDist + hitWindow;
        BSTNode* stk[512];
        int top = 0;
        stk[top++] = root;
        while (top > 0) {
            BSTNode* cur = stk[--top];
            comparisons++;
            if (cur->data.lane == lane && cur->data.distance >= minD && cur->data.distance <= maxD) {
                hitObj = cur->data;
                return true;
            }
            if (cur->left && cur->data.distance >= minD && top < 512) stk[top++] = cur->left;
            if (cur->right && cur->data.distance <= maxD && top < 512) stk[top++] = cur->right;
        }
        return false;
    }

    bool removeObject(int id, int lane, int distance) {
        TrackObject target = {id, lane, distance, 0, 'A', 15};
        BSTNode* cur = root; BSTNode* parent = nullptr; int dir = 0;
        while (cur) {
            int c = cmpKey(target, cur->data);
            if (c == 0) break;
            parent = cur;
            if (c < 0) { cur = cur->left; dir = -1; }
            else { cur = cur->right; dir = 1; }
        }
        if (!cur) return false;
        nodeCount--;
        if (!cur->left || !cur->right) {
            BSTNode* child = cur->left ? cur->left : cur->right;
            if (!parent) root = child;
            else if (dir < 0) parent->left = child;
            else parent->right = child;
            delete cur;
            return true;
        }
        BSTNode* succParent = nullptr;
        BSTNode* succ = findMinNode(cur->right, succParent);
        cur->data = succ->data;
        if (succParent) succParent->left = succ->right;
        else cur->right = succ->right;
        delete succ;
        return true;
    }

    int moveCar(int lane, int& carDist, int step, int hitWindow, bool& crashed, TrackObject& hitObj) {
        carDist += step;
        crashed = collide(lane, carDist, hitWindow, hitObj);
        int cutoff = carDist - hitWindow, removed = 0;
        while (root && root->data.distance < cutoff && removed < 32) {
            comparisons++;
            BSTNode* target = root; BSTNode* parent = nullptr;
            while (target->left) { comparisons++; parent = target; target = target->left; }
            BSTNode* replacement = target->right;
            if (!parent) root = replacement;
            else parent->left = replacement;
            delete target;
            nodeCount--;
            removed++;
        }
        return removed;
    }

    void getVisibleObjects(int carDist, TrackObject* outList, int& outCount, int maxOut) {
        outCount = 0;
        if (!root) return;
        int minD = carDist - METERS_PER_ROW, maxD = carDist + ROAD_ROWS * METERS_PER_ROW;
        BSTNode* stk[512];
        int top = 0;
        stk[top++] = root;
        while (top > 0 && outCount < maxOut) {
            BSTNode* cur = stk[--top];
            if (cur->data.distance >= minD && cur->data.distance <= maxD) outList[outCount++] = cur->data;
            if (cur->left && cur->data.distance >= minD && top < 512) stk[top++] = cur->left;
            if (cur->right && cur->data.distance <= maxD && top < 512) stk[top++] = cur->right;
        }
    }
};

void seedFairWaves(BSTEngine& eng, int targetObjects, int startDist = 35) {
    int spawned = 0, waveDist = startDist;
    while (spawned < targetObjects) {
        int obstaclesInWave = 2 + (rand() % 2);
        bool usedLane[NUM_LANES] = {false};
        for (int k = 0; k < obstaclesInWave && spawned < targetObjects; k++) {
            int lane = rand() % NUM_LANES;
            while (usedLane[lane]) lane = (lane + 1) % NUM_LANES;
            usedLane[lane] = true;
            eng.spawn(++spawned, lane, waveDist, 1 + (rand() % 3));
        }
        waveDist += 20;
    }
}

void exportSampleObjectsCSV(int targetObjects) {
    ofstream objCsv("track_objects_bst.csv");
    objCsv << "id,lane,distance,type\n";
    srand(20261216);
    int spawned = 0, waveDist = 35;
    while (spawned < targetObjects) {
        int obstaclesInWave = 2 + (rand() % 2);
        bool usedLane[NUM_LANES] = {false};
        for (int k = 0; k < obstaclesInWave && spawned < targetObjects; k++) {
            int lane = rand() % NUM_LANES;
            while (usedLane[lane]) lane = (lane + 1) % NUM_LANES;
            usedLane[lane] = true;
            int type = 1 + (rand() % 3);
            objCsv << (++spawned) << "," << lane << "," << waveDist << "," << type << "\n";
        }
        waveDist += 20;
    }
    objCsv.close();
}

void drawGameFrame(HANDLE hConsole, int playerLane, int carDist, int score, BSTEngine& eng, long long lastComps, const char* status) {
    COORD pos = {0, 0}; SetConsoleCursorPosition(hConsole, pos);
    TrackObject vis[128]; int visCount = 0; eng.getVisibleObjects(carDist, vis, visCount, 128);
    const int playerRow = 12;
    for (int r = 0; r < ROAD_ROWS; r++) {
        int rMin = carDist + (playerRow - r) * METERS_PER_ROW - 2, rMax = rMin + 4;
        SetConsoleTextAttribute(hConsole, 8); cout << " | ";
        for (int l = 0; l < NUM_LANES; l++) {
            bool printed = false;
            if (r == playerRow && l == playerLane) { SetConsoleTextAttribute(hConsole, 15); cout << "[CAR]"; printed = true; }
            else for (int k = 0; k < visCount; k++) if (vis[k].lane == l && vis[k].distance >= rMin && vis[k].distance <= rMax) {
                SetConsoleTextAttribute(hConsole, vis[k].color); cout << " <" << vis[k].symbol << "> "; printed = true; break;
            }
            if (!printed) cout << "     "; SetConsoleTextAttribute(hConsole, 8); cout << " | ";
        }
        cout << "\n";
    }
    SetConsoleTextAttribute(hConsole, 14);
    cout << "\n===================================================\n";
    cout << " SCORE: " << setw(5) << left << score << " | DIST: " << setw(6) << carDist << "m | OBJECTS: " << eng.size() << "   \n";
    cout << " [" << eng.name() << "] Frame Comps: " << setw(10) << lastComps << " (" << status << ")\n";
    cout << " Controls: <- / -> or A/D to dodge | Q to quit     \n";
    cout << "===================================================\n";
    SetConsoleTextAttribute(hConsole, 15);
}

void playLiveGame(int initialObjects) {
    system("cls"); HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    cout << "Seeding " << initialObjects << " objects into BST...\n" << flush;
    srand(20261216); BSTEngine eng; seedFairWaves(eng, initialObjects, 35);
    system("cls");
    int playerLane = NUM_LANES / 2, carDist = -20, score = 0; bool gameOver = false; TrackObject hitObj;
    drawGameFrame(hConsole, playerLane, carDist, score, eng, 0, "START"); Sleep(1000);
    while (!gameOver && eng.size() > 0) {
        if (_kbhit()) {
            int ch = _getch(); if (ch == 'q' || ch == 'Q') break;
            if ((ch == 'a' || ch == 'A') && playerLane > 0) playerLane--;
            else if ((ch == 'd' || ch == 'D') && playerLane < NUM_LANES - 1) playerLane++;
            else if (ch == 0 || ch == 224) { ch = _getch(); if (ch == 75 && playerLane > 0) playerLane--; if (ch == 77 && playerLane < NUM_LANES - 1) playerLane++; }
        }
        eng.resetMetrics(); bool crashed = false;
        score += eng.moveCar(playerLane, carDist, 5, 2, crashed, hitObj);
        drawGameFrame(hConsole, playerLane, carDist, score, eng, eng.getComparisons(), "LIVE");
        if (crashed && carDist >= 0) gameOver = true; Sleep(65);
    }
    SetConsoleTextAttribute(hConsole, 12); cout << "\n*** CRASH / RUN COMPLETE! Final Score: " << score << " at " << carDist << "m ***\n";
    SetConsoleTextAttribute(hConsole, 15); system("pause");
}

void runBenchmark() {
    ofstream csv("benchmark_bst.csv");
    csv << "Structure,N,OpsCount,Spawn_ms,MixedOps_ms,RAM_MB,Comparisons\n";
    csv.flush();

    cout << "\n" << left << setw(10) << "N" << setw(10) << "Ops" << setw(14) << "Spawn(ms)"
         << setw(14) << "Mixed(ms)" << setw(12) << "RAM(MB)" << setw(18) << "Comparisons\n";
    cout << string(78, '-') << "\n";

    int sizes[] = {10000, 25000, 50000, 100000};
    for (int n : sizes) {
        cout << "Running N=" << n << "...\n" << flush;
        srand(20261216); BSTEngine eng;
        auto t0 = high_resolution_clock::now(); seedFairWaves(eng, n, 35); auto t1 = high_resolution_clock::now();

        eng.resetMetrics(); TrackObject obj, hit; bool crashed = false; int d = 5000;
        int opLimit = (n <= 50000) ? 3000 : 1000;
        auto q0 = high_resolution_clock::now();
        for (int i = 0; i < opLimit; i++) eng.findNextObject(i % NUM_LANES, d + i * 20, obj);
        for (int i = 0; i < opLimit; i++) eng.collide(i % NUM_LANES, d + i * 20, 2, hit);
        for (int i = 1; i <= opLimit && i <= n; i++) eng.removeObject(i, (i - 1) % NUM_LANES, 35 + ((i - 1) / 3) * 20);
        for (int i = 0; i < opLimit && eng.size() > 0; i++) { eng.moveCar(i % NUM_LANES, d, 5, 2, crashed, hit); if (crashed) { d += 20; crashed = false; } }
        auto q1 = high_resolution_clock::now();

        double spawnMs = duration<double, milli>(t1 - t0).count();
        double opsMs = duration<double, milli>(q1 - q0).count();
        double ram = eng.memoryMB();
        int totalOps = opLimit * 4;
        cout << left << setw(10) << n << setw(10) << totalOps << setw(14) << fixed << setprecision(2)
             << spawnMs << setw(14) << opsMs << setw(12) << ram << setw(18) << eng.getComparisons() << "\n";
        csv << "BST," << n << "," << totalOps << "," << spawnMs << "," << opsMs << "," << ram << "," << eng.getComparisons() << "\n";
        csv.flush();
    }
    csv.close();
    exportSampleObjectsCSV(100000);
    cout << "\nSaved benchmark_bst.csv and track_objects_bst.csv\n";
}

int main() {
    srand((unsigned int)time(0));
    while (true) {
        system("cls");
        cout << "=== TurboLane (5-Lane High-Speed): BST ===\n";
        cout << "1. Play Live Game (1,000 Track Objects)\n2. Play Live Game (100,000 Track Objects)\n3. Run Benchmark & CSV (10k, 25k, 50k, 100k)\n4. Exit\nChoice: ";
        int c; cin >> c;
        if (c == 1) playLiveGame(1000); else if (c == 2) playLiveGame(100000); else if (c == 3) { runBenchmark(); system("pause"); } else break;
    }
    return 0;
}

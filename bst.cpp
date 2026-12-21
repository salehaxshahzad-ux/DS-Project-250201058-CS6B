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
struct BSTNode { TrackObject data; BSTNode *left, *right; BSTNode(TrackObject d) : data(d), left(nullptr), right(nullptr) {} };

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

    BSTNode* insertRec(BSTNode* n, TrackObject obj) {
        if (!n) { nodeCount++; return new BSTNode(obj); }
        if (cmpKey(obj, n->data) < 0) n->left = insertRec(n->left, obj);
        else n->right = insertRec(n->right, obj);
        return n;
    }

    void findNextRec(BSTNode* n, int lane, int dist, bool& found, TrackObject& best) {
        if (!n) return;
        comparisons++;
        if (n->data.distance < dist) findNextRec(n->right, lane, dist, found, best);
        else {
            findNextRec(n->left, lane, dist, found, best);
            comparisons++;
            if (n->data.lane == lane && n->data.distance >= dist) {
                comparisons++;
                if (!found || n->data.distance < best.distance) { best = n->data; found = true; }
            }
            if (!found) findNextRec(n->right, lane, dist, found, best);
        }
    }

    void collideRec(BSTNode* n, int lane, int minD, int maxD, bool& hit, TrackObject& hitObj) {
        if (!n || hit) return;
        comparisons++; if (n->data.distance >= minD) collideRec(n->left, lane, minD, maxD, hit, hitObj);
        if (hit) return;
        comparisons++; if (n->data.lane == lane && n->data.distance >= minD && n->data.distance <= maxD) { hit = true; hitObj = n->data; return; }
        comparisons++; if (n->data.distance <= maxD) collideRec(n->right, lane, minD, maxD, hit, hitObj);
    }

    BSTNode* minRec(BSTNode* n) { if (!n || !n->left) return n; comparisons++; return minRec(n->left); }

    BSTNode* deleteRec(BSTNode* n, TrackObject target, bool& removed) {
        if (!n) return nullptr;
        int c = cmpKey(target, n->data);
        if (c < 0) n->left = deleteRec(n->left, target, removed);
        else if (c > 0) n->right = deleteRec(n->right, target, removed);
        else {
            removed = true; nodeCount--;
            if (!n->left) { BSTNode* r = n->right; delete n; return r; }
            if (!n->right) { BSTNode* l = n->left; delete n; return l; }
            BSTNode* s = minRec(n->right); n->data = s->data; bool d = false;
            n->right = deleteRec(n->right, s->data, d); nodeCount++;
        }
        return n;
    }

    void collectPassedRec(BSTNode* n, int cutoff, TrackObject* out, int& idx, int maxIdx) {
        if (!n || idx >= maxIdx) return;
        comparisons++;
        collectPassedRec(n->left, cutoff, out, idx, maxIdx);
        if (n->data.distance < cutoff && idx < maxIdx) out[idx++] = n->data;
        if (n->data.distance < cutoff) collectPassedRec(n->right, cutoff, out, idx, maxIdx);
    }

    void visibleRec(BSTNode* n, int minD, int maxD, TrackObject* out, int& idx, int maxIdx) {
        if (!n || idx >= maxIdx) return;
        if (n->data.distance >= minD) visibleRec(n->left, minD, maxD, out, idx, maxIdx);
        if (idx < maxIdx && n->data.distance >= minD && n->data.distance <= maxD) out[idx++] = n->data;
        if (idx < maxIdx && n->data.distance <= maxD) visibleRec(n->right, minD, maxD, out, idx, maxIdx);
    }

public:
    BSTEngine() : root(nullptr), nodeCount(0), comparisons(0) {}
    ~BSTEngine() {
        if (!root) return;
        BSTNode** stk = new BSTNode*[nodeCount + 16]; int top = 0; stk[top++] = root;
        while (top > 0) { BSTNode* c = stk[--top]; if (c->left) stk[top++] = c->left; if (c->right) stk[top++] = c->right; delete c; }
        delete[] stk;
    }

    const char* name() const { return "Recursive BST"; }
    void resetMetrics() { comparisons = 0; }
    long long getComparisons() const { return comparisons; }
    int size() const { return nodeCount; }
    double memoryMB() const { return (double)(sizeof(BSTEngine) + (long long)nodeCount * sizeof(BSTNode)) / (1024.0 * 1024.0); }

    void spawn(int id, int lane, int distance, int type) {
        if (lane >= 0 && lane < NUM_LANES) root = insertRec(root, {id, lane, distance, type, (char)('A' + (rand() % 26)), 9 + (rand() % 6)});
    }
    bool findNextObject(int lane, int currentDist, TrackObject& outObj) { bool f = false; findNextRec(root, lane, currentDist, f, outObj); return f; }
    bool collide(int lane, int carDist, int hitWindow, TrackObject& hitObj) { bool h = false; collideRec(root, lane, carDist - hitWindow, carDist + hitWindow, h, hitObj); return h; }

    int moveCar(int lane, int& carDist, int step, int hitWindow, bool& crashed, TrackObject& hitObj) {
        carDist += step;
        crashed = collide(lane, carDist, hitWindow, hitObj);
        int cap = nodeCount + 1;
        TrackObject* passed = new TrackObject[cap];
        int cnt = 0;
        collectPassedRec(root, carDist - hitWindow, passed, cnt, cap);
        for (int i = 0; i < cnt; i++) { bool d = false; root = deleteRec(root, passed[i], d); }
        delete[] passed;
        return cnt;
    }

    void getVisibleObjects(int carDist, TrackObject* outList, int& outCount, int maxOut) {
        outCount = 0;
        visibleRec(root, carDist - METERS_PER_ROW, carDist + ROAD_ROWS * METERS_PER_ROW, outList, outCount, maxOut);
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

void drawGameFrame(HANDLE hConsole, int playerLane, int carDist, int score, BSTEngine& eng, long long lastComps, const char* banner) {
    SetConsoleCursorPosition(hConsole, {0, 0});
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
    cout << " [" << eng.name() << "] Frame Comparisons: " << setw(10) << lastComps << " (" << banner << ")\n";
    cout << " Controls: <- / -> or A/D to dodge | Q to quit     \n";
    cout << "===================================================\n";
    SetConsoleTextAttribute(hConsole, 15);
}

void playLiveGame(int initialObjects) {
    system("cls"); HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    BSTEngine eng; seedFairWaves(eng, initialObjects, 35);
    int playerLane = NUM_LANES / 2, carDist = -20, score = 0; bool gameOver = false; TrackObject hitObj;
    drawGameFrame(hConsole, playerLane, carDist, score, eng, 0, "1s START"); Sleep(1000);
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
    ofstream csv("benchmark_bst.csv"); csv << "Structure,N,Spawn_ms,Ops_ms,RAM_MB,Comparisons\n";
    cout << "\n" << left << setw(10) << "N" << setw(14) << "Spawn(ms)" << setw(14) << "Ops(ms)" << setw(12) << "RAM(MB)" << setw(18) << "Comparisons\n";
    cout << string(68, '-') << "\n";
    int sizes[] = {10000, 25000, 50000, 100000};
    for (int n : sizes) {
        srand(20261216); BSTEngine eng;
        auto t0 = high_resolution_clock::now(); seedFairWaves(eng, n, 35); auto t1 = high_resolution_clock::now();
        eng.resetMetrics(); TrackObject obj, hit; bool crashed = false; int dummyDist = 6000;
        auto q0 = high_resolution_clock::now();
        for (int i = 0; i < 500; i++) { eng.findNextObject(i % NUM_LANES, 5000 + i * 20, obj); eng.collide(i % NUM_LANES, 5000 + i * 20, 2, hit); }
        eng.moveCar(2, dummyDist, 5, 2, crashed, hit);
        auto q1 = high_resolution_clock::now();
        double spawnMs = duration<double, milli>(t1 - t0).count(), opsMs = duration<double, milli>(q1 - q0).count(), ram = eng.memoryMB();
        cout << left << setw(10) << n << setw(14) << fixed << setprecision(2) << spawnMs << setw(14) << opsMs << setw(12) << ram << setw(18) << eng.getComparisons() << "\n";
        csv << "BST," << n << "," << spawnMs << "," << opsMs << "," << ram << "," << eng.getComparisons() << "\n";
    }
    csv.close(); cout << "Saved benchmark_bst.csv\n";
}

int main() {
    srand((unsigned int)time(0));
    while (true) {
        system("cls");
        cout << "=== TurboLane (5-Lane High-Speed): Recursive BST ===\n";
        cout << "1. Play Live Game (1,000 Track Objects)\n2. Play Live Game (100,000 Track Objects)\n3. Run Benchmark & CSV (10k, 25k, 50k, 100k)\n4. Exit\nChoice: ";
        int c; cin >> c;
        if (c == 1) playLiveGame(1000); else if (c == 2) playLiveGame(100000); else if (c == 3) { runBenchmark(); system("pause"); } else break;
    }
    return 0;
}

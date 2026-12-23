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
struct ListNode { TrackObject data; ListNode* next; ListNode(TrackObject d) : data(d), next(nullptr) {} };

class LinkedListArrayEngine {
private:
    ListNode* heads[NUM_LANES]; ListNode* tails[NUM_LANES]; int counts[NUM_LANES]; long long comparisons;

public:
    LinkedListArrayEngine() : comparisons(0) {
        for (int l = 0; l < NUM_LANES; l++) { heads[l] = tails[l] = nullptr; counts[l] = 0; }
    }
    ~LinkedListArrayEngine() {
        for (int l = 0; l < NUM_LANES; l++) { ListNode* c = heads[l]; while (c) { ListNode* nxt = c->next; delete c; c = nxt; } }
    }

    const char* name() const { return "LinkedListArray"; }
    void resetMetrics() { comparisons = 0; }
    long long getComparisons() const { return comparisons; }
    int size() const { return counts[0] + counts[1] + counts[2] + counts[3] + counts[4]; }
    double memoryMB() const { return (double)(sizeof(LinkedListArrayEngine) + (long long)size() * sizeof(ListNode)) / (1024.0 * 1024.0); }

    void spawn(int id, int lane, int distance, int type) {
        if (lane < 0 || lane >= NUM_LANES) return;
        ListNode* node = new ListNode({id, lane, distance, type, (char)('A' + (rand() % 26)), 9 + (rand() % 6)});
        counts[lane]++;
        if (!heads[lane]) { comparisons++; heads[lane] = tails[lane] = node; return; }
        if (distance >= tails[lane]->data.distance) { comparisons++; tails[lane]->next = node; tails[lane] = node; return; }
        if (distance < heads[lane]->data.distance) { comparisons++; node->next = heads[lane]; heads[lane] = node; return; }
        ListNode* c = heads[lane];
        while (c->next && c->next->data.distance <= distance) { comparisons++; c = c->next; }
        node->next = c->next; c->next = node;
    }

    bool findNextObject(int lane, int currentDist, TrackObject& outObj) {
        if (lane < 0 || lane >= NUM_LANES) return false;
        for (ListNode* c = heads[lane]; c; c = c->next) { comparisons++; if (c->data.distance >= currentDist) { outObj = c->data; return true; } }
        return false;
    }

    bool collide(int lane, int carDist, int hitWindow, TrackObject& hitObj) {
        if (lane < 0 || lane >= NUM_LANES) return false;
        int minD = carDist - hitWindow, maxD = carDist + hitWindow;
        for (ListNode* c = heads[lane]; c; c = c->next) {
            comparisons++; if (c->data.distance > maxD) break;
            if (c->data.distance >= minD) { hitObj = c->data; return true; }
        }
        return false;
    }

    bool removeObject(int id, int lane, int distance) {
        if (lane < 0 || lane >= NUM_LANES || !heads[lane]) return false;
        if (heads[lane]->data.id == id && heads[lane]->data.distance == distance) {
            comparisons++; ListNode* t = heads[lane]; heads[lane] = heads[lane]->next; if (!heads[lane]) tails[lane] = nullptr; delete t; counts[lane]--; return true;
        }
        ListNode* prev = heads[lane], *c = prev->next;
        while (c) {
            comparisons++;
            if (c->data.id == id && c->data.distance == distance) { prev->next = c->next; if (c == tails[lane]) tails[lane] = prev; delete c; counts[lane]--; return true; }
            prev = c; c = c->next;
        }
        return false;
    }

    int moveCar(int lane, int& carDist, int step, int hitWindow, bool& crashed, TrackObject& hitObj) {
        carDist += step; crashed = collide(lane, carDist, hitWindow, hitObj);
        int removed = 0;
        for (int l = 0; l < NUM_LANES; l++) while (heads[l] && heads[l]->data.distance < carDist - hitWindow) {
            comparisons++; ListNode* t = heads[l]; heads[l] = heads[l]->next; if (!heads[l]) tails[l] = nullptr; delete t; counts[l]--; removed++;
        }
        return removed;
    }

    void getVisibleObjects(int carDist, TrackObject* outList, int& outCount, int maxOut) {
        outCount = 0; int minD = carDist - METERS_PER_ROW, maxD = carDist + ROAD_ROWS * METERS_PER_ROW;
        for (int l = 0; l < NUM_LANES; l++) for (ListNode* c = heads[l]; c && outCount < maxOut; c = c->next) {
            if (c->data.distance > maxD) break;
            if (c->data.distance >= minD) outList[outCount++] = c->data;
        }
    }
};

void seedFairWaves(LinkedListArrayEngine& eng, int targetObjects, int startDist = 35) {
    int spawned = 0, waveDist = startDist;
    while (spawned < targetObjects) {
        int obstaclesInWave = 2 + (rand() % 2); bool usedLane[NUM_LANES] = {false};
        for (int k = 0; k < obstaclesInWave && spawned < targetObjects; k++) {
            int lane = rand() % NUM_LANES;
            while (usedLane[lane]) lane = (lane + 1) % NUM_LANES;
            usedLane[lane] = true;
            eng.spawn(++spawned, lane, waveDist, 1 + (rand() % 3));
        }
        waveDist += 20;
    }
}

void drawGameFrame(HANDLE hConsole, int playerLane, int carDist, int score, LinkedListArrayEngine& eng, long long lastComps, const char* status) {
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
    srand(20261216); LinkedListArrayEngine eng; seedFairWaves(eng, initialObjects, 35);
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
    ofstream csv("benchmark_linked_list.csv");
    csv << "Structure,N,OpsCount,Spawn_ms,MixedOps_ms,RAM_MB,Comparisons\n";
    cout << "\n" << left << setw(10) << "N" << setw(10) << "Ops" << setw(14) << "Spawn(ms)" << setw(14) << "Mixed(ms)" << setw(12) << "RAM(MB)" << setw(18) << "Comparisons\n";
    cout << string(78, '-') << "\n";
    int sizes[] = {10000, 25000, 50000, 100000};
    for (int n : sizes) {
        srand(20261216); LinkedListArrayEngine eng;
        auto t0 = high_resolution_clock::now(); seedFairWaves(eng, n, 35); auto t1 = high_resolution_clock::now();
        eng.resetMetrics(); TrackObject obj, hit; bool crashed = false; int d = 5000;
        auto q0 = high_resolution_clock::now();
        for (int i = 0; i < 3000; i++) eng.findNextObject(i % NUM_LANES, d + i * 20, obj);
        for (int i = 0; i < 3000; i++) eng.collide(i % NUM_LANES, d + i * 20, 2, hit);
        for (int i = 1; i <= 3000 && i <= n; i++) eng.removeObject(i, (i - 1) % NUM_LANES, 35 + ((i - 1) / 3) * 20);
        for (int i = 0; i < 3000 && eng.size() > 0; i++) { eng.moveCar(i % NUM_LANES, d, 5, 2, crashed, hit); if (crashed) { d += 20; crashed = false; } }
        auto q1 = high_resolution_clock::now();
        double spawnMs = duration<double, milli>(t1 - t0).count(), opsMs = duration<double, milli>(q1 - q0).count(), ram = eng.memoryMB();
        cout << left << setw(10) << n << setw(10) << 12000 << setw(14) << fixed << setprecision(2) << spawnMs << setw(14) << opsMs << setw(12) << ram << setw(18) << eng.getComparisons() << "\n";
        csv << "LinkedListArray," << n << ",12000," << spawnMs << "," << opsMs << "," << ram << "," << eng.getComparisons() << "\n";
    }
    csv.close(); cout << "Saved benchmark_linked_list.csv\n";
}

int main() {
    srand((unsigned int)time(0));
    while (true) {
        system("cls");
        cout << "=== TurboLane (5-Lane High-Speed): Array of Linked Lists ===\n";
        cout << "1. Play Live Game (1,000 Track Objects)\n2. Play Live Game (100,000 Track Objects)\n3. Run 12,000-Op Benchmark & CSV (10k, 25k, 50k, 100k)\n4. Exit\nChoice: ";
        int c; cin >> c;
        if (c == 1) playLiveGame(1000); else if (c == 2) playLiveGame(100000); else if (c == 3) { runBenchmark(); system("pause"); } else break;
    }
    return 0;
}

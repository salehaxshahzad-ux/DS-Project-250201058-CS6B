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

class UnsortedArrayEngine {
private:
    TrackObject* arr;
    int count, capacity;
    long long comparisons;

    void resize(int newCap) {
        TrackObject* nextArr = new TrackObject[newCap];
        for (int i = 0; i < count; i++) { nextArr[i] = arr[i]; comparisons++; }
        delete[] arr; arr = nextArr; capacity = newCap;
    }

public:
    UnsortedArrayEngine(int initCap = 128) : count(0), capacity(initCap), comparisons(0) {
        arr = new TrackObject[capacity];
    }
    ~UnsortedArrayEngine() { delete[] arr; }

    const char* name() const { return "UnsortedArray"; }
    void resetMetrics() { comparisons = 0; }
    long long getComparisons() const { return comparisons; }
    int size() const { return count; }
    double memoryMB() const {
        return (double)(sizeof(UnsortedArrayEngine) + (long long)capacity * sizeof(TrackObject)) / (1024.0 * 1024.0);
    }

    void spawn(int id, int lane, int distance, int type) {
        if (lane < 0 || lane >= NUM_LANES) return;
        if (count == capacity) resize(capacity * 2);
        arr[count++] = {id, lane, distance, type, (char)('A' + (rand() % 26)), 9 + (rand() % 6)};
    }

    bool findNextObject(int lane, int currentDist, TrackObject& outObj) {
        bool found = false; int bestDist = 2147483647;
        for (int i = 0; i < count; i++) {
            comparisons++;
            if (arr[i].lane == lane && arr[i].distance >= currentDist) {
                comparisons++;
                if (arr[i].distance < bestDist) { bestDist = arr[i].distance; outObj = arr[i]; found = true; }
            }
        }
        return found;
    }

    bool collide(int lane, int carDist, int hitWindow, TrackObject& hitObj) {
        for (int i = 0; i < count; i++) {
            comparisons++;
            if (arr[i].lane == lane) {
                int diff = arr[i].distance - carDist; if (diff < 0) diff = -diff;
                if (diff <= hitWindow) { hitObj = arr[i]; return true; }
            }
        }
        return false;
    }

    bool removeObject(int id, int lane, int distance) {
        for (int i = 0; i < count; i++) {
            comparisons++;
            if (arr[i].id == id && arr[i].lane == lane && arr[i].distance == distance) {
                arr[i] = arr[count - 1]; count--; return true;
            }
        }
        return false;
    }

    int moveCar(int lane, int& carDist, int step, int hitWindow, bool& crashed, TrackObject& hitObj) {
        carDist += step; crashed = collide(lane, carDist, hitWindow, hitObj);
        int removed = 0, i = 0;
        while (i < count) {
            comparisons++;
            if (arr[i].distance < carDist - hitWindow) { arr[i] = arr[count - 1]; count--; removed++; }
            else i++;
        }
        return removed;
    }

    void getVisibleObjects(int carDist, TrackObject* outList, int& outCount, int maxOut) {
        outCount = 0; int minD = carDist - METERS_PER_ROW, maxD = carDist + ROAD_ROWS * METERS_PER_ROW;
        for (int i = 0; i < count && outCount < maxOut; i++) {
            if (arr[i].distance >= minD && arr[i].distance <= maxD) outList[outCount++] = arr[i];
        }
    }
};

void seedFairWaves(UnsortedArrayEngine& eng, int targetObjects, int startDist = 35) {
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

void drawGameFrame(HANDLE hConsole, int playerLane, int carDist, int score, UnsortedArrayEngine& eng, long long lastComps, const char* status) {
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
    srand(20261216); UnsortedArrayEngine eng(initialObjects); seedFairWaves(eng, initialObjects, 35);
    int playerLane = NUM_LANES / 2, carDist = -20, score = 0; bool gameOver = false; TrackObject hitObj;
    drawGameFrame(hConsole, playerLane, carDist, score, eng, 0, " START"); Sleep(1000);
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
    ofstream csv("benchmark_array.csv");
    csv << "Structure,N,OpsCount,Spawn_ms,MixedOps_ms,RAM_MB,Comparisons\n";
    cout << "\n" << left << setw(10) << "N" << setw(10) << "Ops" << setw(14) << "Spawn(ms)" << setw(14) << "Mixed(ms)" << setw(12) << "RAM(MB)" << setw(18) << "Comparisons\n";
    cout << string(78, '-') << "\n";
    int sizes[] = {10000, 25000, 50000, 100000};
    for (int n : sizes) {
        srand(20261216); UnsortedArrayEngine eng(n);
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
        csv << "UnsortedArray," << n << ",12000," << spawnMs << "," << opsMs << "," << ram << "," << eng.getComparisons() << "\n";
    }
    csv.close(); cout << "Saved benchmark_array.csv\n";
}

int main() {
    srand((unsigned int)time(0));
    while (true) {
        system("cls");
        cout << "=== TurboLane (5-Lane High-Speed): Unsorted Dynamic Array ===\n";
        cout << "1. Play Live Game (1,000 Track Objects)\n2. Play Live Game (100,000 Track Objects)\n3. Run 12,000-Op Benchmark & CSV (10k, 25k, 50k, 100k)\n4. Exit\nChoice: ";
        int c; cin >> c;
        if (c == 1) playLiveGame(1000); else if (c == 2) playLiveGame(100000); else if (c == 3) { runBenchmark(); system("pause"); } else break;
    }
    return 0;
}

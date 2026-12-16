#include <iostream>
#include <conio.h>
#include <windows.h>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <iomanip>

using namespace std;
using namespace std::chrono;

const int NUM_LANES = 5;        // 5 lanes (0..4) for fast multi-lane dodging
const int ROAD_ROWS = 15;       // 15 visible rows on screen
const int METERS_PER_ROW = 5;   // Each row = 5 meters (75m lookahead)

struct TrackObject {
    int id;
    int lane;      // 0..4
    int distance;  // meters along the highway
    int type;      // 1 = Car, 2 = Truck, 3 = Hazard
    char symbol;   // 'A'..'Z'
    int color;     // Windows console color
};

class UnsortedArrayEngine {
private:
    TrackObject* arr;
    int count;
    int capacity;
    long long comparisons;

    void resize(int newCap) {
        TrackObject* nextArr = new TrackObject[newCap];
        for (int i = 0; i < count; i++) {
            nextArr[i] = arr[i];
            comparisons++;
        }
        delete[] arr;
        arr = nextArr;
        capacity = newCap;
    }

public:
    UnsortedArrayEngine(int initCap = 128) {
        capacity = initCap;
        count = 0;
        comparisons = 0;
        arr = new TrackObject[capacity];
    }

    ~UnsortedArrayEngine() {
        delete[] arr;
    }

    void resetMetrics() { comparisons = 0; }
    long long getComparisons() const { return comparisons; }
    int size() const { return count; }

    double memoryMB() const {
        long long bytes = sizeof(UnsortedArrayEngine) + (long long)capacity * sizeof(TrackObject);
        return (double)bytes / (1024.0 * 1024.0);
    }

    // 1. Spawn object at end of unsorted dynamic array
    void spawn(int id, int lane, int distance, int type) {
        if (lane < 0 || lane >= NUM_LANES) return;
        if (count == capacity) {
            resize(capacity * 2);
        }
        char sym = 'A' + (rand() % 26);
        int col = 9 + (rand() % 6);
        arr[count++] = {id, lane, distance, type, sym, col};
    }

    // 2. Find nearest object ahead (distance >= currentDist) in same lane
    bool findNextObject(int lane, int currentDist, TrackObject& outObj) {
        bool found = false;
        int bestDist = 2147483647;
        for (int i = 0; i < count; i++) {
            comparisons++;
            if (arr[i].lane == lane && arr[i].distance >= currentDist) {
                comparisons++;
                if (arr[i].distance < bestDist) {
                    bestDist = arr[i].distance;
                    outObj = arr[i];
                    found = true;
                }
            }
        }
        return found;
    }

    // 3. Check collision within +/- hitWindow meters in player's lane
    bool collide(int lane, int carDist, int hitWindow, TrackObject& hitObj) {
        for (int i = 0; i < count; i++) {
            comparisons++;
            if (arr[i].lane == lane) {
                int diff = arr[i].distance - carDist;
                if (diff < 0) diff = -diff;
                if (diff <= hitWindow) {
                    hitObj = arr[i];
                    return true;
                }
            }
        }
        return false;
    }

    // 4. Remove object by index (O(1) swap with last element)
    bool removeAt(int idx) {
        if (idx < 0 || idx >= count) return false;
        arr[idx] = arr[count - 1];
        count--;
        return true;
    }

    // 5. Move car forward, check collision, and remove objects passed behind carDist - hitWindow
    int moveCar(int lane, int& carDist, int step, int hitWindow, bool& crashed, TrackObject& hitObj) {
        carDist += step;
        crashed = collide(lane, carDist, hitWindow, hitObj);

        int removed = 0;
        int i = 0;
        while (i < count) {
            comparisons++;
            if (arr[i].distance < carDist - hitWindow) {
                arr[i] = arr[count - 1];
                count--;
                removed++;
            } else {
                i++;
            }
        }
        return removed;
    }

    // Fetch only objects within the visible 15-row camera window
    void getVisibleObjects(int carDist, TrackObject* outList, int& outCount, int maxOut) {
        outCount = 0;
        int minDist = carDist - METERS_PER_ROW;
        int maxDist = carDist + ROAD_ROWS * METERS_PER_ROW;
        for (int i = 0; i < count && outCount < maxOut; i++) {
            if (arr[i].distance >= minDist && arr[i].distance <= maxDist) {
                outList[outCount++] = arr[i];
            }
        }
    }
};

// Generates N structured track objects in waves every 20m (4 rows apart)
// Always leaves at least 2 open lanes per wave so fast dodging is fair and continuous
void seedFairWaves(UnsortedArrayEngine& eng, int targetObjects, int startDist = 35) {
    int spawned = 0;
    int waveDist = startDist;

    while (spawned < targetObjects) {
        // Pick 2 or 3 distinct lanes to block in this wave (leaving 2 or 3 lanes open)
        int obstaclesInWave = 2 + (rand() % 2);
        bool usedLane[NUM_LANES] = {false};

        for (int k = 0; k < obstaclesInWave && spawned < targetObjects; k++) {
            int lane = rand() % NUM_LANES;
            while (usedLane[lane]) {
                lane = (lane + 1) % NUM_LANES;
            }
            usedLane[lane] = true;

            int type = 1 + (rand() % 3);
            eng.spawn(++spawned, lane, waveDist, type);
        }
        waveDist += 20; // Next wave arrives 4 rows (20m) later
    }
}

void drawGameFrame(HANDLE hConsole, int playerLane, int carDist, int score,
                   UnsortedArrayEngine& eng, long long lastComps) {
    COORD pos = {0, 0};
    SetConsoleCursorPosition(hConsole, pos);

    TrackObject vis[128];
    int visCount = 0;
    eng.getVisibleObjects(carDist, vis, visCount, 128);

    const int playerRow = 12;

    for (int r = 0; r < ROAD_ROWS; r++) {
        int rowOffset = (playerRow - r) * METERS_PER_ROW;
        int rowDistMin = carDist + rowOffset - (METERS_PER_ROW / 2);
        int rowDistMax = carDist + rowOffset + (METERS_PER_ROW / 2);

        SetConsoleTextAttribute(hConsole, 8);
        cout << " | ";
        for (int l = 0; l < NUM_LANES; l++) {
            bool printed = false;
            if (r == playerRow && l == playerLane) {
                SetConsoleTextAttribute(hConsole, 15);
                cout << "[CAR]";
                printed = true;
            } else {
                for (int k = 0; k < visCount; k++) {
                    if (vis[k].lane == l && vis[k].distance >= rowDistMin && vis[k].distance <= rowDistMax) {
                        SetConsoleTextAttribute(hConsole, vis[k].color);
                        cout << " <" << vis[k].symbol << "> ";
                        printed = true;
                        break;
                    }
                }
            }
            if (!printed) {
                cout << "     ";
            }
            SetConsoleTextAttribute(hConsole, 8);
            cout << " | ";
        }
        cout << "\n";
    }

    SetConsoleTextAttribute(hConsole, 14);
    cout << "\n===================================================\n";
    cout << " SCORE: " << setw(5) << left << score
         << " | DIST: " << setw(6) << carDist << "m"
         << " | OBJECTS: " << eng.size() << "   \n";
    cout << " [Unsorted Array] Frame Comparisons: " << setw(10) << lastComps << "\n";
    cout << " Controls: <- / -> or A/D to dodge | Q to quit     \n";
    cout << "===================================================\n";
    SetConsoleTextAttribute(hConsole, 15);
}

void playLiveGame(int initialObjects) {
    system("cls");
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    UnsortedArrayEngine eng(initialObjects);
    seedFairWaves(eng, initialObjects, 35);

    int playerLane = NUM_LANES / 2; // Start in center lane (lane 2)
    int carDist = 0;
    int score = 0;
    bool gameOver = false;
    TrackObject hitObj;

    while (!gameOver && eng.size() > 0) {
        if (_kbhit()) {
            int ch = _getch();
            if (ch == 'q' || ch == 'Q') break;
            if (ch == 'a' || ch == 'A') {
                if (playerLane > 0) playerLane--;
            } else if (ch == 'd' || ch == 'D') {
                if (playerLane < NUM_LANES - 1) playerLane++;
            } else if (ch == 0 || ch == 224) {
                ch = _getch();
                if (ch == 75 && playerLane > 0) playerLane--;
                if (ch == 77 && playerLane < NUM_LANES - 1) playerLane++;
            }
        }

        eng.resetMetrics();
        bool crashed = false;
        // Advance 5m per frame (1 row per tick) with 2m collision tolerance
        int passed = eng.moveCar(playerLane, carDist, 5, 2, crashed, hitObj);
        score += passed;

        drawGameFrame(hConsole, playerLane, carDist, score, eng, eng.getComparisons());

        if (crashed) {
            gameOver = true;
        }
        Sleep(65); // Fast arcade pace (~15 FPS)
    }

    SetConsoleTextAttribute(hConsole, 12);
    cout << "\n*** CRASH / RUN COMPLETE! Final Score: " << score << " at " << carDist << "m ***\n";
    SetConsoleTextAttribute(hConsole, 15);
    system("pause");
}

void runBenchmark() {
    cout << "\n" << left << setw(10) << "N"
         << setw(14) << "Spawn(ms)"
         << setw(14) << "Ops(ms)"
         << setw(12) << "RAM(MB)"
         << setw(18) << "Comparisons\n";
    cout << string(68, '-') << "\n";

    int sizes[] = {10000, 25000, 50000, 100000};
    for (int n : sizes) {
        UnsortedArrayEngine eng;
        auto t0 = high_resolution_clock::now();
        seedFairWaves(eng, n, 35);
        auto t1 = high_resolution_clock::now();

        eng.resetMetrics();
        TrackObject obj, hit;
        bool crashed = false;
        int d = 5000;

        auto q0 = high_resolution_clock::now();
        for (int i = 0; i < 500; i++) {
            eng.findNextObject(i % NUM_LANES, d + i * 20, obj);
            eng.collide(i % NUM_LANES, d + i * 20, 2, hit);
        }
        int dummyDist = 6000;
        eng.moveCar(2, dummyDist, 5, 2, crashed, hit);
        auto q1 = high_resolution_clock::now();

        cout << left << setw(10) << n
             << setw(14) << fixed << setprecision(2) << duration<double, milli>(t1 - t0).count()
             << setw(14) << fixed << setprecision(2) << duration<double, milli>(q1 - q0).count()
             << setw(12) << fixed << setprecision(2) << eng.memoryMB()
             << setw(18) << eng.getComparisons() << "\n";
    }
}

int main() {
    srand((unsigned int)time(0));
    while (true) {
        system("cls");
        cout << "=== TurboLane (5-Lane High-Speed): Unsorted Dynamic Array ===\n";
        cout << "1. Play Live Game (1,000 Track Objects)\n";
        cout << "2. Play Live Game (100,000 Track Objects)\n";
        cout << "3. Run Benchmark (10k, 25k, 50k, 100k)\n";
        cout << "4. Exit\n";
        cout << "Choice: ";
        int c;
        cin >> c;
        if (c == 1) playLiveGame(1000);
        else if (c == 2) playLiveGame(100000);
        else if (c == 3) { runBenchmark(); system("pause"); }
        else break;
    }
    return 0;
}

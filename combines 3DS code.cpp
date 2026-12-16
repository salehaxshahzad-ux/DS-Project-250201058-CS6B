#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <conio.h>
#include <windows.h>
#include <chrono>
#include <cstdlib>
#include <iomanip>

using namespace std;
using namespace std::chrono;

const int NUM_LANES = 5;
const int ROAD_ROWS = 15;
const int METERS_PER_ROW = 5;

struct TrackObject {
    int id;
    int lane;      // 0..4
    int distance;  // meters along track
    int type;      // 1 = Slow Car, 2 = Truck, 3 = Hazard
    char symbol;   // 'A'..'Z'
    int color;     // Windows console color
};

// ============================================================================
// Common Interface for All Three Data Structures
// ============================================================================
class TrackEngine {
public:
    virtual ~TrackEngine() {}
    virtual const char* name() const = 0;
    virtual void clear() = 0;
    virtual int size() const = 0;
    virtual double memoryMB() const = 0;
    virtual long long getWorkCount() const = 0;
    virtual void resetWorkCount() = 0;

    virtual void spawn(int id, int lane, int distance, int type) = 0;
    virtual bool findNextObject(int lane, int currentDist, TrackObject& outObj) = 0;
    virtual bool collide(int lane, int carDist, int hitWindow, TrackObject& hitObj) = 0;
    virtual bool removeByIdAndDist(int id, int lane, int distance) = 0;
    virtual int moveCar(int lane, int& carDist, int step, int hitWindow, bool& crashed, TrackObject& hitObj) = 0;
    virtual int countInRange(int minDist, int maxDist) = 0;
    virtual void getVisibleObjects(int carDist, TrackObject* outList, int& outCount, int maxOut) = 0;
};

// ============================================================================
// 1. Unsorted Dynamic Array Engine
// ============================================================================
class UnsortedArrayEngine : public TrackEngine {
private:
    TrackObject* arr;
    int count;
    int capacity;
    long long comparisons;

    void resize(int newCap) {
        TrackObject* next = new TrackObject[newCap];
        for (int i = 0; i < count; i++) {
            next[i] = arr[i];
            comparisons++;
        }
        delete[] arr;
        arr = next;
        capacity = newCap;
    }

public:
    UnsortedArrayEngine(int initCap = 1024) : count(0), capacity(initCap), comparisons(0) {
        arr = new TrackObject[capacity];
    }

    ~UnsortedArrayEngine() { delete[] arr; }

    const char* name() const override { return "UnsortedArray"; }

    void clear() override {
        count = 0;
        comparisons = 0;
    }

    int size() const override { return count; }
    long long getWorkCount() const override { return comparisons; }
    void resetWorkCount() override { comparisons = 0; }

    double memoryMB() const override {
        long long bytes = sizeof(UnsortedArrayEngine) + (long long)capacity * sizeof(TrackObject);
        return (double)bytes / (1024.0 * 1024.0);
    }

    void spawn(int id, int lane, int distance, int type) override {
        if (lane < 0 || lane >= NUM_LANES) return;
        if (count == capacity) resize(capacity * 2);
        char sym = 'A' + (id % 26);
        int col = 9 + (id % 6);
        arr[count++] = {id, lane, distance, type, sym, col};
    }

    bool findNextObject(int lane, int currentDist, TrackObject& outObj) override {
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

    bool collide(int lane, int carDist, int hitWindow, TrackObject& hitObj) override {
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

    bool removeByIdAndDist(int id, int lane, int distance) override {
        for (int i = 0; i < count; i++) {
            comparisons++;
            if (arr[i].id == id && arr[i].lane == lane && arr[i].distance == distance) {
                arr[i] = arr[count - 1];
                count--;
                return true;
            }
        }
        return false;
    }

    int moveCar(int lane, int& carDist, int step, int hitWindow, bool& crashed, TrackObject& hitObj) override {
        carDist += step;
        crashed = collide(lane, carDist, hitWindow, hitObj);
        int cutoff = carDist - hitWindow;
        int removed = 0;
        int i = 0;
        while (i < count) {
            comparisons++;
            if (arr[i].distance < cutoff) {
                arr[i] = arr[count - 1];
                count--;
                removed++;
            } else {
                i++;
            }
        }
        return removed;
    }

    int countInRange(int minDist, int maxDist) override {
        int total = 0;
        for (int i = 0; i < count; i++) {
            comparisons++;
            if (arr[i].distance >= minDist && arr[i].distance <= maxDist) {
                total++;
            }
        }
        return total;
    }

    void getVisibleObjects(int carDist, TrackObject* outList, int& outCount, int maxOut) override {
        outCount = 0;
        int minD = carDist - METERS_PER_ROW;
        int maxD = carDist + ROAD_ROWS * METERS_PER_ROW;
        for (int i = 0; i < count && outCount < maxOut; i++) {
            if (arr[i].distance >= minD && arr[i].distance <= maxD) {
                outList[outCount++] = arr[i];
            }
        }
    }
};

// ============================================================================
// 2. Binary Search Tree Engine
// ============================================================================
struct BSTNode {
    TrackObject data;
    BSTNode* left;
    BSTNode* right;
    BSTNode(TrackObject d) : data(d), left(nullptr), right(nullptr) {}
};

class BSTEngine : public TrackEngine {
private:
    BSTNode* root;
    int nodeCount;
    long long comparisons;

    int cmpKey(const TrackObject& a, const TrackObject& b) {
        comparisons++;
        if (a.distance != b.distance) return (a.distance < b.distance) ? -1 : 1;
        comparisons++;
        if (a.lane != b.lane) return (a.lane < b.lane) ? -1 : 1;
        comparisons++;
        if (a.id != b.id) return (a.id < b.id) ? -1 : 1;
        return 0;
    }

    void findNextRec(BSTNode* node, int lane, int dist, bool& found, TrackObject& best) {
        if (!node) return;
        comparisons++;
        if (node->data.distance < dist) {
            findNextRec(node->right, lane, dist, found, best);
        } else {
            findNextRec(node->left, lane, dist, found, best);
            comparisons++;
            if (node->data.lane == lane && node->data.distance >= dist) {
                comparisons++;
                if (!found || node->data.distance < best.distance) {
                    best = node->data;
                    found = true;
                }
            }
            if (!found) {
                findNextRec(node->right, lane, dist, found, best);
            }
        }
    }

    void collideRec(BSTNode* node, int lane, int minD, int maxD, bool& hit, TrackObject& hitObj) {
        if (!node || hit) return;
        comparisons++;
        if (node->data.distance >= minD) {
            collideRec(node->left, lane, minD, maxD, hit, hitObj);
        }
        if (hit) return;

        comparisons++;
        if (node->data.lane == lane && node->data.distance >= minD && node->data.distance <= maxD) {
            hit = true;
            hitObj = node->data;
            return;
        }

        comparisons++;
        if (node->data.distance <= maxD) {
            collideRec(node->right, lane, minD, maxD, hit, hitObj);
        }
    }

    BSTNode* minNode(BSTNode* node) {
        while (node && node->left) {
            comparisons++;
            node = node->left;
        }
        return node;
    }

    BSTNode* deleteRec(BSTNode* node, const TrackObject& target, bool& deleted) {
        if (!node) return nullptr;
        int c = cmpKey(target, node->data);
        if (c < 0) {
            node->left = deleteRec(node->left, target, deleted);
        } else if (c > 0) {
            node->right = deleteRec(node->right, target, deleted);
        } else {
            deleted = true;
            nodeCount--;
            if (!node->left) {
                BSTNode* r = node->right;
                delete node;
                return r;
            }
            if (!node->right) {
                BSTNode* l = node->left;
                delete node;
                return l;
            }
            BSTNode* succ = minNode(node->right);
            node->data = succ->data;
            bool dummy = false;
            node->right = deleteRec(node->right, succ->data, dummy);
            nodeCount++;
        }
        return node;
    }

    int rangeCountRec(BSTNode* node, int minD, int maxD) {
        if (!node) return 0;
        comparisons++;
        if (node->data.distance < minD) return rangeCountRec(node->right, minD, maxD);
        if (node->data.distance > maxD) return rangeCountRec(node->left, minD, maxD);
        return 1 + rangeCountRec(node->left, minD, maxD) + rangeCountRec(node->right, minD, maxD);
    }

    void collectPassed(BSTNode* node, int cutoff, TrackObject* out, int& idx, int maxIdx) {
        if (!node || idx >= maxIdx) return;
        comparisons++;
        if (node->data.distance < cutoff) {
            collectPassed(node->left, cutoff, out, idx, maxIdx);
            if (idx < maxIdx) out[idx++] = node->data;
            collectPassed(node->right, cutoff, out, idx, maxIdx);
        } else {
            collectPassed(node->left, cutoff, out, idx, maxIdx);
        }
    }

    void collectVisible(BSTNode* node, int minD, int maxD, TrackObject* out, int& idx, int maxIdx) {
        if (!node || idx >= maxIdx) return;
        if (node->data.distance >= minD) {
            collectVisible(node->left, minD, maxD, out, idx, maxIdx);
        }
        if (idx < maxIdx && node->data.distance >= minD && node->data.distance <= maxD) {
            out[idx++] = node->data;
        }
        if (idx < maxIdx && node->data.distance <= maxD) {
            collectVisible(node->right, minD, maxD, out, idx, maxIdx);
        }
    }

public:
    BSTEngine() : root(nullptr), nodeCount(0), comparisons(0) {}
    ~BSTEngine() { clear(); }

    const char* name() const override { return "BST"; }

    void clear() override {
        if (!root) {
            nodeCount = 0;
            comparisons = 0;
            return;
        }
        int cap = nodeCount + 16;
        BSTNode** stk = new BSTNode*[cap];
        int top = 0;
        stk[top++] = root;
        while (top > 0) {
            BSTNode* curr = stk[--top];
            if (curr->left) stk[top++] = curr->left;
            if (curr->right) stk[top++] = curr->right;
            delete curr;
        }
        delete[] stk;
        root = nullptr;
        nodeCount = 0;
        comparisons = 0;
    }

    int size() const override { return nodeCount; }
    long long getWorkCount() const override { return comparisons; }
    void resetWorkCount() override { comparisons = 0; }

    double memoryMB() const override {
        long long bytes = sizeof(BSTEngine) + (long long)nodeCount * sizeof(BSTNode);
        return (double)bytes / (1024.0 * 1024.0);
    }

    void spawn(int id, int lane, int distance, int type) override {
        if (lane < 0 || lane >= NUM_LANES) return;
        TrackObject obj{id, lane, distance, type, (char)('A' + (id % 26)), 9 + (id % 6)};
        BSTNode* newNode = new BSTNode(obj);
        nodeCount++;

        if (!root) {
            root = newNode;
            return;
        }
        BSTNode* curr = root;
        BSTNode* parent = nullptr;
        while (curr) {
            parent = curr;
            if (cmpKey(obj, curr->data) < 0) curr = curr->left;
            else curr = curr->right;
        }
        if (cmpKey(obj, parent->data) < 0) parent->left = newNode;
        else parent->right = newNode;
    }

    bool findNextObject(int lane, int currentDist, TrackObject& outObj) override {
        bool found = false;
        findNextRec(root, lane, currentDist, found, outObj);
        return found;
    }

    bool collide(int lane, int carDist, int hitWindow, TrackObject& hitObj) override {
        bool hit = false;
        collideRec(root, lane, carDist - hitWindow, carDist + hitWindow, hit, hitObj);
        return hit;
    }

    bool removeByIdAndDist(int id, int lane, int distance) override {
        TrackObject target{id, lane, distance, 0, 'A', 15};
        bool deleted = false;
        root = deleteRec(root, target, deleted);
        return deleted;
    }

    int moveCar(int lane, int& carDist, int step, int hitWindow, bool& crashed, TrackObject& hitObj) override {
        carDist += step;
        crashed = collide(lane, carDist, hitWindow, hitObj);
        int cap = nodeCount + 1;
        TrackObject* passed = new TrackObject[cap];
        int cnt = 0;
        collectPassed(root, carDist - hitWindow, passed, cnt, cap);
        for (int i = 0; i < cnt; i++) {
            removeByIdAndDist(passed[i].id, passed[i].lane, passed[i].distance);
        }
        delete[] passed;
        return cnt;
    }

    int countInRange(int minDist, int maxDist) override {
        return rangeCountRec(root, minDist, maxDist);
    }

    void getVisibleObjects(int carDist, TrackObject* outList, int& outCount, int maxOut) override {
        outCount = 0;
        collectVisible(root, carDist - METERS_PER_ROW, carDist + ROAD_ROWS * METERS_PER_ROW, outList, outCount, maxOut);
    }
};

// ============================================================================
// 3. Array of Linked Lists Engine (With tail pointers for O(1) append when sorted)
// ============================================================================
struct ListNode {
    TrackObject data;
    ListNode* next;
    ListNode(TrackObject d) : data(d), next(nullptr) {}
};

class LinkedListArrayEngine : public TrackEngine {
private:
    ListNode* heads[NUM_LANES];
    ListNode* tails[NUM_LANES];
    int counts[NUM_LANES];
    long long nodesVisited;

public:
    LinkedListArrayEngine() : nodesVisited(0) {
        for (int l = 0; l < NUM_LANES; l++) {
            heads[l] = nullptr;
            tails[l] = nullptr;
            counts[l] = 0;
        }
    }

    ~LinkedListArrayEngine() { clear(); }

    const char* name() const override { return "LinkedListArray"; }

    void clear() override {
        for (int l = 0; l < NUM_LANES; l++) {
            ListNode* curr = heads[l];
            while (curr) {
                ListNode* nxt = curr->next;
                delete curr;
                curr = nxt;
            }
            heads[l] = nullptr;
            tails[l] = nullptr;
            counts[l] = 0;
        }
        nodesVisited = 0;
    }

    int size() const override {
        return counts[0] + counts[1] + counts[2] + counts[3] + counts[4];
    }

    long long getWorkCount() const override { return nodesVisited; }
    void resetWorkCount() override { nodesVisited = 0; }

    double memoryMB() const override {
        long long bytes = sizeof(LinkedListArrayEngine) + (long long)size() * sizeof(ListNode);
        return (double)bytes / (1024.0 * 1024.0);
    }

    void spawn(int id, int lane, int distance, int type) override {
        if (lane < 0 || lane >= NUM_LANES) return;
        TrackObject obj{id, lane, distance, type, (char)('A' + (id % 26)), 9 + (id % 6)};
        ListNode* newNode = new ListNode(obj);
        counts[lane]++;

        if (!heads[lane]) {
            nodesVisited++;
            heads[lane] = tails[lane] = newNode;
            return;
        }
        // Fast O(1) tail append when distance >= tail distance
        if (distance >= tails[lane]->data.distance) {
            nodesVisited++;
            tails[lane]->next = newNode;
            tails[lane] = newNode;
            return;
        }
        if (distance < heads[lane]->data.distance) {
            nodesVisited++;
            newNode->next = heads[lane];
            heads[lane] = newNode;
            return;
        }
        ListNode* curr = heads[lane];
        while (curr->next && curr->next->data.distance <= distance) {
            nodesVisited++;
            curr = curr->next;
        }
        newNode->next = curr->next;
        curr->next = newNode;
    }

    bool findNextObject(int lane, int currentDist, TrackObject& outObj) override {
        if (lane < 0 || lane >= NUM_LANES) return false;
        ListNode* curr = heads[lane];
        while (curr) {
            nodesVisited++;
            if (curr->data.distance >= currentDist) {
                outObj = curr->data;
                return true;
            }
            curr = curr->next;
        }
        return false;
    }

    bool collide(int lane, int carDist, int hitWindow, TrackObject& hitObj) override {
        if (lane < 0 || lane >= NUM_LANES) return false;
        int minD = carDist - hitWindow;
        int maxD = carDist + hitWindow;
        ListNode* curr = heads[lane];
        while (curr) {
            nodesVisited++;
            if (curr->data.distance > maxD) break;
            if (curr->data.distance >= minD) {
                hitObj = curr->data;
                return true;
            }
            curr = curr->next;
        }
        return false;
    }

    bool removeByIdAndDist(int id, int lane, int distance) override {
        if (lane < 0 || lane >= NUM_LANES || !heads[lane]) return false;
        if (heads[lane]->data.id == id && heads[lane]->data.distance == distance) {
            nodesVisited++;
            ListNode* tmp = heads[lane];
            heads[lane] = heads[lane]->next;
            if (!heads[lane]) tails[lane] = nullptr;
            delete tmp;
            counts[lane]--;
            return true;
        }
        ListNode* prev = heads[lane];
        ListNode* curr = prev->next;
        while (curr) {
            nodesVisited++;
            if (curr->data.id == id && curr->data.distance == distance) {
                prev->next = curr->next;
                if (curr == tails[lane]) tails[lane] = prev;
                delete curr;
                counts[lane]--;
                return true;
            }
            prev = curr;
            curr = curr->next;
        }
        return false;
    }

    int moveCar(int lane, int& carDist, int step, int hitWindow, bool& crashed, TrackObject& hitObj) override {
        carDist += step;
        crashed = collide(lane, carDist, hitWindow, hitObj);
        int cutoff = carDist - hitWindow;
        int removed = 0;
        for (int l = 0; l < NUM_LANES; l++) {
            while (heads[l] && heads[l]->data.distance < cutoff) {
                nodesVisited++;
                ListNode* tmp = heads[l];
                heads[l] = heads[l]->next;
                if (!heads[l]) tails[l] = nullptr;
                delete tmp;
                counts[l]--;
                removed++;
            }
        }
        return removed;
    }

    int countInRange(int minDist, int maxDist) override {
        int total = 0;
        for (int l = 0; l < NUM_LANES; l++) {
            ListNode* curr = heads[l];
            while (curr) {
                nodesVisited++;
                if (curr->data.distance > maxDist) break;
                if (curr->data.distance >= minDist) total++;
                curr = curr->next;
            }
        }
        return total;
    }

    void getVisibleObjects(int carDist, TrackObject* outList, int& outCount, int maxOut) override {
        outCount = 0;
        int minD = carDist - METERS_PER_ROW;
        int maxD = carDist + ROAD_ROWS * METERS_PER_ROW;
        for (int l = 0; l < NUM_LANES; l++) {
            ListNode* curr = heads[l];
            while (curr && outCount < maxOut) {
                if (curr->data.distance > maxD) break;
                if (curr->data.distance >= minD) {
                    outList[outCount++] = curr->data;
                }
                curr = curr->next;
            }
        }
    }
};

// ============================================================================
// Fixed-Seed CSV Dataset Generator & Fast Loader
// ============================================================================
bool fileExists(const string& filename) {
    ifstream f(filename);
    return f.good();
}

bool generateFixedSeedCSV(const string& filename, int totalRecords, unsigned int seed = 20261216) {
    ofstream out(filename);
    if (!out.is_open()) return false;

    out << "id,lane,distance,type\n";
    srand(seed);

    int spawned = 0;
    int waveDist = 35;

    while (spawned < totalRecords) {
        int obstaclesInWave = 2 + (rand() % 2); // 2 or 3 obstacles per wave (at least 2 open lanes)
        bool used[NUM_LANES] = {false};

        for (int k = 0; k < obstaclesInWave && spawned < totalRecords; k++) {
            int lane = rand() % NUM_LANES;
            while (used[lane]) lane = (lane + 1) % NUM_LANES;
            used[lane] = true;

            int type = 1 + (rand() % 3);
            out << (++spawned) << "," << lane << "," << waveDist << "," << type << "\n";
        }
        waveDist += 20;
    }

    out.close();
    return true;
}

// Fast manual CSV parser (avoids slow stringstream per row)
int loadFromCSV(TrackEngine& engine, const string& filename, int maxRecords) {
    ifstream in(filename);
    if (!in.is_open()) return 0;

    string line;
    getline(in, line); // skip header
    int loaded = 0;

    while (loaded < maxRecords && getline(in, line)) {
        int vals[4] = {0, 0, 0, 0};
        int col = 0;
        for (size_t i = 0; i < line.size() && col < 4; i++) {
            char c = line[i];
            if (c == ',') col++;
            else if (c >= '0' && c <= '9') vals[col] = vals[col] * 10 + (c - '0');
        }
        if (col == 3) {
            engine.spawn(vals[0], vals[1], vals[2], vals[3]);
            loaded++;
        }
    }
    in.close();
    return loaded;
}

// ============================================================================
// 12,000+ Mixed Operations Benchmark & CSV Export
// ============================================================================
void runAllBenchmarksAndExport(const string& datasetCsv, const string& outCsv) {
    ofstream csvOut(outCsv);
    csvOut << "Structure,N,Spawn_ms,FindNext_ms,Collide_ms,Remove_ms,MoveCar_ms,RAM_MB,WorkCount\n";

    cout << "\n" << left
         << setw(16) << "Structure"
         << setw(8)  << "N"
         << setw(10) << "Spawn"
         << setw(10) << "FindNext"
         << setw(10) << "Collide"
         << setw(10) << "Remove"
         << setw(10) << "MoveCar"
         << setw(9)  << "RAM(MB)"
         << setw(12) << "WorkCount\n";
    cout << string(95, '-') << "\n";

    int sizes[] = {10000, 25000, 50000, 100000};

    for (int n : sizes) {
        UnsortedArrayEngine arrEng;
        BSTEngine bstEng;
        LinkedListArrayEngine llEng;
        TrackEngine* engines[3] = {&arrEng, &bstEng, &llEng};

        for (int e = 0; e < 3; e++) {
            TrackEngine* eng = engines[e];
            eng->clear();
            eng->resetWorkCount();

            // 1. Timed Spawn
            auto t0 = high_resolution_clock::now();
            loadFromCSV(*eng, datasetCsv, n);
            auto t1 = high_resolution_clock::now();

            TrackObject obj, hit;
            bool crashed = false;
            int carDist = 100;

            // 2. Timed FindNextObject (3,000 queries)
            auto fn0 = high_resolution_clock::now();
            for (int i = 0; i < 3000; i++) {
                eng->findNextObject(i % NUM_LANES, 500 + i * 30, obj);
            }
            auto fn1 = high_resolution_clock::now();

            // 3. Timed Collide (3,000 checks)
            auto col0 = high_resolution_clock::now();
            for (int i = 0; i < 3000; i++) {
                eng->collide(i % NUM_LANES, 500 + i * 30, 2, hit);
            }
            auto col1 = high_resolution_clock::now();

            // 4. Timed Remove (3,000 removals)
            auto rem0 = high_resolution_clock::now();
            for (int i = 1; i <= 3000 && i <= n; i++) {
                int lane = (i - 1) % NUM_LANES;
                int dist = 35 + (((i - 1) / 3) * 20);
                eng->removeByIdAndDist(i, lane, dist);
            }
            auto rem1 = high_resolution_clock::now();

            // 5. Timed MoveCar (3,000 steps -> 12,000+ operations total)
            auto mov0 = high_resolution_clock::now();
            for (int i = 0; i < 3000 && eng->size() > 0; i++) {
                eng->moveCar(i % NUM_LANES, carDist, 5, 2, crashed, hit);
                if (crashed) {
                    carDist += 25;
                    crashed = false;
                }
            }
            auto mov1 = high_resolution_clock::now();

            double spawnMs = duration<double, milli>(t1 - t0).count();
            double fnMs    = duration<double, milli>(fn1 - fn0).count();
            double colMs   = duration<double, milli>(col1 - col0).count();
            double remMs   = duration<double, milli>(rem1 - rem0).count();
            double movMs   = duration<double, milli>(mov1 - mov0).count();
            double ramMB   = eng->memoryMB();
            long long work = eng->getWorkCount();

            cout << left
                 << setw(16) << eng->name()
                 << setw(8)  << n
                 << setw(10) << fixed << setprecision(2) << spawnMs
                 << setw(10) << fixed << setprecision(2) << fnMs
                 << setw(10) << fixed << setprecision(2) << colMs
                 << setw(10) << fixed << setprecision(2) << remMs
                 << setw(10) << fixed << setprecision(2) << movMs
                 << setw(9)  << fixed << setprecision(2) << ramMB
                 << setw(12) << work << "\n";

            csvOut << eng->name() << "," << n << ","
                   << fixed << setprecision(4) << spawnMs << ","
                   << fixed << setprecision(4) << fnMs << ","
                   << fixed << setprecision(4) << colMs << ","
                   << fixed << setprecision(4) << remMs << ","
                   << fixed << setprecision(4) << movMs << ","
                   << fixed << setprecision(4) << ramMB << ","
                   << work << "\n";
        }
        cout << string(95, '-') << "\n";
    }

    csvOut.close();
    cout << "\nSaved benchmark results to: " << outCsv << "\n";
}

// ============================================================================
// Interactive Query Mode (Fast Load + Live Query Comparison)
// ============================================================================
void runQueryMode(const string& datasetCsv) {
    cout << "Loading 50,000 records into all 3 structures...\n";
    UnsortedArrayEngine arrEng;
    BSTEngine bstEng;
    LinkedListArrayEngine llEng;

    loadFromCSV(arrEng, datasetCsv, 50000);
    loadFromCSV(bstEng, datasetCsv, 50000);
    loadFromCSV(llEng, datasetCsv, 50000);

    TrackEngine* engines[3] = {&arrEng, &bstEng, &llEng};

    while (true) {
        system("cls");
        cout << "=== Interactive Query Mode (50,000 Loaded Objects) ===\n";
        cout << "1. Find Next Object in Lane after Distance\n";
        cout << "2. Check Collision at Lane & Distance\n";
        cout << "3. Sonar Range Count (Next 200m)\n";
        cout << "4. Back to Main Menu\n";
        cout << "Choice: ";
        int mode;
        cin >> mode;
        if (mode == 4) break;

        int lane = 0, dist = 0;
        if (mode == 1 || mode == 2) {
            cout << "Enter Lane (0..4): ";
            cin >> lane;
        }
        cout << "Enter Distance (meters): ";
        cin >> dist;

        cout << "\n" << left
             << setw(16) << "Structure"
             << setw(12) << "Result"
             << setw(10) << "ObjID"
             << setw(10) << "ObjDist"
             << setw(12) << "Time(ms)"
             << setw(14) << "WorkCount\n";
        cout << string(74, '-') << "\n";

        for (int i = 0; i < 3; i++) {
            engines[i]->resetWorkCount();
            TrackObject res{};
            bool ok = false;
            int cnt = 0;

            auto t0 = high_resolution_clock::now();
            if (mode == 1) ok = engines[i]->findNextObject(lane, dist, res);
            else if (mode == 2) ok = engines[i]->collide(lane, dist, 2, res);
            else if (mode == 3) cnt = engines[i]->countInRange(dist, dist + 200);
            auto t1 = high_resolution_clock::now();

            double ms = duration<double, milli>(t1 - t0).count();
            cout << left
                 << setw(16) << engines[i]->name()
                 << setw(12) << (mode == 3 ? to_string(cnt) + " objs" : (ok ? "FOUND" : "NONE"))
                 << setw(10) << (mode == 3 ? -1 : (ok ? res.id : -1))
                 << setw(10) << (mode == 3 ? -1 : (ok ? res.distance : -1))
                 << setw(12) << fixed << setprecision(4) << ms
                 << setw(14) << engines[i]->getWorkCount() << "\n";
        }
        system("pause");
    }
}

// ============================================================================
// Live 5-Lane Playable Game (Instant Start + Live Switch with Keys 1, 2, 3)
// ============================================================================
void drawLiveRoad(HANDLE hConsole, TrackEngine* activeEng, int activeIdx,
                  int playerLane, int carDist, int score, long long frameWork,
                  int sonar200, const TrackObject& radarNext, bool hasRadar) {
    COORD pos = {0, 0};
    SetConsoleCursorPosition(hConsole, pos);

    TrackObject vis[128];
    int visCount = 0;
    activeEng->getVisibleObjects(carDist, vis, visCount, 128);
    const int playerRow = 12;

    for (int r = 0; r < ROAD_ROWS; r++) {
        int rowOffset = (playerRow - r) * METERS_PER_ROW;
        int rowMin = carDist + rowOffset - (METERS_PER_ROW / 2);
        int rowMax = carDist + rowOffset + (METERS_PER_ROW / 2);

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
                    if (vis[k].lane == l && vis[k].distance >= rowMin && vis[k].distance <= rowMax) {
                        SetConsoleTextAttribute(hConsole, vis[k].color);
                        cout << " <" << vis[k].symbol << "> ";
                        printed = true;
                        break;
                    }
                }
            }
            if (!printed) cout << "     ";
            SetConsoleTextAttribute(hConsole, 8);
            cout << " | ";
        }
        cout << "\n";
    }

    SetConsoleTextAttribute(hConsole, 14);
    cout << "\n==================================================================\n";
    cout << " ACTIVE ENGINE [" << (activeIdx + 1) << "/3]: " << setw(16) << left << activeEng->name()
         << " | SCORE: " << setw(6) << score << "\n";
    cout << " DIST: " << setw(6) << carDist << "m | OBJECTS: " << setw(7) << activeEng->size()
         << " | FRAME WORK: " << setw(10) << frameWork << "\n";
    cout << " RADAR (Lane " << playerLane << " Next): "
         << (hasRadar ? (to_string(radarNext.distance - carDist) + "m ahead") : string("CLEAR     "))
         << " | SONAR (Next 200m): " << setw(4) << sonar200 << "\n";
    cout << " KEYS: <-/-> Steer | [1]Array [2]BST [3]LinkedList | [F]Fire | [Q]Quit\n";
    cout << "==================================================================\n";
    SetConsoleTextAttribute(hConsole, 15);
}

void playCombinedGame(const string& datasetCsv) {
    system("cls");
    cout << "Starting TurboLane Live Engine...\n";
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);

    UnsortedArrayEngine arrEng;
    BSTEngine bstEng;
    LinkedListArrayEngine llEng;

    // Load 15,000 objects instantly (<0.15s) across all 3 structures for smooth live switching
    const int LIVE_OBJECTS = 15000;
    loadFromCSV(arrEng, datasetCsv, LIVE_OBJECTS);
    loadFromCSV(bstEng, datasetCsv, LIVE_OBJECTS);
    loadFromCSV(llEng, datasetCsv, LIVE_OBJECTS);

    TrackEngine* engines[3] = {&arrEng, &bstEng, &llEng};
    int activeIdx = 0; // 0 = Array, 1 = BST, 2 = LinkedList
    int playerLane = NUM_LANES / 2;
    int carDist = 0;
    int score = 0;
    bool gameOver = false;
    TrackObject hitObj{};

    system("cls");

    while (!gameOver && engines[activeIdx]->size() > 0) {
        if (_kbhit()) {
            int ch = _getch();
            if (ch == 'q' || ch == 'Q') break;
            // Live engine switching with keys 1, 2, 3
            if (ch == '1') activeIdx = 0;
            else if (ch == '2') activeIdx = 1;
            else if (ch == '3') activeIdx = 2;
            // Fire button: destroys nearest object in current lane across all 3 structures
            else if (ch == 'f' || ch == 'F') {
                TrackObject target{};
                if (engines[activeIdx]->findNextObject(playerLane, carDist, target)) {
                    for (int e = 0; e < 3; e++) {
                        engines[e]->removeByIdAndDist(target.id, target.lane, target.distance);
                    }
                    score += 5;
                }
            } else if (ch == 'a' || ch == 'A') {
                if (playerLane > 0) playerLane--;
            } else if (ch == 'd' || ch == 'D') {
                if (playerLane < NUM_LANES - 1) playerLane++;
            } else if (ch == 0 || ch == 224) {
                ch = _getch();
                if (ch == 75 && playerLane > 0) playerLane--;
                if (ch == 77 && playerLane < NUM_LANES - 1) playerLane++;
            }
        }

        // Advance car and keep all 3 engines synchronized so pressing 1, 2, or 3 works anytime
        int totalPassed = 0;
        bool anyCrash = false;
        long long activeWork = 0;

        for (int e = 0; e < 3; e++) {
            int dCopy = carDist;
            bool cFlag = false;
            TrackObject hObj{};
            engines[e]->resetWorkCount();
            int passed = engines[e]->moveCar(playerLane, dCopy, 5, 2, cFlag, hObj);
            if (e == activeIdx) {
                totalPassed = passed;
                anyCrash = cFlag;
                hitObj = hObj;
                activeWork = engines[e]->getWorkCount();
            }
        }
        carDist += 5;
        score += totalPassed;

        // Live Radar (findNextObject) + Sonar (countInRange) on the active engine
        TrackObject radarObj{};
        bool hasRadar = engines[activeIdx]->findNextObject(playerLane, carDist, radarObj);
        int sonar200 = engines[activeIdx]->countInRange(carDist, carDist + 200);
        activeWork = engines[activeIdx]->getWorkCount();

        drawLiveRoad(hConsole, engines[activeIdx], activeIdx, playerLane, carDist, score,
                     activeWork, sonar200, radarObj, hasRadar);

        if (anyCrash) gameOver = true;
        Sleep(65);
    }

    SetConsoleTextAttribute(hConsole, 12);
    cout << "\n*** GAME OVER! Final Score: " << score << " at " << carDist << "m ***\n";
    SetConsoleTextAttribute(hConsole, 15);
    system("pause");
}

int main() {
    const string datasetCsv = "track_dataset_100k.csv";
    const string resultsCsv = "benchmark_results.csv";

    // Only generate CSV if it does not already exist (eliminates startup delay)
    if (!fileExists(datasetCsv)) {
        cout << "Creating fixed-seed dataset (" << datasetCsv << ")...\n";
        generateFixedSeedCSV(datasetCsv, 100000, 20261216);
    }

    while (true) {
        system("cls");
        cout << "=========================================================\n";
        cout << "   TurboLane: Combined 3-Structure Data Engine (C++)   \n";
        cout << "   Structures: UnsortedArray | BST | LinkedListArray     \n";
        cout << "=========================================================\n";
        cout << "1. Play Live 5-Lane Game (Press 1/2/3 Live to Switch!)\n";
        cout << "2. Run 12,000+ Mixed Ops Benchmark (10k..100k -> CSV)\n";
        cout << "3. Interactive Query Mode (Viva Demo)\n";
        cout << "4. Regenerate Fixed-Seed CSV Dataset (100,000 rows)\n";
        cout << "5. Exit\n";
        cout << "Choice: ";

        int choice;
        cin >> choice;

        if (choice == 1) playCombinedGame(datasetCsv);
        else if (choice == 2) { runAllBenchmarksAndExport(datasetCsv, resultsCsv); system("pause"); }
        else if (choice == 3) runQueryMode(datasetCsv);
        else if (choice == 4) {
            generateFixedSeedCSV(datasetCsv, 100000, 20261216);
            cout << "Regenerated " << datasetCsv << " with fixed seed 20261216.\n";
            system("pause");
        } else {
            break;
        }
    }
    return 0;
}

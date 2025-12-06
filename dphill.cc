// Compile: g++ dPhil.cc -std=c++20 -pthread -o dPhil
// Dining Philosophers with Deadlock Detection
#include <iomanip>
#include <chrono>
#include <iostream>
#include <semaphore>
#include <thread>
#include <vector>
#include <cstdlib>
using namespace std;

// --------------------------------------
// Globals for philosophers setup
// --------------------------------------
int numPhil;
int thinkingMax = 10;
int eatingMax = 100;
binary_semaphore* screenLock;
binary_semaphore** chopstickLocks;
char* stickHolding; // for display

// --------------------------------------
// Globals for Deadlock Detection
// --------------------------------------
int numProc;
int numRes;
int** resourceGraph;
pthread_mutex_t rgMutex = PTHREAD_MUTEX_INITIALIZER;


// Helper methods for philosophers

int left(int philNum) { return (philNum + 1) % numPhil; }
int right(int philNum) { return philNum; }

void displaySticks() {
    screenLock->acquire();
    cout << "[ ";
    for (int i = 0; i < numPhil; i++) cout << stickHolding[i] << " ";
    cout << " ]\n";
    screenLock->release();
}

void think(int philNum) {
    int duration = (rand() % thinkingMax) + 1;
    screenLock->acquire();
    cout << philNum << " is thinking for " << duration << "ms\n";
    screenLock->release();
    this_thread::sleep_for(chrono::milliseconds(rand() % duration));
}

void eat(int philNum) {
    int duration = (rand() % eatingMax) + 1;
    screenLock->acquire();
    cout << philNum << " is EATING for " << duration << "ms\n";
    screenLock->release();
    this_thread::sleep_for(chrono::milliseconds(rand() % duration));
}


// Deadlock Detection: DFS helpers

bool processDFS(int proc, vector<int>& inStack) {
    inStack[proc] = 1;
    for (int r = 0; r < numRes; ++r) {
        if (resourceGraph[proc][r] == +1) { // proc requests resource r
            for (int p2 = 0; p2 < numProc; ++p2) {
                if (resourceGraph[p2][r] == -1) { // resource held by p2
                    if (inStack[p2]) return true; // cycle found
                    if (processDFS(p2, inStack)) return true;
                }
            }
        }
    }
    inStack[proc] = 0;
    return false;
}

int deadlockCheck() {
    pthread_mutex_lock(&rgMutex);
    for (int start = 0; start < numProc; ++start) {
        vector<int> inStack(numProc, 0);
        if (processDFS(start, inStack)) {
            pthread_mutex_unlock(&rgMutex);
            return 1;
        }
    }
    pthread_mutex_unlock(&rgMutex);
    return 0;
}
 
// Resource Graph wrappers for semaphore acquire/release

void rgAcquire(int pid, int rid, binary_semaphore* sem) {
    pthread_mutex_lock(&rgMutex);
    resourceGraph[pid][rid] = +1; // process requests resource
    pthread_mutex_unlock(&rgMutex);

    if (deadlockCheck()) {
        screenLock->acquire();
        cout << " Deadlock detected before P" << pid << " acquires R" << rid << "!\n";
        screenLock->release();
    }

    sem->acquire(); // block until available

    pthread_mutex_lock(&rgMutex);
    resourceGraph[pid][rid] = -1; // resource now held by process
    pthread_mutex_unlock(&rgMutex);
}

void rgRelease(int pid, int rid, binary_semaphore* sem) {
    pthread_mutex_lock(&rgMutex);
    resourceGraph[pid][rid] = 0; // no connection
    pthread_mutex_unlock(&rgMutex);
    sem->release();
}

// --------------------------------------
// Philosopher actions with deadlock tracking
// --------------------------------------
void takeLeftStick(int philNum) {
    rgAcquire(philNum, left(philNum), chopstickLocks[left(philNum)]);
    stickHolding[philNum] = 'L';
    displaySticks();
}

void takeRightStick(int philNum) {
    rgAcquire(philNum, right(philNum), chopstickLocks[right(philNum)]);
    stickHolding[philNum] = 'B';
    displaySticks();
}

void putSticks(int philNum) {
    screenLock->acquire();
    cout << philNum << " returning chopsticks\n";
    screenLock->release();

    stickHolding[philNum] = '-';
    displaySticks();

    rgRelease(philNum, left(philNum), chopstickLocks[left(philNum)]);
    rgRelease(philNum, right(philNum), chopstickLocks[right(philNum)]);
}


// Philosopher thread

void philosopher(int philNum) {
    while (true) {
        think(philNum);
        takeLeftStick(philNum);
        takeRightStick(philNum);
        eat(philNum);
        putSticks(philNum);
    }
}


// Helper to display resource graph

void displayResGraph() {
    cout << "Resource Graph (rows=proc, cols=res):\n";
    for (int i = 0; i < numProc; ++i) {
        for (int j = 0; j < numRes; ++j) {
            cout << setw(3) << resourceGraph[i][j];
        }
        cout << "\n";
    }
}


// Hard-coded deadlock tester 

void deadlockTester() {
    numProc = 7;
    numRes = 6;

    resourceGraph = new int*[numProc];
    for (int i = 0; i < numProc; ++i) {
        resourceGraph[i] = new int[numRes];
        for (int j = 0; j < numRes; ++j) resourceGraph[i][j] = 0;
    }

    // Hard-coded arrows
    resourceGraph[0][0] = -1;  resourceGraph[0][1] = +1;
    resourceGraph[1][2] = +1;
    resourceGraph[2][1] = +1;
    resourceGraph[3][1] = +1;  resourceGraph[3][2] = +1;  resourceGraph[3][3] = -1;
    resourceGraph[4][2] = -1;  resourceGraph[4][4] = +1;
    resourceGraph[5][1] = +1;  resourceGraph[5][5] = -1;
    resourceGraph[6][3] = +1;  resourceGraph[6][4] = -1;

    displayResGraph();

    int deadlock = deadlockCheck();
    if (deadlock == 1) cout << "Deadlock detected\n";
    else cout << "No deadlock detected\n";
}

// --------------------------------------
// MAIN
// --------------------------------------
int main() {
    srand(0);

    screenLock = new binary_semaphore(1);

    
    // Uncomment the next two lines to test the hard-coded graph
    
     //deadlockTester();
     //exit(0);

    // Dining philosophers setup
    numPhil = 5;
    chopstickLocks = new binary_semaphore*[numPhil];
    for (int i = 0; i < numPhil; i++)
        chopstickLocks[i] = new binary_semaphore(1);

    stickHolding = new char[numPhil];
    for (int i = 0; i < numPhil; i++) stickHolding[i] = '-';

    // Initialize the resource graph for live simulation
    numProc = numPhil;
    numRes = numPhil;
    resourceGraph = new int*[numProc];
    for (int i = 0; i < numProc; i++) {
        resourceGraph[i] = new int[numRes];
        for (int j = 0; j < numRes; j++) resourceGraph[i][j] = 0;
    }

    // Start philosopher threads
    thread* ths[numPhil];
    for (int i = 0; i < numPhil; i++) ths[i] = new thread(philosopher, i);

    // Join threads (never ends)
    for (int i = 0; i < numPhil; i++) ths[i]->join();

    return 0;
}


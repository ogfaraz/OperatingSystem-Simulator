# OS Simulator — Student Explanation Guide

This project simulates three core subsystems of an operating system: **CPU Scheduling**, **Memory Management**, and **Disk I/O**. It is implemented in C++17 and also comes with a self-contained browser-based visual interface (`web/index.html`).

---

## Project File Structure

```
OS-Simulator-main/
├── Process.h / Process.cpp   — Process object (PID + 5-state machine)
├── Disk.h    / Disk.cpp      — Single disk with FCFS queue
├── SimOS.h   / SimOS.cpp     — Core OS simulator (all three subsystems)
├── main.cpp                  — Interactive terminal driver
└── web/
    └── index.html            — Complete browser-based visual simulator
```

Each file has a single, clear responsibility. `SimOS` is the "brain" — it owns the CPU, memory, and all disk objects, and delegates to `Process` and `Disk` as needed.

---

## 1. The Process (`Process.h` / `Process.cpp`)

A **process** is just a program in execution. Each one is identified by a PID (Process ID) and carries a **state** from the classic 5-state model:

```cpp
enum class State { New, Ready, Running, Waiting, Terminated };
```

| State | Meaning |
|---|---|
| `New` | Just created, not yet put on the CPU |
| `Ready` | Waiting in the ready queue for the CPU |
| `Running` | Currently executing on the CPU |
| `Waiting` | Blocked — waiting for an I/O device to finish |
| `Terminated` | Finished executing; resources being freed |

The `Process` class is minimal by design — it only stores a PID and a state. The OS (SimOS) is responsible for all transitions between states.

```cpp
class Process {
    int   pid;
    State state;
public:
    int   getPID()   const;
    State getState() const;
    void  setState(State s);
};
```

A default-constructed `Process` has PID = 0. The sentinel value `NO_PROCESS = 0` means "nothing here" — for example, `GetCPU()` returning 0 means the CPU is idle.

---

## 2. The Disk (`Disk.h` / `Disk.cpp`)

Each disk manages one file-read at a time using **First-Come-First-Served (FCFS)** scheduling. Requests that arrive while the disk is busy are queued.

```cpp
struct FileReadRequest {
    int PID;           // which process made the request
    std::string fileName;  // which file to read
};
```

```cpp
class Disk {
    FileReadRequest             currReadReq;    // currently being served
    std::deque<FileReadRequest> diskReadQueue;  // waiting requests (FCFS order)
    std::deque<Process>         processQueue;   // matching process objects
    Process                     currReadProcess;
};
```

**Key methods:**

| Method | What it does |
|---|---|
| `diskReadReq(req, process)` | Enqueues the request. If the disk is idle, starts serving it immediately |
| `currProcessReading()` | Returns the `Process` object currently on the disk |
| `getCurrReq()` | Returns the `FileReadRequest` currently being served |
| `getDiskReadQueue()` | Returns the waiting queue (for display / inspection) |
| `setNextRequest()` | Called when a job completes — advances the queue to the next waiting request |

**Why two parallel deques?**  
`diskReadQueue` stores `FileReadRequest` (PID + filename) and `processQueue` stores the matching `Process` objects. They stay in sync so that when a job completes, `SimOS` can retrieve the full `Process` object to put it back in the ready queue.

---

## 3. The OS Core (`SimOS.h` / `SimOS.cpp`)

`SimOS` is the heart of the project. Its constructor takes three hardware parameters:

```cpp
SimOS::SimOS(int numberOfDisks, unsigned long long amountOfRAM, unsigned int pageSize)
```

- **`numberOfDisks`** — how many independent disk objects to create
- **`amountOfRAM`** — total physical memory in bytes
- **`pageSize`** — size of one memory page; `totalFrames = amountOfRAM / pageSize`

### Key private data members

```cpp
Process             currRunningProcess;   // the one process on the CPU right now
std::deque<Process> readyQueue;           // processes waiting for the CPU (FIFO)
MemoryUsage         memory;               // vector of loaded pages (LRU order)
std::vector<Disk>   diskQueue;            // one Disk object per physical disk
int                 pidCounter{ 1 };      // auto-incrementing PID generator
int                 contextSwitches{ 0 }; // total CPU hand-offs recorded
std::map<int, int>  pidToDisk;            // maps PID → which disk it's waiting on
```

---

## Feature 1 — Round-Robin CPU Scheduling

**Concept:** Every process gets a turn on the CPU. When a timer fires, the current process is moved to the back of the ready queue and the front of the queue runs next. This is fair and prevents any single process from monopolizing the CPU.

### `NewProcess()`

```cpp
void SimOS::NewProcess()
{
    Process p(pidCounter++);
    if (GetCPU() == NO_PROCESS)
    {
        currRunningProcess = p;
        currRunningProcess.setState(Process::State::Running);
    }
    else
    {
        p.setState(Process::State::Ready);
        readyQueue.push_back(p);
    }
}
```

If the CPU is free (PID == 0), the new process goes straight to Running. Otherwise it joins the back of the ready queue as Ready. No process ever gets skipped.

### `TimerInterrupt()`

```cpp
void SimOS::TimerInterrupt()
{
    if (!readyQueue.empty())
    {
        currRunningProcess.setState(Process::State::Ready);
        readyQueue.push_back(currRunningProcess);   // demote to back
        currRunningProcess = readyQueue.front();     // promote front
        currRunningProcess.setState(Process::State::Running);
        readyQueue.pop_front();
        contextSwitches++;
    }
    // If ready queue is empty, the running process keeps running (no context switch).
}
```

### `SimExit()`

```cpp
void SimOS::SimExit()
{
    int pid = currRunningProcess.getPID();
    // Erase every memory frame that belonged to this process
    for (auto it = memory.begin(); it != memory.end();)
        if (it->PID == pid) it = memory.erase(it);
        else                ++it;

    currRunningProcess = Process(); // CPU goes idle
    ScheduleNext();                 // give CPU to next ready process
}
```

### `ScheduleNext()` (private helper)

```cpp
void SimOS::ScheduleNext()
{
    if (!readyQueue.empty())
    {
        currRunningProcess = readyQueue.front();
        currRunningProcess.setState(Process::State::Running);
        readyQueue.pop_front();
        contextSwitches++;
    }
}
```

Called whenever the CPU becomes free (after `SimExit` or `DiskReadRequest`). If something is in the ready queue it gets promoted immediately.

---

## Feature 2 — FCFS Disk I/O

**Concept:** A process that needs to read a file from disk can't use the CPU while waiting — it moves to the Waiting state. The disk serves requests in the order they arrived (First-Come, First-Served). When the disk finishes, the process returns to the ready queue.

### `DiskReadRequest(diskNumber, fileName)`

```cpp
void SimOS::DiskReadRequest(int diskNumber, std::string fileName)
{
    FileReadRequest req{ currRunningProcess.getPID(), fileName };
    diskQueue[diskNumber].diskReadReq(req, currRunningProcess);
    pidToDisk[currRunningProcess.getPID()] = diskNumber;   // remember which disk

    currRunningProcess.setState(Process::State::Waiting);
    currRunningProcess = Process(); // CPU goes idle
    ScheduleNext();
}
```

The running process is handed off to the `Disk` object, which queues it (FCFS). `pidToDisk` records which disk the process is waiting on — used by the Process State Machine to display "blocked on Disk N".

### `DiskJobCompleted(diskNumber)`

```cpp
void SimOS::DiskJobCompleted(int diskNumber)
{
    Process completed = diskQueue[diskNumber].currProcessReading();
    diskQueue[diskNumber].setNextRequest();   // advance disk queue
    pidToDisk.erase(completed.getPID());      // no longer waiting

    completed.setState(Process::State::Ready);
    readyQueue.push_back(completed);          // back to ready queue

    if (GetCPU() == NO_PROCESS)
        ScheduleNext();
}
```

The process that just got its I/O done re-enters the ready queue. If the CPU is currently idle it gets scheduled immediately.

---

## Feature 3 — LRU Memory Paging

**Concept:** Physical RAM is divided into fixed-size **frames**. A process's logical address space is divided into **pages** of the same size. Pages are loaded into frames on demand. When RAM is full and a new page is needed, the **Least Recently Used** page is evicted — the one that hasn't been accessed for the longest time.

The `memory` vector acts as an **ordered list where the front is LRU and the back is MRU**:

```
memory[0]  ← Least Recently Used (evicted first)
memory[n]  ← Most Recently Used
```

### `AccessMemoryAddress(address)`

```cpp
void SimOS::AccessMemoryAddress(unsigned long long address)
{
    unsigned long long pageNumber = address / pageSize;
    int pid = currRunningProcess.getPID();

    // Page hit: move the entry to the back (mark as most recently used)
    for (auto it = memory.begin(); it != memory.end(); ++it)
    {
        if (it->pageNumber == pageNumber && it->PID == pid)
        {
            MemoryItem item = *it;
            memory.erase(it);
            memory.push_back(item);
            return;
        }
    }

    // Page fault: load the page; evict LRU entry if RAM is full
    if (memory.size() == totalFrames)
        memory.erase(memory.begin());   // evict front = LRU

    memory.push_back({ pageNumber, nextFrameNumber++, pid });
}
```

A **page hit** simply moves the entry to the back of the vector — O(n) but correct and easy to understand.  
A **page fault** evicts `memory[0]` (the LRU entry) and appends the new page at the back.

### `MemoryItem` struct

```cpp
struct MemoryItem {
    unsigned long long pageNumber;   // logical page number
    unsigned long long frameNumber;  // physical frame assigned
    int PID;                         // owner process
};
```

---

## Feature 4 — Process State Machine & Deadlock Detection

These are inspection features — they observe what all the other subsystems are doing and report it.

### `GetProcessStates()`

Walks all three locations where a process can live (CPU, ready queue, disk queues) and assembles a `ProcessStateInfo` for each one:

```cpp
struct ProcessStateInfo {
    int PID;
    Process::State state;
    int waitingOnDisk;   // -1 if not waiting on a disk
};
```

```cpp
std::vector<ProcessStateInfo> SimOS::GetProcessStates()
{
    // Check CPU
    if (currRunningProcess.getPID() != NO_PROCESS)
        result.push_back({ ..., State::Running, -1 });

    // Check ready queue
    for (auto& p : readyQueue)
        result.push_back({ ..., State::Ready, -1 });

    // Check every disk (both currently serving and queued)
    for (int d = 0; d < numberOfDisks; d++) {
        // currently serving
        result.push_back({ ..., State::Waiting, d });
        // waiting in that disk's queue
        for (auto& req : diskQueue[d].getDiskReadQueue())
            result.push_back({ ..., State::Waiting, d });
    }
    // Sort by PID for stable output
    std::sort(result.begin(), result.end(), ...);
    return result;
}
```

### `DeadlockDetected()`

A simple necessary condition: if **every** live process is in the `Waiting` state, no one can make progress and the system is deadlocked.

```cpp
bool SimOS::DeadlockDetected()
{
    auto states = GetProcessStates();
    if (states.empty()) return false;
    for (auto& s : states)
        if (s.state != Process::State::Waiting) return false;
    return true;
}
```

> **Important note:** This is a *sufficient condition for deadlock detection* in this simplified model where the only resource processes wait for is disk I/O. Real operating systems use more complex algorithms (e.g., Resource Allocation Graphs) because processes can wait on each other, not just on hardware.

### `GetContextSwitches()`

The `contextSwitches` counter is incremented in two places:
- In `TimerInterrupt()` — when round-robin rotates the CPU.
- In `ScheduleNext()` — when any process (after I/O or exit) is promoted to the CPU.

This gives the total number of times the CPU changed hands.

---

## 5. The Terminal Driver (`main.cpp`)

`main.cpp` provides an interactive menu loop so you can manually drive the simulator step-by-step:

```
1) New Process
2) Timer Interrupt
3) Exit Process
4) Disk Read Request
5) Disk Job Completed
6) Access Memory Address
7) Print State
0) Quit
```

After every operation, `printState()` is called to display:
- Which process is on the CPU
- The contents of the ready queue
- All memory frames (LRU → MRU order)
- Each disk's current job and its waiting queue
- The Process State Machine table
- A deadlock warning (if applicable)
- The total context switch count

### How to compile and run

```powershell
# Windows (MSYS2/MinGW required)
set PATH=C:\msys64\ucrt64\bin;%PATH%
g++ -std=c++17 SimOS.cpp Disk.cpp Process.cpp main.cpp -o sim.exe
.\sim.exe
```

```bash
# Linux / macOS
g++ -std=c++17 SimOS.cpp Disk.cpp Process.cpp main.cpp -o sim
./sim
```

---

## 6. The Web Interface (`web/index.html`)

The web interface is a **single self-contained HTML file** — no server, no build step. Open it directly in any browser. It re-implements the same `SimOS` logic in JavaScript and renders the state visually in real time.

### What it shows

| Panel | Description |
|---|---|
| **Stats bar** | Live counts for Processes created, Page Faults, Disk Requests, RAM used %, Context Switches |
| **CPU** | Shows the running process ID with a pulsing ring animation; shows IDLE when empty |
| **Ready Queue** | Process badges in queue order (front → back) with position numbers |
| **Memory Frames** | Each frame shown as a tile; opacity increases from LRU (dim) to MRU (bright) |
| **Process State Machine** | Every live process with a color-coded state badge (RUNNING / READY / WAITING) and which disk it's blocked on |
| **Deadlock Banner** | Pulsing red alert appears automatically when all processes are in the Waiting state |
| **Disk Cards** | One card per disk showing current I/O job and the waiting queue |
| **Event Log** | Timestamped log of every operation |

### How to run it on the web

**Locally:** Just double-click `web/index.html`. It opens in your default browser.

**Over a network (share with others):**
```bash
# From the project root directory:
python -m http.server 8080
# Then open: http://localhost:8080/web/index.html
```

### JavaScript class structure

The JavaScript `SimOS` class mirrors the C++ implementation exactly:

```
SimOS (class)
├── constructor(numDisks, ram, pageSize)
├── _scheduleNext()          — private: promote front of ready queue to CPU
├── newProcess()             — Round-Robin: create process
├── timerInterrupt()         — Round-Robin: rotate CPU
├── simExit()                — terminate running process
├── diskReadRequest(n, file) — FCFS: send process to disk
├── diskJobCompleted(n)      — FCFS: return process from disk
├── accessMemory(address)    — LRU: load/hit page
└── getState()               — returns full snapshot for rendering
```

`getState()` returns a plain object that the rendering functions consume. This clean separation means the simulator logic never touches the DOM directly — rendering is entirely separate.

---

## Data Flow Summary

```
NewProcess()
    └─► CPU free? → Running immediately
               No → Ready Queue (back)

TimerInterrupt()
    └─► Running → Ready Queue (back)
        Ready Queue (front) → Running
        contextSwitches++

DiskReadRequest()
    └─► Running → Disk queue (Waiting)
        CPU idle → ScheduleNext()

DiskJobCompleted()
    └─► Disk head → Ready Queue (back)
        CPU idle? → ScheduleNext()

AccessMemoryAddress()
    └─► Page in RAM? → Move to MRU position (hit)
        Not in RAM?  → Evict LRU if full, load new page (fault)

GetProcessStates() / DeadlockDetected()
    └─► Read-only scan of CPU + ready queue + all disk queues
```

---

## OS Concepts Covered

| Concept | Where |
|---|---|
| Process states (5-state model) | `Process::State` enum, `GetProcessStates()` |
| Round-Robin scheduling | `NewProcess`, `TimerInterrupt`, `ScheduleNext` |
| Context switching | `contextSwitches` counter, incremented on every CPU hand-off |
| First-Come-First-Served I/O | `Disk` class, `diskReadQueue` deque |
| Demand paging | `AccessMemoryAddress` — pages loaded only when accessed |
| LRU page replacement | `memory` vector ordered LRU→MRU; front evicted on fault |
| Deadlock detection | `DeadlockDetected()` — all-waiting condition |
| Separation of mechanism and policy | `SimOS` owns policy; `Disk` and `Process` are pure mechanism |

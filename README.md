# OS Simulator

A teaching-focused simulation of three fundamental OS subsystems.

## Core Concepts Demonstrated

| Concept | Algorithm | Files |
|---|---|---|
| **CPU Scheduling** | Round-Robin | SimOS.cpp |
| **Memory Management** | LRU Paging | SimOS.cpp |
| **Disk I/O** | FCFS Queuing | SimOS.cpp, Disk.cpp |

---

## Running the Web Interface (Recommended)

Simply open `web/index.html` in any browser — no installation needed.

```
OS-Simulator-main/
└── web/
    └── index.html   ← open this
```

**Keyboard shortcuts:**
- `N` → New Process
- `T` → Timer Interrupt
- `X` → Exit Process
- `M` → Access Memory

---

## Running the Terminal Version

### Requirements
- g++ with C++17 support

### Compile & Run
```bash
g++ -std=c++17 SimOS.cpp Disk.cpp Process.cpp main.cpp -o sim
./sim        # Linux / Mac
sim.exe      # Windows
```

The program prompts you for a number of disks, RAM size, and page size,
then gives you an interactive menu to call each OS operation.

---

## API Reference (SimOS class)

```cpp
SimOS sim(2, 400, 100);          // 2 disks, 400B RAM, 100B pages

// CPU Scheduling (Round-Robin)
sim.NewProcess();                 // create process; runs if CPU free
sim.TimerInterrupt();             // rotate: current → back of queue
sim.SimExit();                    // terminate running process + free memory

// Disk I/O (FCFS)
sim.DiskReadRequest(0, "f.txt"); // send process to disk 0
sim.DiskJobCompleted(0);          // disk 0 done; process rejoins queue

// Memory (LRU Paging)
sim.AccessMemoryAddress(250);    // load page; evict LRU if RAM full

// State queries
sim.GetCPU();          // PID of running process (0 = idle)
sim.GetReadyQueue();   // deque<int> of PIDs waiting
sim.GetMemory();       // vector of {pageNumber, frameNumber, PID}
sim.GetDisk(n);        // FileReadRequest currently on disk n
sim.GetDiskQueue(n);   // deque of queued requests on disk n
```

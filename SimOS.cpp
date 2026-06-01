// OS Simulator — SimOS implementation

#include "SimOS.h"
#include <algorithm>

// ─────────────────────────────────────────────────────────────────────────────
// Constructor
// ─────────────────────────────────────────────────────────────────────────────
SimOS::SimOS(int numberOfDisks, unsigned long long amountOfRAM, unsigned int pageSize)
    : numberOfDisks(numberOfDisks), amountOfRAM(amountOfRAM), pageSize(pageSize)
{
    for (int i = 0; i < numberOfDisks; i++)
        diskQueue.push_back(Disk());

    totalFrames = amountOfRAM / pageSize;
}

// ─────────────────────────────────────────────────────────────────────────────
// Round-Robin CPU Scheduling
// ─────────────────────────────────────────────────────────────────────────────

// Create a new process. If the CPU is free it runs immediately; otherwise
// it joins the back of the ready queue.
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

// Time-slice expired: move current process to back of queue, run next one.
void SimOS::TimerInterrupt()
{
    if (GetCPU() == NO_PROCESS)
        throw std::logic_error("TimerInterrupt: CPU is idle");

    if (!readyQueue.empty())
    {
        currRunningProcess.setState(Process::State::Ready);
        readyQueue.push_back(currRunningProcess);
        currRunningProcess = readyQueue.front();
        currRunningProcess.setState(Process::State::Running);
        readyQueue.pop_front();
        contextSwitches++;
    }
    // If ready queue is empty, the current process simply keeps running.
}

// Running process exits: free its memory pages, schedule the next process.
void SimOS::SimExit()
{
    if (GetCPU() == NO_PROCESS)
        throw std::logic_error("SimExit: CPU is idle");

    int pid = currRunningProcess.getPID();

    // Release every memory frame belonging to this process
    for (auto it = memory.begin(); it != memory.end();)
    {
        if (it->PID == pid)
            it = memory.erase(it);
        else
            ++it;
    }

    currRunningProcess = Process(); // CPU goes idle
    ScheduleNext();
}

// ─────────────────────────────────────────────────────────────────────────────
// FCFS Disk I/O
// ─────────────────────────────────────────────────────────────────────────────

// Current process requests a file from disk. It leaves the CPU until the
// disk signals completion.
void SimOS::DiskReadRequest(int diskNumber, std::string fileName)
{
    if (GetCPU() == NO_PROCESS)
        throw std::logic_error("DiskReadRequest: CPU is idle");
    if (diskNumber < 0 || diskNumber >= numberOfDisks)
        throw std::out_of_range("DiskReadRequest: invalid disk number");

    FileReadRequest req{ currRunningProcess.getPID(), fileName };
    diskQueue[diskNumber].diskReadReq(req, currRunningProcess);
    pidToDisk[currRunningProcess.getPID()] = diskNumber;

    currRunningProcess.setState(Process::State::Waiting);
    currRunningProcess = Process(); // CPU goes idle
    ScheduleNext();
}

// Disk finished its job. The served process re-enters the ready queue.
void SimOS::DiskJobCompleted(int diskNumber)
{
    if (diskNumber < 0 || diskNumber >= numberOfDisks)
        throw std::out_of_range("DiskJobCompleted: invalid disk number");

    Process completed = diskQueue[diskNumber].currProcessReading();
    diskQueue[diskNumber].setNextRequest();
    pidToDisk.erase(completed.getPID());

    completed.setState(Process::State::Ready);
    readyQueue.push_back(completed);

    if (GetCPU() == NO_PROCESS)
        ScheduleNext();
}

// ─────────────────────────────────────────────────────────────────────────────
// LRU Paging
// ─────────────────────────────────────────────────────────────────────────────

// Access a logical address. Load its page if not present (page fault).
// If already in RAM, update its "recently used" position (page hit).
// When RAM is full, evict the least-recently-used page first.
void SimOS::AccessMemoryAddress(unsigned long long address)
{
    if (GetCPU() == NO_PROCESS)
        throw std::logic_error("AccessMemoryAddress: CPU is idle");

    unsigned long long pageNumber = address / pageSize;
    int pid = currRunningProcess.getPID();

    // Search for an existing entry (page hit)
    for (auto it = memory.begin(); it != memory.end(); ++it)
    {
        if (it->pageNumber == pageNumber && it->PID == pid)
        {
            // Move to back = mark as most recently used
            MemoryItem item = *it;
            memory.erase(it);
            memory.push_back(item);
            return; // page hit, done
        }
    }

    // Page fault: load the page into RAM
    if (memory.size() == totalFrames)
        memory.erase(memory.begin()); // evict LRU (front of vector)

    memory.push_back({ pageNumber, nextFrameNumber++, pid });
}

// ─────────────────────────────────────────────────────────────────────────────
// State Getters
// ─────────────────────────────────────────────────────────────────────────────

int SimOS::GetCPU()
{
    return currRunningProcess.getPID(); // 0 == NO_PROCESS == CPU idle
}

std::deque<int> SimOS::GetReadyQueue()
{
    std::deque<int> pids;
    for (auto& p : readyQueue)
        pids.push_back(p.getPID());
    return pids;
}

MemoryUsage SimOS::GetMemory()
{
    return memory;
}

FileReadRequest SimOS::GetDisk(int diskNumber)
{
    if (diskNumber < 0 || diskNumber >= numberOfDisks)
        throw std::out_of_range("GetDisk: invalid disk number");
    return diskQueue[diskNumber].getCurrReq();
}

std::deque<FileReadRequest> SimOS::GetDiskQueue(int diskNumber)
{
    if (diskNumber < 0 || diskNumber >= numberOfDisks)
        throw std::out_of_range("GetDiskQueue: invalid disk number");
    return diskQueue[diskNumber].getDiskReadQueue();
}

// ─────────────────────────────────────────────────────────────────────────────
// Private helpers
// ─────────────────────────────────────────────────────────────────────────────

// If the CPU is idle and something is waiting, run the next ready process.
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

// ─────────────────────────────────────────────────────────────────────────────
// Process State Machine
// ─────────────────────────────────────────────────────────────────────────────

// Returns the state of every currently-alive process.
std::vector<ProcessStateInfo> SimOS::GetProcessStates()
{
    std::vector<ProcessStateInfo> result;

    // CPU
    if (currRunningProcess.getPID() != NO_PROCESS)
        result.push_back({ currRunningProcess.getPID(), Process::State::Running, -1 });

    // Ready queue
    for (auto& p : readyQueue)
        result.push_back({ p.getPID(), Process::State::Ready, -1 });

    // Waiting on disk
    for (int d = 0; d < numberOfDisks; d++)
    {
        FileReadRequest curr = diskQueue[d].getCurrReq();
        if (curr.PID != NO_PROCESS)
            result.push_back({ curr.PID, Process::State::Waiting, d });

        for (auto& req : diskQueue[d].getDiskReadQueue())
            result.push_back({ req.PID, Process::State::Waiting, d });
    }

    // Sort by PID for stable display
    std::sort(result.begin(), result.end(),
              [](const ProcessStateInfo& a, const ProcessStateInfo& b){ return a.PID < b.PID; });
    return result;
}

// Deadlock: every live process is blocked waiting for I/O (no one can make progress).
bool SimOS::DeadlockDetected()
{
    auto states = GetProcessStates();
    if (states.empty()) return false;
    for (auto& s : states)
        if (s.state != Process::State::Waiting) return false;
    return true;
}

int SimOS::GetContextSwitches() { return contextSwitches; }

// OS Simulator — SimOS
// Three fundamental OS subsystems:
//   1. CPU Scheduling    — Round-Robin
//   2. Memory Management — LRU Paging
//   3. Disk I/O          — FCFS

#ifndef SIMOS_H
#define SIMOS_H

#include <vector>
#include <string>
#include <deque>
#include <map>
#include <stdexcept>
#include "Process.h"
#include "Disk.h"

struct ProcessStateInfo
{
    int PID;
    Process::State state;
    int waitingOnDisk; // -1 if not waiting on a disk
};

struct MemoryItem
{
    unsigned long long pageNumber;
    unsigned long long frameNumber;
    int PID;
};

using MemoryUsage = std::vector<MemoryItem>;

constexpr int NO_PROCESS{ 0 };

class SimOS
{
public:
    // Configure: number of disks, total RAM (bytes), page size (bytes)
    SimOS(int numberOfDisks, unsigned long long amountOfRAM, unsigned int pageSize);

    // ── Round-Robin CPU Scheduling ────────────────────────────────────────
    void NewProcess();      // Create a process; runs immediately if CPU is free
    void TimerInterrupt();  // Time-slice expired: rotate current process to back of queue
    void SimExit();         // Running process finishes; free its memory pages

    // ── FCFS Disk I/O ─────────────────────────────────────────────────────
    void DiskReadRequest(int diskNumber, std::string fileName); // Send process to disk
    void DiskJobCompleted(int diskNumber);                      // I/O done; rejoin ready queue

    // ── LRU Paging ────────────────────────────────────────────────────────
    void AccessMemoryAddress(unsigned long long address); // Load page; evict LRU if full

    // ── State Getters ─────────────────────────────────────────────────────
    int                         GetCPU();
    std::deque<int>             GetReadyQueue();
    MemoryUsage                 GetMemory();
    FileReadRequest             GetDisk(int diskNumber);
    std::deque<FileReadRequest> GetDiskQueue(int diskNumber);

    // ── Process State Machine ─────────────────────────────────────────────
    std::vector<ProcessStateInfo> GetProcessStates();
    bool                          DeadlockDetected();  // true if ALL processes are I/O-blocked
    int                           GetContextSwitches();

private:
    int                 numberOfDisks;
    unsigned long long  amountOfRAM;
    unsigned int        pageSize;
    unsigned long long  totalFrames;
    unsigned long long  nextFrameNumber{ 0 };
    int                 pidCounter{ 1 };
    int                 contextSwitches{ 0 };

    std::map<int, int>  pidToDisk; // tracks which disk each waiting process is on

    Process             currRunningProcess;
    std::deque<Process> readyQueue;
    MemoryUsage         memory;
    std::vector<Disk>   diskQueue;

    void ScheduleNext(); // promote front of ready queue to CPU
};

#endif

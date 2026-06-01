// OS Simulator
//Set Path:  set PATH=C:\msys64\ucrt64\bin;%PATH%
// Compile:  g++ -std=c++17 SimOS.cpp Disk.cpp Process.cpp main.cpp -o sim
// Run:      ./sim   (Linux/Mac)   or   sim.exe  (Windows)

#include "SimOS.h"
#include <iostream>
#include <string>
#include <iomanip>

// ── Pretty-print helpers ──────────────────────────────────────────────────────

void printSeparator() { std::cout << std::string(56, '-') << "\n"; }

void printState(SimOS& sim, int numDisks)
{
    printSeparator();

    // CPU
    int cpu = sim.GetCPU();
    std::cout << "  CPU         : ";
    if (cpu == NO_PROCESS) std::cout << "(idle)\n";
    else                   std::cout << "P" << cpu << "\n";

    // Ready Queue
    std::cout << "  Ready Queue : [ ";
    for (int pid : sim.GetReadyQueue()) std::cout << "P" << pid << " ";
    std::cout << "]\n";

    // Memory
    std::cout << "  Memory (LRU): [ ";
    for (auto& m : sim.GetMemory())
        std::cout << "P" << m.PID << ":pg" << m.pageNumber << "@fr" << m.frameNumber << " ";
    std::cout << "]\n";

    // Disks
    for (int d = 0; d < numDisks; d++)
    {
        FileReadRequest curr = sim.GetDisk(d);
        std::cout << "  Disk " << d << "      : ";
        if (curr.PID == 0) std::cout << "(idle)";
        else               std::cout << "P" << curr.PID << " reading \"" << curr.fileName << "\"";

        auto q = sim.GetDiskQueue(d);
        if (!q.empty())
        {
            std::cout << "  |  Queue: ";
            for (auto& r : q) std::cout << "P" << r.PID << ":\"" << r.fileName << "\" ";
        }
        std::cout << "\n";
    }

    // ── Process State Machine ─────────────────────────────────────────────
    auto states = sim.GetProcessStates();
    if (!states.empty())
    {
        std::cout << "\n  Process States (5-State Model):\n";
        const char* stateNames[] = { "NEW", "READY", "RUNNING", "WAITING", "TERMINATED" };
        for (auto& s : states)
        {
            std::string label = stateNames[static_cast<int>(s.state)];
            std::cout << "    P" << std::setw(2) << s.PID
                      << "  ->  " << std::setw(10) << std::left << label;
            if (s.waitingOnDisk >= 0)
                std::cout << "  (blocked on Disk " << s.waitingOnDisk << ")";
            std::cout << "\n";
        }
    }

    // ── Deadlock check ────────────────────────────────────────────────────
    if (sim.DeadlockDetected())
        std::cout << "\n  *** DEADLOCK DETECTED — all processes blocked on I/O ***\n";

    std::cout << "  Context switches: " << sim.GetContextSwitches() << "\n";
    printSeparator();
}

void printMenu()
{
    std::cout << "\n  1) New Process\n"
              << "  2) Timer Interrupt\n"
              << "  3) Exit Process\n"
              << "  4) Disk Read Request\n"
              << "  5) Disk Job Completed\n"
              << "  6) Access Memory Address\n"
              << "  7) Print State\n"
              << "  0) Quit\n"
              << "\n  Choice: ";
}

// ── Main ──────────────────────────────────────────────────────────────────────

int main()
{
    int disks      = 0;
    unsigned long long ram  = 0;
    unsigned int pageSize   = 0;

    std::cout << "=== OS Simulator ===\n\n";
    std::cout << "Number of hard disks  : "; std::cin >> disks;
    std::cout << "RAM size (bytes)      : "; std::cin >> ram;
    std::cout << "Page size (bytes)     : "; std::cin >> pageSize;

    if (ram % pageSize != 0)
    {
        std::cerr << "Error: RAM must be a multiple of page size.\n";
        return 1;
    }

    SimOS sim(disks, ram, pageSize);
    std::cout << "\nSystem ready. Total frames: " << ram / pageSize << "\n";
    printState(sim, disks);

    int choice = -1;
    while (choice != 0)
    {
        printMenu();
        std::cin >> choice;

        try
        {
            switch (choice)
            {
            case 1:
                sim.NewProcess();
                std::cout << "  → Process created.\n";
                break;

            case 2:
                sim.TimerInterrupt();
                std::cout << "  → Timer interrupt fired.\n";
                break;

            case 3:
                sim.SimExit();
                std::cout << "  → Process exited.\n";
                break;

            case 4: {
                int d; std::string f;
                std::cout << "  Disk number : "; std::cin >> d;
                std::cout << "  File name   : "; std::cin >> f;
                sim.DiskReadRequest(d, f);
                std::cout << "  → Process queued on disk " << d << ".\n";
                break;
            }

            case 5: {
                int d;
                std::cout << "  Disk number : "; std::cin >> d;
                sim.DiskJobCompleted(d);
                std::cout << "  → Disk " << d << " job completed.\n";
                break;
            }

            case 6: {
                unsigned long long addr;
                std::cout << "  Address : "; std::cin >> addr;
                sim.AccessMemoryAddress(addr);
                std::cout << "  → Memory accessed.\n";
                break;
            }

            case 7:
                break; // falls through to printState below

            case 0:
                std::cout << "Goodbye.\n";
                break;

            default:
                std::cout << "  Unknown option.\n";
                continue;
            }
        }
        catch (const std::exception& e)
        {
            std::cout << "  [Error] " << e.what() << "\n";
        }

        if (choice != 0)
            printState(sim, disks);
    }

    return 0;
}

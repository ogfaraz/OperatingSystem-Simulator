// OS Simulator — Process
// State machine for a single process (no parent/child complexity).

#ifndef PROCESS_H
#define PROCESS_H

class Process
{
public:
    // The 5 classic process states taught in OS courses
    enum class State { New, Ready, Running, Waiting, Terminated };

    Process();              // default: PID 0 (represents "no process" / CPU idle)
    explicit Process(int PID);

    int   getPID()   const;
    State getState() const;
    void  setPID(int PID);
    void  setState(State s);

private:
    int   pid;
    State state;
};

#endif
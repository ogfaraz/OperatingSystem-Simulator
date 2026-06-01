// OS Simulator \u2014 Process implementation

#include "Process.h"

Process::Process() : pid(0), state(State::New) {}

Process::Process(int PID) : pid(PID), state(State::New) {}

int   Process::getPID()   const { return pid; }
Process::State Process::getState() const { return state; }
void  Process::setPID(int PID)    { pid = PID; }
void  Process::setState(State s)  { state = s; }
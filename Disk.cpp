#include "Disk.h"

Disk::Disk() //to initialize current request
{
    currReadReq = {0, ""}; //pid of 0 and empty string initially
    currReadProcess = Process(); //initialize with default process
}

void Disk::diskReadReq(FileReadRequest ReadReq, Process Process) //to allow process to read the disk
{
    //first push the requests into disk read queue
    diskReadQueue.push_back(ReadReq);
        
    //also store associated process
    processQueue.push_back(Process);

    if (currReadReq.PID == 0) //if nobodys in the queue
    {
        currReadReq = diskReadQueue.front();
        currReadProcess = processQueue.front();
        diskReadQueue.pop_front();
        processQueue.pop_front();
    }
}

Process Disk::currProcessReading()
{
    return currReadProcess;
}

//getters

std::deque<FileReadRequest> Disk::getDiskReadQueue()
{
    return diskReadQueue;
}

FileReadRequest Disk::getCurrReq()
{
    return currReadReq;
}

void Disk::setNextRequest()
{
    if (!diskReadQueue.empty()) {
        currReadReq = diskReadQueue.front();
        currReadProcess = processQueue.front();
        diskReadQueue.pop_front();
        processQueue.pop_front();
    } else {
        currReadReq = {0, ""}; // Reset to default if no request is pending
        currReadProcess = Process(); // Reset to default process
    }
}
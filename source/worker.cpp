/****************************************************************************
 * WiiMC
 *
 * worker.cpp
 *
 * Runs blocking work off the main thread
 ****************************************************************************/

#include "drivers/ThreadDriver.h"
#include "drivers/Thread.h"
#include "menu.h"
#include "worker.h"

// https and folders inside folders need room
#define WORKER_STACKSIZE (96*1024)

static Thread worker;
static ThreadSync *workerSync = NULL; // made late: mutexes need the platform
static ThreadId mainThread;
static void (*workerTask)(void *) = NULL; // set while there is work to do
static void *workerArg = NULL;

static void *WorkerThread(void *)
{
    workerSync->mutex.lock();

    while(true)
    {
        while(!workerTask && !worker.stopRequested())
            workerSync->workCond.wait(workerSync->mutex);

        if(!workerTask)
            break;

        workerSync->mutex.unlock();
        workerTask(workerArg);
        workerSync->mutex.lock();
        workerTask = NULL;
    }

    workerSync->mutex.unlock();
    return NULL;
}

static void WakeWorkerThread()
{
    MutexLock guard(workerSync->mutex);
    workerSync->workCond.signal();
}

void StartWorkerThread()
{
    if(worker.isRunning())
        return;

    if(!workerSync)
        workerSync = new ThreadSync;

    mainThread = ThreadId::current();

    // the main thread's own priority, so a task runs as it did there
    worker.start(WorkerThread, NULL, WORKER_STACKSIZE, ThreadPriority::Normal, WakeWorkerThread);
}

void StopWorkerThread()
{
    worker.requestStop();
    worker.join();
}

bool IsMainThread()
{
    return ThreadId::current() == mainThread;
}

static bool WorkerBusy()
{
    MutexLock guard(workerSync->mutex);
    return workerTask != NULL;
}

void RunWithGuiUpdates(void (*task)(void *), void *arg)
{
    // a busy worker means this call came from a frame of an earlier wait
    if(!worker.isRunning() || ThreadId::current() != mainThread || WorkerBusy())
    {
        task(arg);
        return;
    }

    workerSync->mutex.lock();
    workerArg = arg;
    workerTask = task;
    workerSync->workCond.signal();
    workerSync->mutex.unlock();

    // no early way out, as the task uses the caller's variables
    while(WorkerBusy())
        GuiFrame();

    // the task may have ended its progress window with no frame since
    CloseStaleProgressWindow();
}

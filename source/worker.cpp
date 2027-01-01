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

// protected by workerSync->mutex
static BgTaskFn workerTask = NULL; // set while there is a task being waited on
static void *workerArg = NULL;

// queued fire-and-forget tasks, run by the worker thread whenever it has
// nothing else to do - see QueueBackgroundTask()
#define BG_TASK_QUEUE_SIZE 4
struct BgQueuedTask { BgTaskFn fn; void *arg; };
static BgQueuedTask bgTasks[BG_TASK_QUEUE_SIZE]; // ring buffer, protected by workerSync->mutex
static int bgHead = 0;
static int bgCount = 0;

static void *WorkerThread(void *)
{
    workerSync->mutex.lock();

    while(!worker.stopRequested())
    {
        while(!workerTask && bgCount == 0 && !worker.stopRequested())
            workerSync->workCond.wait(workerSync->mutex);

        if(workerTask) // something is waiting on this - always ahead of queued tasks
        {
            BgTaskFn fn = workerTask;
            void *arg = workerArg;
            workerSync->mutex.unlock();

            fn(arg);

            workerSync->mutex.lock();
            workerTask = NULL;
        }
        else if(bgCount > 0 && !worker.stopRequested())
        {
            BgQueuedTask task = bgTasks[bgHead];
            bgHead = (bgHead + 1) % BG_TASK_QUEUE_SIZE;
            bgCount--;
            workerSync->mutex.unlock();

            task.fn(task.arg);

            workerSync->mutex.lock();
        }
    }

    workerSync->mutex.unlock();
    return NULL;
}

static void WakeWorkerThread()
{
    MutexLock guard(workerSync->mutex);
    workerSync->workCond.signal();
}

bool RunOnWorkerThread(BgTaskFn fn, void *arg)
{
    if(!worker.isRunning())
        return false;

    MutexLock guard(workerSync->mutex);

    if(workerTask)
        return false;

    workerTask = fn;
    workerArg = arg;
    workerSync->workCond.signal();
    return true;
}

bool IsWorkerThreadFinished()
{
    MutexLock guard(workerSync->mutex);
    return workerTask == NULL;
}

bool QueueBackgroundTask(BgTaskFn fn, void *arg)
{
    if(!worker.isRunning() || worker.stopRequested())
        return false;

    MutexLock guard(workerSync->mutex);

    for(int i = 0; i < bgCount; i++)
    {
        const BgQueuedTask & queued = bgTasks[(bgHead + i) % BG_TASK_QUEUE_SIZE];

        if(queued.fn == fn && queued.arg == arg)
            return true; // already waiting to run
    }

    if(bgCount >= BG_TASK_QUEUE_SIZE)
        return false;

    bgTasks[(bgHead + bgCount) % BG_TASK_QUEUE_SIZE] = { fn, arg };
    bgCount++;
    workerSync->workCond.signal();
    return true;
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

void RunWithGuiUpdates(BgTaskFn task, void *arg)
{
    // a busy worker means this call came from a frame of an earlier wait
    if(!IsMainThread() || !RunOnWorkerThread(task, arg))
    {
        task(arg);
        return;
    }

    // no early way out, as the task uses the caller's variables
    while(!IsWorkerThreadFinished())
        GuiFrame();

    // the task may have ended its progress window with no frame since
    CloseStaleProgressWindow();
}

/****************************************************************************
 * WiiMC
 *
 * worker.h
 *
 * Runs blocking work off the main thread
 ****************************************************************************/

#ifndef _WORKER_H_
#define _WORKER_H_

#include <type_traits>

void StartWorkerThread(); // call from the main thread
void StopWorkerThread();
bool IsMainThread(); // true once StartWorkerThread() has run there

void RunWithGuiUpdates(void (*task)(void *), void *arg);

/****************************************************************************
 * RunWithGuiUpdates
 *
 * Runs a task that may block, such as a mount, a connection or a file read,
 * and returns once it is done. Called on the main thread, the task runs on
 * the worker while the main thread keeps the GUI going. Called on any other
 * thread, the worker included, it runs where it is.
 *
 * A task should leave prompts to its caller.
 ***************************************************************************/
template<typename Task> void RunWithGuiUpdates(Task && task)
{
    RunWithGuiUpdates([](void *arg)
    {
        (*static_cast<typename std::remove_reference<Task>::type *>(arg))();
    }, &task);
}

#endif

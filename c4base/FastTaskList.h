#ifndef FastTaskList_H
#define FastTaskList_H

#include "FairTask.h"
#include <vector>

// Runs the tasks of a run with less time between them, for online runs at high event rates.
// FairRoot walks its list of tasks three times per event, which takes longer than many of the tasks themselves.
// This list walks a plain vector twice. The order of the tasks and what they do stay the same.
//
// Use it instead of FairRoot's own list, before the first AddTask:
//     run->SetTask(new FastTaskList());
//
// Everything outside the event loop is still done by FairRoot: Init, ReInit, parameter containers and FinishTask.
// It also runs the events as usual if a task has subtasks, or while FairMonitor or gDebug > 1 is on.
// Breakpoints set on a task (TTask::SetBreakin and SetBreakout) have no effect.
class FastTaskList : public FairTask
{
    public:
        FastTaskList();

        void Add(TTask* task) override;
        void ExecuteTask(Option_t* option = "0") override;
        void FinishEvent() override;

    private:
        bool UseFairRoot();

        std::vector<FairTask*> fFastTasks; //! the same tasks as in GetListOfTasks()
        bool fListed = false;              //! fFastTasks is up to date
        bool fNeedsFairRoot = false;       //! a task has subtasks

    public:
        ClassDefOverride(FastTaskList, 0);
};

#endif

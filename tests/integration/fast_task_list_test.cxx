// Build the fast_task_list_test target and run it in the configured c4Root environment.
// Checks that FastTaskList calls the tasks of a run exactly as FairRoot's own list does.
#undef NDEBUG
#include <cassert>

#include "EventHeader.h"
#include "FairLogger.h"
#include "FairMonitor.h"
#include "FairRunOnline.h"
#include "FairTask.h"
#include "FastTaskList.h"
#include "TList.h"

#include <chrono>
#include <iostream>
#include <string>
#include <vector>

namespace
{
using Calls = std::vector<std::string>;

class Recorder : public FairTask
{
    public:
        Recorder(const char* name, Calls& calls, InitStatus status = kSUCCESS) : FairTask(name), fCalls(calls), fStatus(status) {}
        void Exec(Option_t* option) override
        {
            fCalls.push_back(std::string("Exec ") + GetName() + option);
            if (fStops && ++fEvents == 2) fStops->SetActive(false);
        }
        void FinishEvent() override { Record("FinishEvent"); }
        void FinishTask() override { Record("FinishTask"); }
        void SetParContainers() override { Record("SetParContainers"); }
        InitStatus Init() override { Record("Init"); return fStatus; }
        InitStatus ReInit() override { Record("ReInit"); return kSUCCESS; }
        void StopAtSecondEvent(FairTask* task) { fStops = task; }

    private:
        void Record(const char* call) { fCalls.push_back(std::string(call) + " " + GetName()); }

        Calls& fCalls;
        InitStatus fStatus;
        FairTask* fStops = nullptr;
        int fEvents = 0;
};

enum class Case { Plain, Subtask, AddedLater, Inactive };

Calls RunTasks(FairTask& list, Case testCase)
{
    Calls calls;
    Recorder first("first", calls), failing("failing", calls, kERROR), stopped("stopped", calls), off("off", calls),
             last("last", calls), sub("sub", calls), late("late", calls);
    first.StopAtSecondEvent(&stopped);
    off.SetActive(false);
    for (auto* task : {&first, &failing, &stopped, &off, &last}) list.Add(task);
    if (testCase == Case::Subtask) last.Add(&sub);

    // The order of FairRunOnline
    list.SetParTask();
    list.InitTask();
    for (int event = 0; event < 4; ++event)
    {
        if (event == 3 && testCase == Case::AddedLater) list.GetListOfTasks()->Remove(&first), list.Add(&late);
        if (event == 3 && testCase == Case::Inactive) list.SetActive(false);
        list.ExecuteTask("");
        list.FinishEvent();
    }
    list.ReInitTask();
    list.FinishTask();
    assert(list.GetListOfTasks()->FindObject("last") == &last);
    list.GetListOfTasks()->Clear("nodelete");
    return calls;
}

class Empty : public FairTask
{
    public:
        void Exec(Option_t*) override {}
        void FinishEvent() override {}
};

double Nanoseconds(FairTask& list)
{
    const int tasks = 40, events = 200000;
    for (int i = 0; i < tasks; ++i) list.Add(new Empty);
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < events; ++i) list.ExecuteTask(""), list.FinishEvent();
    const std::chrono::duration<double, std::nano> time = std::chrono::steady_clock::now() - start;
    return time.count() / events;
}
}

int main()
{
    fair::Logger::SetConsoleSeverity("error");

    for (bool monitor : {false, true})
    {
        FairMonitor::GetMonitor()->EnableMonitor(monitor);
        for (auto testCase : {Case::Plain, Case::Subtask, Case::AddedLater, Case::Inactive})
        {
            FairTask usual("FairTaskList");
            FastTaskList fast;
            const auto expected = RunTasks(usual, testCase);
            assert(expected.size() >= 30);
            assert(RunTasks(fast, testCase) == expected);
        }
    }
    FairMonitor::GetMonitor()->EnableMonitor(false);

    // The run accepts it in place of its own list, and finds the tasks in it.
    FairRunOnline run;
    run.SetTask(new FastTaskList());
    Calls calls;
    auto* task = new Recorder("task", calls);
    run.AddTask(task);
    assert(run.GetTask("task") == task);

    FairTask usual("FairTaskList");
    FastTaskList fast;
    std::cout << "Time between 40 tasks: " << Nanoseconds(usual) << " ns per event with FairRoot's list, "
              << Nanoseconds(fast) << " ns with FastTaskList\n";
}

/******************************************************************************
 *   Copyright (C) 2024 GSI Helmholtzzentrum für Schwerionenforschung GmbH    *
 *   Copyright (C) 2024 Members of HISPEC/DESPEC Collaboration                *
 *                                                                            *
 *             This software is distributed under the terms of the            *
 *                 GNU General Public Licence (GPL) version 3,                *
 *                    copied verbatim in the file "LICENSE".                  *
 *                                                                            *
 * In applying this license GSI does not waive the privileges and immunities  *
 * granted to it by virtue of its status as an Intergovernmental Organization *
 * or submit itself to any jurisdiction.                                      *
 ******************************************************************************/

#include "FastTaskList.h"
#include "c4Logger.h"

#include "FairMonitor.h"
#include "TList.h"

// The name of FairRoot's own list
FastTaskList::FastTaskList()
    :   FairTask("FairTaskList")
{
}

void FastTaskList::Add(TTask* task)
{
    FairTask::Add(task);
    fListed = false;
}

bool FastTaskList::UseFairRoot()
{
    if (!fListed || static_cast<std::size_t>(fTasks->GetSize()) != fFastTasks.size())
    {
        fFastTasks.clear();
        fNeedsFairRoot = false;
        for (auto* object : *fTasks)
        {
            auto* task = dynamic_cast<FairTask*>(object);
            fFastTasks.push_back(task);
            const auto* subtasks = task ? task->GetListOfTasks() : nullptr; // also null for a task without a name
            if (task && (!subtasks || subtasks->GetSize() == 0)) continue;
            fNeedsFairRoot = true;
            c4LOG(info, "Running all tasks the usual way, because " << object->GetName() << " has subtasks.");
        }
        fListed = true;
    }
    return fNeedsFairRoot || gDebug > 1 || FairMonitor::GetMonitor()->IsRunning();
}

void FastTaskList::ExecuteTask(Option_t* option)
{
    // FairRoot also reports the error if a task is already running.
    if (fgBeginTask || UseFairRoot())
    {
        FairTask::ExecuteTask(option);
        return;
    }
    if (!IsActive()) return;

    fgBeginTask = this;
    for (std::size_t i = 0; i < fFastTasks.size(); ++i)
        if (fFastTasks[i]->IsActive()) fFastTasks[i]->Exec(option);
    fgBeginTask = nullptr;
}

void FastTaskList::FinishEvent()
{
    if (UseFairRoot())
    {
        FairTask::FinishEvent();
        return;
    }
    if (!IsActive()) return;

    // Like FairRoot, also for tasks that are not active: the task itself decides.
    for (std::size_t i = 0; i < fFastTasks.size(); ++i) fFastTasks[i]->FinishEvent();
}

ClassImp(FastTaskList)

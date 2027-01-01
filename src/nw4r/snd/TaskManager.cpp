#include "nw4r/snd_thread.h"

namespace nw4r {
namespace snd {
namespace detail {

TaskManager& TaskManager::GetInstance() {
    static TaskManager instance;
    return instance;
}

TaskManager::TaskManager() : currentTask_(NULL), isWaitCancelled_(false) {
    OSInitThreadQueue(&appendQueue_);
    OSInitThreadQueue(&doneQueue_);
}

void TaskManager::AppendTask(Task* task, TaskPriority priority) {
    ut::AutoInterruptLock lock;
    task->isBusy_ = true;
    tasks_[priority].PushBack(task);
    OSWakeupThread(&appendQueue_);
}

Task* TaskManager::GetNextTask(TaskPriority priority, bool remove) {
    ut::AutoInterruptLock lock;
    if (tasks_[priority].IsEmpty()) {
        return NULL;
    }
    Task* task = &tasks_[priority].GetFront();
    if (remove) {
        tasks_[priority].PopFront();
    }
    return task;
}

Task* TaskManager::PopTask() {
    ut::AutoInterruptLock lock;
    Task* task;
    if ((task = GetNextTask(PRIORITY_HIGH, true)) != NULL) {
        return task;
    }
    if ((task = GetNextTask(PRIORITY_MIDDLE, true)) != NULL) {
        return task;
    }
    if ((task = GetNextTask(PRIORITY_LOW, true)) != NULL) {
        return task;
    }
    return NULL;
}

Task* TaskManager::GetNextTask() {
    ut::AutoInterruptLock lock;
    Task* task;
    if ((task = GetNextTask(PRIORITY_HIGH, false)) != NULL) {
        return task;
    }
    if ((task = GetNextTask(PRIORITY_MIDDLE, false)) != NULL) {
        return task;
    }
    if ((task = GetNextTask(PRIORITY_LOW, false)) != NULL) {
        return task;
    }
    return NULL;
}

Task* TaskManager::ExecuteTask() {
    Task* task = PopTask();
    if (task == NULL) {
        return NULL;
    }
    currentTask_ = task;
    task->isBusy_ = false;
    task->Execute();
    currentTask_ = NULL;
    OSWakeupThread(&doneQueue_);
    return task;
}

void TaskManager::CancelTask(Task* task) {
    ut::AutoInterruptLock lock;
    if (task == currentTask_) {
        task->OnCancel();
        while (task == currentTask_) {
            OSSleepThread(&doneQueue_);
        }
    } else {
        for (int i = 0; i < PRIORITY_NUM; i++) {
            TaskPriority priority = static_cast<TaskPriority>(i);
            for (Task::LinkList::Iterator it = tasks_[priority].GetBeginIter();
                 it != tasks_[priority].GetEndIter();) {
                Task::LinkList::Iterator current = it++;
                if (&*current == task) {
                    tasks_[priority].Erase(current);
                    current->isBusy_ = false;
                    current->Cancel();
                    break;
                }
            }
        }
    }
}

void TaskManager::CancelAllTask() {
    ut::AutoInterruptLock lock;
    for (int i = 0; i < PRIORITY_NUM; i++) {
        TaskPriority priority = static_cast<TaskPriority>(i);
        Task::LinkList& tasks = tasks_[priority];
        while (!tasks.IsEmpty()) {
            Task& task = tasks.GetBack();
            tasks.PopBack();
            task.isBusy_ = false;
            task.Cancel();
        }
    }
    if (currentTask_ != NULL) {
        currentTask_->OnCancel();
        while (currentTask_ != NULL) {
            OSSleepThread(&doneQueue_);
        }
    }
}

void TaskManager::WaitTask() {
    ut::AutoInterruptLock lock;
    isWaitCancelled_ = false;
    while (GetNextTask() == NULL && !isWaitCancelled_) {
        OSSleepThread(&appendQueue_);
    }
}

void TaskManager::CancelWaitTask() {
    ut::AutoInterruptLock lock;
    isWaitCancelled_ = true;
    OSWakeupThread(&appendQueue_);
}

} // namespace detail
} // namespace snd
} // namespace nw4r

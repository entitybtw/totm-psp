/* The handlers' timed steps: a few small state machines run once a frame. */
#include "app_tasks.h"
#include "app.h"

#define MAX_TASKS 16
static Task tasks[MAX_TASKS];


Task *task_start(void (*fn)(Task *), double arg)
{
    int i;
    for (i = 0; i < MAX_TASKS; ++i)
        if (!tasks[i].fn) {
            tasks[i].fn = fn; tasks[i].step = 0; tasks[i].t = A.TIMER; tasks[i].arg = arg;
            return &tasks[i];
        }
    return 0;
}

void task_stop_all(void (*fn)(Task *))
{
    int i;
    for (i = 0; i < MAX_TASKS; ++i) if (tasks[i].fn == fn) tasks[i].fn = 0;
}

void tasks_step(void)
{
    int i;
    for (i = 0; i < MAX_TASKS; ++i) if (tasks[i].fn) tasks[i].fn(&tasks[i]);
}

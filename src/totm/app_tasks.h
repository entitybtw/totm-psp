/* TotM handler tasks (app_tasks.c): fn runs each frame until it clears t->fn. */
#ifndef TOTM_APP_TASKS_H
#define TOTM_APP_TASKS_H

typedef struct Task Task;
struct Task { void (*fn)(Task *); int step; double t; double arg; };  /* t: A.TIMER at the start */

Task *task_start(void (*fn)(Task *), double arg);   /* 0 if all slots are busy */
void task_stop_all(void (*fn)(Task *));
void tasks_step(void);
#endif

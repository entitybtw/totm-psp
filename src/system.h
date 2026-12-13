/* system.c -- what every game on the PSP sets up the same way. */
#ifndef TOTM_SYSTEM_H
#define TOTM_SYSTEM_H
/* The CPU at 333 MHz and the HOME / sleep callbacks on their own thread: HOME asks
 * "quit game?" and goes back to the XMB, sleep sets the clock again on resume (the
 * firmware may bring it back to default). `save`, when set, runs before quitting
 * and before the console goes to sleep, so a battery that dies in sleep loses
 * nothing. */
void system_start(void (*save)(void));
#endif

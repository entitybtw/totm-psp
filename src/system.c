#include "system.h"
#include <pspkernel.h>
#include <psppower.h>

static void (*save_hook)(void);

static void set_clock(void) { scePowerSetClockFrequency(333, 333, 166); }

static int exit_callback(int a, int b, void *c)
{
    (void)a; (void)b; (void)c;
    if (save_hook) save_hook();
    sceKernelExitGame();
    return 0;
}

static int power_callback(int unknown, int flags, void *arg)
{
    (void)unknown; (void)arg;
    if ((flags & PSP_POWER_CB_SUSPENDING) && save_hook) save_hook();
    if (flags & PSP_POWER_CB_RESUME_COMPLETE) set_clock();
    return 0;
}

static int callback_thread(SceSize args, void *argp)
{
    (void)args; (void)argp;
    sceKernelRegisterExitCallback(sceKernelCreateCallback("Exit Callback", exit_callback, NULL));
    scePowerRegisterCallback(-1, sceKernelCreateCallback("Power Callback", power_callback, NULL));
    sceKernelSleepThreadCB();
    return 0;
}

void system_start(void (*save)(void))
{
    int th;
    save_hook = save;
    set_clock();
    th = sceKernelCreateThread("exit_cb", callback_thread, 0x11, 0xFA0, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);
}

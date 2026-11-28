#include "FreeRTOS.h"
#include "task.h"

_Static_assert(configTOTAL_HEAP_SIZE >= 2048, "NOMADOS_RTOS_HEAP_BYTES must be at least 2048 bytes");

/* Static kernel tasks never consume the small, separately maintained heap_4. */
void vApplicationGetIdleTaskMemory(StaticTask_t **control,
                                  StackType_t **stack,
                                  configSTACK_DEPTH_TYPE *depth)
{
    static StaticTask_t idleControl;
    static StackType_t idleStack[configMINIMAL_STACK_SIZE];
    *control = &idleControl;
    *stack = idleStack;
    *depth = configMINIMAL_STACK_SIZE;
}

void vApplicationGetTimerTaskMemory(StaticTask_t **control,
                                   StackType_t **stack,
                                   configSTACK_DEPTH_TYPE *depth)
{
    static StaticTask_t timerControl;
    static StackType_t timerStack[configTIMER_TASK_STACK_DEPTH];
    *control = &timerControl;
    *stack = timerStack;
    *depth = configTIMER_TASK_STACK_DEPTH;
}

void nomadosRtosAssert(const char *file, int line)
{
    /* Keep arguments visible to a debugger; never resume with a broken kernel. */
    (void)file;
    (void)line;
    taskDISABLE_INTERRUPTS();
    for (;;) {}
}

#include <reent.h>
#include "FreeRTOS.h"
#include "task.h"

void __malloc_lock(struct _reent *r)
{
    (void)r;
    vTaskSuspendAll();   // nests safely, which newlib needs
}

void __malloc_unlock(struct _reent *r)
{
    (void)r;
    (void)xTaskResumeAll();
}
#pragma once

#define configNUMBER_OF_CORES               2      // set to 1 for single-core
#define configTICK_CORE                     0
#define configUSE_CORE_AFFINITY             1
#define configRUN_MULTIPLE_PRIORITIES       1

#define configUSE_PREEMPTION                1
#define configUSE_TIME_SLICING              1
#define configCPU_CLOCK_HZ                  125000000UL  // match your actual sys clock if you change it
#define configTICK_RATE_HZ                  1000
#define configMAX_PRIORITIES                8
#define configMINIMAL_STACK_SIZE            256          // in words (4 bytes each)
#define configSTACK_DEPTH_TYPE              uint32_t
#define configMAX_TASK_NAME_LEN             16

#define configSUPPORT_DYNAMIC_ALLOCATION    1
#define configSUPPORT_STATIC_ALLOCATION     0
#define configTOTAL_HEAP_SIZE               (128 * 1024)

#define configUSE_MUTEXES                   1
#define configUSE_RECURSIVE_MUTEXES         1
#define configUSE_COUNTING_SEMAPHORES       1
#define configUSE_TASK_NOTIFICATIONS        1
#define configQUEUE_REGISTRY_SIZE           8

#define configUSE_TIMERS                    1
#define configTIMER_TASK_PRIORITY           (configMAX_PRIORITIES - 1)
#define configTIMER_QUEUE_LENGTH            10
#define configTIMER_TASK_STACK_DEPTH        512

// Error checking removed riskily
#define configCHECK_FOR_STACK_OVERFLOW      0
#define configUSE_MALLOC_FAILED_HOOK        0

#define INCLUDE_vTaskDelay                  1
#define INCLUDE_vTaskDelayUntil             1
#define INCLUDE_vTaskDelete                 1
#define INCLUDE_vTaskSuspend                1
#define INCLUDE_xTaskGetCurrentTaskHandle   1
#define INCLUDE_xTaskGetSchedulerState      1
#define INCLUDE_xSemaphoreGetMutexHolder    1
#define INCLUDE_uxTaskGetStackHighWaterMark 1
#define configTICK_TYPE_WIDTH_IN_BITS       TICK_TYPE_WIDTH_32_BITS
#define configUSE_IDLE_HOOK                 0
#define configUSE_TICK_HOOK                 0
#define configUSE_PASSIVE_IDLE_HOOK         0   // needed for SMP builds

// Recommended for the RP2040 port so Pico SDK sync/sleep primitives play nice with tasks
#define configSUPPORT_PICO_SYNC_INTEROP     1
#define configSUPPORT_PICO_TIME_INTEROP     1

#define configUSE_EVENT_GROUPS              1
#define configUSE_TRACE_FACILITY            1
#define INCLUDE_xTimerPendFunctionCall      1
#define INCLUDE_xEventGroupSetBitFromISR    1
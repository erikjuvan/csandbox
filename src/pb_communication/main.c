#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>

/* Called by FreeRTOS when a stack overflow is detected */
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;
    printf("STACK OVERFLOW in task: %s\n", pcTaskName);
    taskDISABLE_INTERRUPTS();
    for(;;);
}

/* Optional: called when malloc fails */
void vApplicationMallocFailedHook(void)
{
    printf("MALLOC FAILED!\n");
    taskDISABLE_INTERRUPTS();
    for(;;);
}

/* Optional: idle hook */
void vApplicationIdleHook(void)
{
    printf("IDLE\n");
    // Called in the idle task loop
}

/* Optional: tick hook */
void vApplicationTickHook(void)
{
    printf("TICK\n");
    // Called every tick
}

void process(void *pvParameters)
{
    printf("process started\n");

    while (1)
    {

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

void com(void *pvParameters)
{
    printf("com started\n");

    while (1)
    {

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

int main(void)
{
    const int process_priority = 1;
    const int com_priority = 2;

    xTaskCreate(process, "process", configMINIMAL_STACK_SIZE, NULL, process_priority, NULL);
    xTaskCreate(com, "com", configMINIMAL_STACK_SIZE, NULL, com_priority, NULL);

    vTaskStartScheduler(); // Never returns

    return 0;
}

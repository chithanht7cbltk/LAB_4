/*
 * scheduler.h
 *
 *  Created on: Nov 18, 2025
 *      Author: cthanh
 */

#ifndef INC_SCHEDULER_H_
#define INC_SCHEDULER_H_

#include <stdint.h>

#define SCH_MAX_TASKS 40
#define NO_TASK_ID    0
#define TICK_MS       10   // tick = 10ms

typedef struct
{
    void (*pTask)(void);
    uint32_t Delay;   // in ticks
    uint32_t Period;  // in ticks
    uint8_t  RunMe;
    uint32_t TaskID;
} sTask;

void SCH_Init(void);
void SCH_Update(void);

uint32_t SCH_Add_Task(void (*pFunction)(), uint32_t DELAY_ms, uint32_t PERIOD_ms);
uint8_t  SCH_Delete_Task(uint32_t taskID);

void SCH_Dispatch_Tasks(void);

#endif /* INC_SCHEDULER_H_ */

/*
 * scheduler.c
 *
 *  Created on: Nov 18, 2025
 *      Author: cthanh
 */

#include "scheduler.h"
#include <string.h> // memset

static sTask SCH_tasks_G[SCH_MAX_TASKS];
static uint32_t newTaskID = NO_TASK_ID;

static uint32_t Get_New_Task_ID(void)
{
    newTaskID++;
    if (newTaskID == NO_TASK_ID) newTaskID++;
    return newTaskID;
}

void SCH_Init(void)
{
    // clear task list
    memset(SCH_tasks_G, 0, sizeof(SCH_tasks_G));
    newTaskID = NO_TASK_ID;
}

/*
 * SCH_Update() : TIMER_RUN gọi trong ISR mỗi TICK_MS
 * Chỉ giảm Delay của task đầu (delta-list)
 */
void SCH_Update(void)
{
    // nếu list rỗng -> nothing
    if (SCH_tasks_G[0].pTask != 0 && SCH_tasks_G[0].RunMe == 0)
    {
        if (SCH_tasks_G[0].Delay > 0)
        {
            SCH_tasks_G[0].Delay--;
        }
        if (SCH_tasks_G[0].Delay == 0)
        {
            SCH_tasks_G[0].RunMe = 1;
        }
    }
}

/*
 * SCH_Add_Task: SET_TIMER; nhập DELAY_ms, PERIOD_ms (ms). Chuyển thành ticks (TICK_MS).
 * Trả về TaskID (NO_TASK_ID nếu thêm thất bại).
 */
uint32_t SCH_Add_Task(void (* pFunction)(), uint32_t DELAY_ms, uint32_t PERIOD_ms)
{
    if (pFunction == 0) return NO_TASK_ID;

    uint32_t DELAY_ticks = (DELAY_ms + (TICK_MS-1)) / TICK_MS;   // ceil -> an toàn
    uint32_t PERIOD_ticks = (PERIOD_ms + (TICK_MS-1)) / TICK_MS;

    uint8_t newIndex = 0;
    uint32_t sumDelay = 0;
    uint32_t i;

    // Find insertion point in delta-list
    for (newIndex = 0; newIndex < SCH_MAX_TASKS; newIndex++)
    {
        // empty slot
        if (SCH_tasks_G[newIndex].pTask == 0)
        {
            // place at end using remaining DELAY
            SCH_tasks_G[newIndex].pTask = pFunction;
            SCH_tasks_G[newIndex].Delay = (DELAY_ticks >= sumDelay) ? (DELAY_ticks - sumDelay) : 0U;
            SCH_tasks_G[newIndex].Period = PERIOD_ticks;
            SCH_tasks_G[newIndex].RunMe = (SCH_tasks_G[newIndex].Delay == 0) ? 1 : 0;
            SCH_tasks_G[newIndex].TaskID = Get_New_Task_ID();
            return SCH_tasks_G[newIndex].TaskID;
        }

        sumDelay += SCH_tasks_G[newIndex].Delay;
        if (sumDelay > DELAY_ticks)
        {
            // insert BEFORE newIndex
            uint32_t prevDelay = SCH_tasks_G[newIndex].Delay;
            uint32_t newDelay = DELAY_ticks - (sumDelay - SCH_tasks_G[newIndex].Delay);

            // shift right to make space
            for (i = SCH_MAX_TASKS - 1; i > newIndex; i--)
            {
                SCH_tasks_G[i] = SCH_tasks_G[i - 1];
            }

            // place new task
            SCH_tasks_G[newIndex].pTask = pFunction;
            SCH_tasks_G[newIndex].Delay = newDelay;
            SCH_tasks_G[newIndex].Period = PERIOD_ticks;
            SCH_tasks_G[newIndex].RunMe = (newDelay == 0) ? 1 : 0;
            SCH_tasks_G[newIndex].TaskID = Get_New_Task_ID();

            // adjust the next slot delay (it was prevDelay, reduce by newDelay)
            SCH_tasks_G[newIndex + 1].Delay = prevDelay - newDelay;

            return SCH_tasks_G[newIndex].TaskID;
        }
    }

    // No space
    return NO_TASK_ID;
}

/*
 * SCH_Delete_Task by TaskID
 * Returns 1 if deleted, 0 otherwise
 */
uint8_t SCH_Delete_Task(uint32_t taskID)
{
    if (taskID == NO_TASK_ID) return 0;

    uint8_t i, j;
    for (i = 0; i < SCH_MAX_TASKS; i++)
    {
        if (SCH_tasks_G[i].TaskID == taskID)
        {
            // If not last, add its delay to next
            if ((i < SCH_MAX_TASKS - 1) && (SCH_tasks_G[i + 1].pTask != 0))
            {
                SCH_tasks_G[i + 1].Delay += SCH_tasks_G[i].Delay;
            }
            // shift left
            for (j = i; j < SCH_MAX_TASKS - 1; j++)
            {
                SCH_tasks_G[j] = SCH_tasks_G[j + 1];
            }
            // clear last
            SCH_tasks_G[SCH_MAX_TASKS - 1].pTask = 0;
            SCH_tasks_G[SCH_MAX_TASKS - 1].Delay = 0;
            SCH_tasks_G[SCH_MAX_TASKS - 1].Period = 0;
            SCH_tasks_G[SCH_MAX_TASKS - 1].RunMe = 0;
            SCH_tasks_G[SCH_MAX_TASKS - 1].TaskID = 0;
            return 1;
        }
    }
    return 0;
}

/*
 * SCH_Dispatch_Tasks: ĐẶT CỜ ~ Timer_Flag
 * - thực thi tất cả task có RunMe>0 ở đầu danh sách (cần lặp vì có thể nhiều tasks cùng thời điểm)
 * - nếu task periodic -> re-add với PERIOD
 */
void SCH_Dispatch_Tasks(void)
{
    /* Xử lý tất cả task đầu danh sách có RunMe > 0 (có thể nhiều task cùng lúc) */
    while (SCH_tasks_G[0].pTask != 0 && SCH_tasks_G[0].RunMe > 0)
    {
        // copy head task to temp (useful because we will delete head)
        sTask temp = SCH_tasks_G[0];

        // reset RunMe (we consume it)
        SCH_tasks_G[0].RunMe = 0;

        // remember pointer to function to call
        void (*pf)(void) = temp.pTask;

        // remember period in ticks
        uint32_t period_ticks = temp.Period;

        // remember task id before deleting
        uint32_t taskID = temp.TaskID;

        // delete head (shifts list)
        SCH_Delete_Task(taskID);

        // execute task (outside of any protected area)
        if (pf) pf();

        // if periodic -> re-add with delay = period (convert ticks->ms)
        if (period_ticks != 0)
        {
            uint32_t period_ms = period_ticks * TICK_MS;
            SCH_Add_Task(pf, period_ms, period_ms);
        }
    }
}



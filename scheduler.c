#include "scheduler.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "msg.h"

static const char *SCHED_NAMES[] = { "FIFO", "RR", NULL };
static sched_algo_en sched_algo = SCHED_FIFO;

int set_sched_algo(const char *name) {
    for (int i = 0; SCHED_NAMES[i] != NULL; i++) {
        if (strcasecmp(SCHED_NAMES[i], name) == 0) {
            sched_algo = (sched_algo_en) i;
            return sched_algo;
        }
    }
    return -1;
}

const char *get_sched_algo_str(void) {
    return SCHED_NAMES[sched_algo];
}

/** Send DONE to the application and move the finished burst to the command queue. */
void finish_burst(uint32_t current_time_ms, queue_t *cq, pcb_t *task) {
    msg_t msg = {
        .pid = task->pid,
        .request = PROCESS_REQUEST_DONE,
        .time_ms = current_time_ms
    };
    if (write(task->sockfd, &msg, sizeof(msg_t)) != sizeof(msg_t)) {
        perror("write");
    }
    enqueue_pcb(cq, task);
}

/* FIFO termina o burst; RR devolve à fila READY ao fim de 500 ms. */
static int schedule_step(uint32_t now, queue_t *rq, queue_t *cq, pcb_t **cpu, int rr) {
    if (*cpu) {
        pcb_t *task = *cpu;
        uint32_t remaining = task->time_ms - task->ellapsed_time_ms;
        task->ellapsed_time_ms += remaining < TICKS_MS ? remaining : TICKS_MS;
        task->slice_used_ms += TICKS_MS;
        if (task->ellapsed_time_ms >= task->time_ms) {
            printf("[SCHED %s] DONE pid=%d at=%u cpu=%u\n", get_sched_algo_str(), task->pid, now, task->ellapsed_time_ms);
            finish_burst(now, cq, task);
            *cpu = NULL;
        } else if (rr && task->slice_used_ms >= TIME_SLICE_MS) {
            printf("[SCHED RR] PREEMPT pid=%d at=%u remaining=%u\n", task->pid, now, task->time_ms - task->ellapsed_time_ms);
            enqueue_pcb(rq, task);
            *cpu = NULL;
        }
    }
    if (!*cpu) {
        *cpu = dequeue_pcb(rq);
        if (*cpu) {
            (*cpu)->slice_start_ms = now;
            (*cpu)->slice_used_ms = 0;
            printf("[SCHED %s] DISPATCH pid=%d at=%u remaining=%u\n", get_sched_algo_str(), (*cpu)->pid, now, (*cpu)->time_ms - (*cpu)->ellapsed_time_ms);
            return 1;
        }
    }
    return 0;
}

int scheduler(uint32_t now, queue_t *rq, queue_t *cq, pcb_t **cpu) {
    return schedule_step(now, rq, cq, cpu, sched_algo == SCHED_RR);
}

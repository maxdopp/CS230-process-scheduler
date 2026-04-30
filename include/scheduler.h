#ifndef __SCHEDULER_H
#define __SCHEDULER_H

#define NUM_CORES 3
#define IDLE 0
#define BUSY 1

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <time.h>
#include <errno.h>
#include <signal.h>
#include <sys/wait.h>

void no_interrupt_sleep(int sec);
int find_idle_core(char *core_status);
char *create_task_message(int task_id, int max_number_bits);
int digit_count(int n);
void signal_handler(int signo, siginfo_t *info, void *context);

#endif

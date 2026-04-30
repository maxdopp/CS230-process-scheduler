#include "../include/scheduler.h"

volatile sig_atomic_t msg_num_core[NUM_CORES] = {0};

int main(int argc, char **argv){
  if(argc < 3){
    printf("Too few arguments.\n");
    exit(1);
  }
  const int num_tasks = atoi(argv[1]);
  if(num_tasks <= 0){
    printf("Invalid number of tasks.\n");
    exit(1);
  }
  const int bits_per_task = atoi(argv[2]);
  if(bits_per_task <= 0){
    printf("Invalid bits per task.\n");
    exit(1);
  }
  
  //used for output logs
  int core_results[NUM_CORES][num_tasks];
  int core_index[NUM_CORES] = {0};

  pid_t core_pids[NUM_CORES];

  int main_to_core[NUM_CORES][2];
  int core_to_main[NUM_CORES][2];

  char core_status[NUM_CORES];

  struct sigaction act = {0};
  act.sa_sigaction = &signal_handler;
  act.sa_flags = SA_SIGINFO;

  if(sigaction(SIGRTMIN, &act, NULL) == -1) {
    perror("sigaction");
    exit(EXIT_FAILURE);
  }else{
    printf("SIGRTMIN registered.\n");
  }
  //create pipes before forking to avoid shared file descriptors
  for(int i = 0; i < NUM_CORES; i++){
    if(pipe(main_to_core[i]) < 0){
      printf("Pipe from main to core %d failed\n", i+1);
      exit(1);
    }
    if(pipe(core_to_main[i]) < 0){
      printf("Pipe from core %d to main failed\n", i+1);
      exit(1);
    }
    printf("Pipes between main and core %d created.\n", i+1);
  }

  for(int i = 0; i < NUM_CORES; i++){
    pid_t pid = fork();

    if(pid < 0){
      printf("Fork failed\n");
      exit(1);
    }

    core_status[i] = IDLE;
    msg_num_core[i] = 0;

    if(pid == 0){//child process
      close(main_to_core[i][1]);
      close(core_to_main[i][0]);
      printf("Core%d closed write end of main_to_core%d and read and of core%d_to_main.\n", i+1, i+1, i+1);
      for(int j = 0; j < i; j++){
        close(main_to_core[j][0]);
        close(main_to_core[j][1]);
        close(core_to_main[j][0]);
        close(core_to_main[j][1]);
      }
      printf("Core%d closed all other pipes inherited from main.\n", i+1);
      //Read from pipe until reaches EOF then exit
      int max_len = digit_count(num_tasks) + digit_count(bits_per_task) + 2;
      char *buffer = (char*)malloc(sizeof(char) * max_len);
      int task_id, n;
      while(read(main_to_core[i][0], buffer, max_len) > 0){
        no_interrupt_sleep(1);
        sscanf(buffer, "%d_%d", &task_id, &n);
        task_id &= (1U << n) - 1;
        write(core_to_main[i][1], &task_id, sizeof(task_id));
        union sigval val;
        val.sival_int = i;
        sigqueue(getppid(), SIGRTMIN, val);
        printf("Core%d performed task, wrote result to core%d_to_main pipe, and signaled main process.\n", i+1, i+1);
      }
      free(buffer);
      close(main_to_core[i][0]);
      close(core_to_main[i][1]);
      printf("Core%d freed allocated memory, closed all remaining pipe ends, and will now exit.\n", i+1);
      exit(0);
    }
    //parent process
    printf("Created core %d with pid=%d.\n", i+1, pid);
    core_pids[i] = pid;
    close(main_to_core[i][0]);
    close(core_to_main[i][1]);
    printf("Main closed read end of main_to_core%d and write end of core%d_to_main.\n", i+1, i+1);
  }
  //Only parent process reaches below code
  int tasks_completed = 0;
  int task_count = 0;
  int running_tasks = 0;

  while(tasks_completed < num_tasks){
    if(task_count < num_tasks && running_tasks < NUM_CORES){
      //dispatch new task
      int core = find_idle_core(core_status);
      if(core >= 0){
        core_status[core] = BUSY;
        char *message = create_task_message(task_count, bits_per_task);
        write(main_to_core[core][1], message, strlen(message)+1);
        printf("Main assigned task %d to core%d as %s.\n", task_count, core+1, message);
        free(message);
        task_count++;
        running_tasks++;
      }
    }
    //wait for an idle core
    for(int i = 0; i < NUM_CORES; i++){
      if(core_status[i] == BUSY && msg_num_core[i] == 1){
        int result;
        if(read(core_to_main[i][0], &result, sizeof(result)) == sizeof(result)){
          core_status[i] = IDLE;
          msg_num_core[i] = 0;
          tasks_completed++;
          running_tasks--;
          core_results[i][core_index[i]++] = result;
          printf("Core%d completed a task. Result: %d\n", i+1, result);
        }
      }
    }
  }
  //close pipes and reap children
  for(int i = 0; i < NUM_CORES; i++){
    close(main_to_core[i][1]);
    close(core_to_main[i][0]);
  }
  printf("Main closed all remaining pipe ends.\n");

  for(int i = 0; i < NUM_CORES; i++){
    int status;
    pid_t pid = waitpid(core_pids[i], &status, 0);
    if(pid > 0){
      printf("Reaped core%d with status %d\n", i+1, WEXITSTATUS(status));
    }
  }

  printf("Task Distribution:\n");
  for(int i = 0; i < NUM_CORES; i++){
    printf("Core %d: ", i+1);
    for(int j = 0; j < core_index[i]; j++){
      printf("%d", core_results[i][j]);
      if(j < core_index[i] - 1) printf(", ");
    }
    printf("\n");
  }

  return 0;
}

void no_interrupt_sleep(int sec){
    // * advanced sleep which will not be interfered by signals
    struct timespec req, rem;

    req.tv_sec = sec;  // The time to sleep in seconds
    req.tv_nsec = 0; // Additional time to sleep in nanoseconds

    while(nanosleep(&req, &rem) == -1){
        if(errno == EINTR) req = rem;
    }
}

int find_idle_core(char *core_status){
  for(int i = 0; i < NUM_CORES; i++){
    if(core_status[i] == IDLE){
      return i;
    }
  }
  return -1;
}

int digit_count(int n){
  if(n == 0){
    return 0;
  }
  int count = 0;
  while(n > 0){
    n /= 10;
    count++;
  }
  return count;
}

char *create_task_message(int task_id, int max_number_bits){
  int n = rand() % max_number_bits + 1;
  int len = digit_count(task_id) + digit_count(n) + 1;
  char *output = (char *)malloc(sizeof(char) * (len+1));
  sprintf(output, "%d_%d", task_id, n);
  return output;
}

void signal_handler(int signo, siginfo_t *info, void *context){
  int core = info->si_value.sival_int;
  msg_num_core[core] = 1;
}

CS230 Project 4, Simulated Parallel Processing

This purpose of this project is to simulate parallel processing across multiple cores.

Usage: ./proc_comm_app num_tasks bits_per_task

The main chunk of code is located in src/scheduler.c with a single header file.
include/scheduler.h defines constants for the number of cores to be created,
and what value idle and busy cores should be defined as,
as well as creates function prototypes and includes necessary libraries.

This program takes in 2 command line arguments, exiting if there aren't enough
or if either one is invalid. It then creates necessary arrays scaled to the
number of cores to store all pipe file descriptors, core statuses, core pids,
and finally results each core produced for output logs.

SIGRTMIN is then registered to the main process with sigaction, allowing all
of its children to send it signals upon completing their tasks.

Next all of the pipes are created for every core before entering the main
loop where child processes are created. This is because calling pipe in the
same loop as calling fork led to pipes sharing the same file descriptors.

The program then enters into the main loop for all of the cores to be created,
first forking the main program, checking if the fork was successful, and
setting the corresponding core status and signal message values of the current 
iteration to their idle values. Then the program flow forks depending on the
value returned by fork.

Children (pid = 0):
  -Closes unused read/write ends of pipes as well as all previous pipe ends
  inherited by the parent process after the fork.
  -Loops over reading from corresponding main_to_core pipe until EOF is read.
  -For each successful read, the program is stalled for 1 second and the data is
  processed and written to the corresponding core_to_main pipe. Then the core
  sends a signal to the main process using sigqueue, which allows it to also
  send its correct index in the signal message array.
  -After reading EOF, the child process cleans up by freeing memory and closing 
  all remaining pipe ends.

Parent (pid > 0):
  -For each core, the parent closes all unused pipe ends and sets the corresponding
  value in the core_pids array to the pid returned by fork for later use.
  -The first loop is then exited before entering the task assignment loop.
  -The main process iterates through this loop until the number of tasks completed 
  is equal to the total number of tasks. It keeps track of tasks completed, total
  tasks assigned, and running tasks.
  -If the number of tasks assigned is less than the total number of tasks and the
  amount of running tasks is less than the core count, the main process finds the
  first idle core, generates a message, and writes it to the corresponding pipe.
  -Otherwise the program will iterate through the cores, checking if any of them
  have sent a signal saying that they're done with their task. If such a core exists,
  the result will be read from the correct pipe, and the core will be reset to
  idle status.

After every task has been completed, the main process cleans up by closing all of
its remaining pipe ends, reaping all cores using waitpid with every child pid,
and finally printing the final task distribution across the cores.

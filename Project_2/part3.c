#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <signal.h>
#include <fcntl.h>
#include <dirent.h>
#include "string_parser.h"

void usage_error()
{
    printf("usage error!\nCorrect usage: part3 -f <input_file>");
}

volatile sig_atomic_t time_expired = 0;
int current_child = 0;
int alive[4096];
pid_t child_pids[4096];
int child_num = 0;


void alarm_handler(int signum)
{
    time_expired = 1;
}


int next_child()
{
    for (int i = 1; i <= child_num; i++)
    {
        int j = (current_child + i) % child_num;
        if (alive[j]) return j;
    }
    return -1;
}


int main(int argc, char const *argv[])
{
    if(argc == 3)
    {
        if (strcmp(argv[1], "-f") == 0) //File Mode behavior
        {
            sigset_t set;
            int sig;
            sigemptyset(&set);
            sigaddset(&set, SIGUSR1);
            if (sigprocmask(SIG_BLOCK, &set, NULL) < 0) { exit(1); }
            //pid_t child_pids[4096];
            //int child_num = 0;
            pid_t leader = 0;




            FILE *input;
            input = fopen (argv[2], "r");
            if (input == NULL)
            {
                printf("no such file exists\n");
            }
            size_t len = 512;
	        char* line_buf = malloc (len);
        	//loop until the file is over
        	while (getline(&line_buf, &len, input) != -1)
        	{
                command_line large_token_buffer;
                command_line small_token_buffer;
                large_token_buffer = str_filler (line_buf, ";");
                for (int i = 0; large_token_buffer.command_list[i] != NULL; i++)
                {
		            //tokenize large buffer
                    //smaller token is seperated by " "(space bar)
                    small_token_buffer = str_filler (large_token_buffer.command_list[i], " ");


                    pid_t pid = fork();
                    if (pid < 0) { printf("fork() failed\n"); exit(1); }
                    else if (pid == 0) //child process
                    {
                        if (leader == 0)
                        {
                            setpgid(0, 0);
                        }
                        else
                        {
                            setpgid(0, leader);
                        }
                        if (sigwait(&set, &sig) == 0)
                        {
                            execvp(small_token_buffer.command_list[0], small_token_buffer.command_list);
                            printf("execvp failed\n");
                            exit(EXIT_FAILURE);   
                        }
                    }
                    else
                    {
                        child_pids[child_num] = pid;
                        child_num++;
                        if (leader == 0)
                        {
                            leader = pid;
                            setpgid(pid, pid);
                        }
                        else
                        {
                            setpgid(pid, leader);
                        }
                    }
                    //free smaller tokens and reset variable
                    free_command_line(&small_token_buffer);
                    memset (&small_token_buffer, 0, 0);
                }
                //free smaller tokens and reset variable
                free_command_line (&large_token_buffer);
                memset (&large_token_buffer, 0, 0);
        	}
        	fclose(input);
        	//free line buffer
        	free (line_buf); 

            signal(SIGALRM, alarm_handler);
            killpg(leader, SIGSTOP);
            killpg(leader, SIGUSR1);

            int i;
            for (i = 0; i < child_num; i++) alive[i] = 1;
            printf("executing pid %d\n", child_pids[current_child]);
            kill(child_pids[current_child], SIGCONT);
            alarm(2);

            while (1)
            {
                int status;
                pid_t w = waitpid(-1, &status, WNOHANG);

                if (w > 0)
                {
                    for (i = 0; i < child_num; i++)
                    {
                        if (child_pids[i] == w)
                        {
                            alive[i] = 0;
                            break;
                        }
                    }
                }

                int count_alive = 0;
                for (i = 0; i < child_num; i++) count_alive += alive[i];
                if (count_alive == 0) exit(0);

                if (time_expired)
                {
                    time_expired = 0;
                    if(alive[current_child])
                    {
                        kill(child_pids[current_child], SIGSTOP);
                    }

                    int next = next_child();
                    if (next < 0) exit(0);
                    current_child = next;
                    printf("executing pid %d\n", child_pids[current_child]);
                    kill(child_pids[current_child], SIGCONT);

                    alarm(2);
                }
            }
        }
        else { usage_error(); }
    }
    else { usage_error(); }
}
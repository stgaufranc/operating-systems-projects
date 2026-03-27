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
    printf("usage error!\nCorrect usage: part4 -f <input_file>");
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

long get_running_time(pid_t pid) //time in ms
{
    char path[64];
    sprintf(path, "/proc/%d/stat", pid);

    FILE *f = fopen(path, "r");
    if (!f) return -1;

    int i;
    long utime, stime;
    char comm[256], state;

    fscanf(f, "%*d %*s %*c");  //skip pid, comm, state

    //skip fields 4–13
    for (i = 0; i < 10; i++)
    {
        fscanf(f, "%*s");
    }

    //read utime (14) and stime (15)
    fscanf(f, "%ld %ld", &utime, &stime);

    fclose(f);

    long ticks = utime + stime;
    long ticks_per_sec = sysconf(_SC_CLK_TCK);

    return (ticks * 1000) / ticks_per_sec;
}

int get_process_name(pid_t pid, char *buf, size_t size)
{
    char path[64];
    snprintf(path, sizeof(path), "/proc/%d/comm", pid);

    FILE *f = fopen(path, "r");
    if (!f) return -1;

    if (!fgets(buf, size, f)) {
        fclose(f);
        return -1;
    }

    //Remove trailing newline, if present
    size_t len = 0;
    while (buf[len] != '\0') len++;
    if (len > 0 && buf[len-1] == '\n') buf[len-1] = '\0';

    fclose(f);
    return 0;
}

long get_memory_kb(pid_t pid) {
    char path[64], line[256];
    sprintf(path, "/proc/%d/status", pid);

    FILE *f = fopen(path, "r");
    if (!f) return -1;

    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "VmRSS:", 6) == 0) {
            long kb;
            sscanf(line, "VmRSS: %ld kB", &kb);
            fclose(f);
            return kb; //memory in kilobytes
        }
    }

    fclose(f);
    return -1; //VmRSS not found
}

int get_io_bytes(pid_t pid, long *read_bytes, long *write_bytes)
{
    char path[64], line[256];
    sprintf(path, "/proc/%d/io", pid);

    FILE *f = fopen(path, "r");
    if (!f) return -1;

    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "rchar: %ld", read_bytes) == 1) continue;
        if (sscanf(line, "wchar: %ld", write_bytes) == 1) continue;
    }

    fclose(f);
    return 0;
}


void print_process_data(pid_t pid)
{
    printf("data for pid %d:\n", pid);
    char name[256];
    get_process_name(pid, name, 256);
    printf("process name: %s\n", name);
    printf("running time in ms: %ld\n", get_running_time(pid));
    printf("RAM used in kilobytes: %ld\n", get_memory_kb(pid));
    long read_bytes, write_bytes;
    get_io_bytes(pid, &read_bytes, &write_bytes);
    printf("bytes read by process: %ld\n", read_bytes);
    printf("bytes written by process: %ld\n", write_bytes);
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
                    if (alive[current_child])
                    {
                        kill(child_pids[current_child], SIGSTOP);
                    }

                    int next = next_child();
                    if (next < 0) exit(0);
                    current_child = next;
                    printf("----------------------------------------\n");
                    for (i = 0; i < child_num; i++)
                    {
                        if (alive[i])
                        {
                            print_process_data(child_pids[i]);
                            printf("\n");
                        }
                    }
                    printf("----------------------------------------\n");
                    kill(child_pids[current_child], SIGCONT);

                    alarm(2);
                }
            }
        }
        else { usage_error(); }
    }
    else { usage_error(); }
}
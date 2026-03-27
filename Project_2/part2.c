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
    printf("usage error!\nCorrect usage: part2 -f <input_file>");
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
                        //setpgid(0, getppid());
                        if (sigwait(&set, &sig) == 0)
                        {
                            execvp(small_token_buffer.command_list[0], small_token_buffer.command_list);
                            printf("execvp failed\n");
                            exit(EXIT_FAILURE);   
                        }
                    }
                    else if (leader == 0)
                    {
                        leader = pid;
                        setpgid(pid, pid);
                    }
                    else
                    {
                        setpgid(pid, leader);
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

            sleep(2);
            printf("sending SIGUSR1 to all children\n");
            killpg(leader, SIGUSR1);
            sleep(2);
            printf("sending SIGSTOP to all children\n");
            killpg(leader, SIGSTOP);
            sleep(2);
            printf("sending SIGCONT to all children\n");
            killpg(leader, SIGCONT);
            pid_t wpid;
            int status;
            while ((wpid = wait(&status)) > 0) { }
            printf("all children finished\n");
            exit(0);
        }
        else { usage_error(); }
    }
    else { usage_error(); }
}
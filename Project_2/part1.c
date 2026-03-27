#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <dirent.h>
#include "string_parser.h"

void usage_error()
{
    printf("usage error!\nCorrect usage: part1 -f <input_file>");
}


void process_line(char* line)
{
    command_line large_token_buffer;
    command_line small_token_buffer;
    large_token_buffer = str_filler (line, ";");
    for (int i = 0; large_token_buffer.command_list[i] != NULL; i++)
    {
		//tokenize large buffer
        //smaller token is seperated by " "(space bar)
        small_token_buffer = str_filler (large_token_buffer.command_list[i], " ");


        pid_t pid = fork();
        if (pid < 0) { printf("fork() failed\n"); }
        else if (pid == 0) //child process
        {
            execvp(small_token_buffer.command_list[0], small_token_buffer.command_list);
            printf("execvp failed\n");
            exit(EXIT_FAILURE);
        }
        //free smaller tokens and reset variable
        free_command_line(&small_token_buffer);
        memset (&small_token_buffer, 0, 0);
    }
    //free smaller tokens and reset variable
    free_command_line (&large_token_buffer);
    memset (&large_token_buffer, 0, 0);
}


int main(int argc, char const *argv[])
{
    if(argc == 3)
    {
        if (strcmp(argv[1], "-f") == 0) //File Mode behavior
        {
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
	        	process_line(line_buf);
        	}
        	fclose(input);
        	//free line buffer
        	free (line_buf); 

            pid_t wpid;
            int status;
            while ((wpid = wait(&status)) > 0) { }
            exit(0);
        }
        else { usage_error(); }
    }
    else { usage_error(); }
}
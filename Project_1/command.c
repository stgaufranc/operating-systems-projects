#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <dirent.h>
#include "string_parser.h"
#include "command.h"

#define _GNU_SOURCE

int OUTPUT_FILE_PATH = STDOUT_FILENO;
int MAX_PATH_LEN = 4096;

void usage_error()
{
    char message[] = "Incorrect Usage\nFor interactive mode: ./pseudo-shell\nFor file mode: ./pseudo-shell -f <filename>\n";
    write(OUTPUT_FILE_PATH, message, strlen(message));
}

void invalid_command_error(char *command)
{
    char message[] = "Error! Unrecognized command: ";
    write(OUTPUT_FILE_PATH, message, strlen(message));
    write(OUTPUT_FILE_PATH, command, strlen(command));
    write(OUTPUT_FILE_PATH, "\n", 1);
}

void unsupported_parameters_error(char *command)
{
    char message[] = "Error! Unsupported parameters for command: ";
    write(OUTPUT_FILE_PATH, message, strlen(message));
    write(OUTPUT_FILE_PATH, command, strlen(command));
    write(OUTPUT_FILE_PATH, "\n", 1);
}

void no_file_error()
{
    char message[] = "Error! No such file/directory exists\n";
}

void listDir() /*for the ls command*/
{
    char current_dir[MAX_PATH_LEN];
    getcwd(current_dir, sizeof(current_dir));
    DIR *dirp= opendir(current_dir);
    if (dirp == NULL)
    {
        no_file_error();
    }
    else
    {
        struct dirent *dp;
        dp = readdir(dirp);
        while(dp != NULL)
        {
            write(OUTPUT_FILE_PATH, dp->d_name, strlen(dp->d_name));
            write(OUTPUT_FILE_PATH, " ", 1);
            dp = readdir(dirp);

        }
        write(OUTPUT_FILE_PATH, "\n", 1);
        closedir(dirp);
    }
}

void showCurrentDir() /*for the pwd command*/
{
    char current_dir[MAX_PATH_LEN];
    getcwd(current_dir, sizeof(current_dir));
    write(OUTPUT_FILE_PATH, current_dir, strlen(current_dir));
    write(OUTPUT_FILE_PATH, "\n", 1);
}


void makeDir(char *dirName) /*for the mkdir command*/
{
    mkdir(dirName, 0777);
}

void changeDir(char *dirName) /*for the cd command*/
{
    chdir(dirName);
}

void copyFile(char *sourcePath, char *destinationPath) /*for the cp command*/
{
    int source = open(sourcePath, O_RDONLY);
    if (source == -1)
    {
        no_file_error();
    }
    else
    {
        struct stat dstStat;
        int isDir = (stat(destinationPath, &dstStat) == 0 && S_ISDIR(dstStat.st_mode));

        // Build final destination path
        char finalDest[MAX_PATH_LEN];
        if (isDir)
        {
            char *base = strrchr(sourcePath, '/');
            base = base ? base + 1 : sourcePath;

            snprintf(finalDest, sizeof(finalDest), "%s/%s", destinationPath, base);
        }
        else
        {
            strncpy(finalDest, destinationPath, sizeof(finalDest));
        }
        
        int dest = open(finalDest, O_CREAT | O_WRONLY | O_TRUNC, 0644);
        if (dest == -1)
        {
            close(source);
            return;
        }
        struct stat st;
        fstat(source, &st);
        off_t file_size = st.st_size;
        char *buffer = (char *)malloc(file_size);
        read(source, buffer, file_size);
        write(dest, buffer, file_size);
        free(buffer);
        close(dest);
    }
    close(source);
}

void moveFile(char *sourcePath, char *destinationPath) /*for the mv command*/
{
    int fd = open(sourcePath, O_RDONLY);
    if (fd != -1)
    {
        close(fd);
        copyFile(sourcePath, destinationPath);
        deleteFile(sourcePath);
    }
    else
    {
        no_file_error();
    }
}

void deleteFile(char *filename) /*for the rm command*/
{
    remove(filename);
}

void displayFile(char *filename) /*for the cat command*/
{
    int fd = open(filename, O_RDONLY);
    struct stat st;
    if (fstat(fd, &st)==-1)
    {
        no_file_error();
    }
    else
    {
        off_t file_size = st.st_size;
        char *buffer = (char *)malloc(file_size + 1);
        read(fd, buffer, file_size);
        buffer[file_size] = '\n';
        write(OUTPUT_FILE_PATH, buffer, file_size + 1);
        free(buffer);
    }
    close(fd);
}

typedef struct {
    char *command_name;
    int args;
    void (*ptr)();
} Command;

void process_line(char* line)
{
    Command commands[] = {
        {"ls", 1, listDir},
        {"pwd", 1, showCurrentDir},
        {"mkdir", 2, makeDir},
        {"cd", 2, changeDir},
        {"cp", 3, copyFile},
        {"mv", 3, moveFile},
        {"rm", 2, deleteFile},
        {"cat", 2, displayFile}
    };

    command_line large_token_buffer;
    command_line small_token_buffer;
    large_token_buffer = str_filler (line, ";");
    for (int i = 0; large_token_buffer.command_list[i] != NULL; i++)
    {


		//tokenize large buffer
        //smaller token is seperated by " "(space bar)
        small_token_buffer = str_filler (large_token_buffer.command_list[i], " ");

        //check for matching command and arg count
        int found = 0;
        for (int j = 0; j < (sizeof(commands) / sizeof(commands[0])); j++)
        {
            if (strcmp(small_token_buffer.command_list[0], commands[j].command_name) == 0)
            {
                found = 1;
                if (small_token_buffer.num_token == commands[j].args)
                {
                    //TODO find better way to have dynamic arg count than hard coding
                    if (commands[j].args == 1) {commands[j].ptr(); }
                    else if (commands[j].args == 2) {commands[j].ptr(small_token_buffer.command_list[1]); }
                    else if (commands[j].args == 3) {commands[j].ptr(small_token_buffer.command_list[1], small_token_buffer.command_list[2]); }
                }
                else { unsupported_parameters_error(small_token_buffer.command_list[0]); }
            }
        }
        if (found == 0) {invalid_command_error(small_token_buffer.command_list[0]); }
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

    
    if (argc == 1) //Interactive mode behavior
    {
        OUTPUT_FILE_PATH = STDOUT_FILENO;
        char buffer[4096];
        write(STDOUT_FILENO, ">>> ", 4);
        ssize_t bytes_read = read(STDIN_FILENO, buffer, sizeof(buffer) - 1);
        buffer[bytes_read] = '\0';
        while (strcmp("exit\n", buffer) != 0)
        {
            process_line(buffer);
            write(STDOUT_FILENO, ">>> ", 4);
            bytes_read = read(STDIN_FILENO, buffer, sizeof(buffer) - 1);
            buffer[bytes_read] = '\0';
        }
    }
    else if (argc == 3)
    {
        if (strcmp(argv[1], "-f") == 0) //File Mode behavior
        {
            OUTPUT_FILE_PATH = open("output.txt", O_CREAT | O_WRONLY | O_TRUNC, 0644);
            FILE *input;
            input = fopen (argv[2], "r");
            size_t len = 128;
	        char* line_buf = malloc (len);
        	//loop until the file is over
        	while (getline(&line_buf, &len, input) != -1)
        	{
	        	process_line(line_buf);
        	}
        	fclose(input);
            close(OUTPUT_FILE_PATH);
        	//free line buffer
        	free (line_buf); 
        }
        else { usage_error(); }
    }
    else { usage_error(); }

}
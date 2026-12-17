#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>

#define WELCOME_MESSAGE "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
#define EXIT_PROMPT_FORMAT "enseash [exit:%d|%d ms] %% "
#define SIGNAL_PROMPT_FORMAT "enseash [sign:%d|%d ms] %% "
#define EXIT_COMMAND "exit"
#define GOODBYE_MESSAGE "Bye bye...\n"
#define NEWLINE "\n"
#define MAX_COMMAND_LENGTH 1024
#define MAX_ARGUMENTS 64
#define ARGUMENT_DELIMITERS " "

#define ERROR -1
#define CHILD_PROCESS 0
#define NO_WAIT_OPTIONS 0
#define READ_EOF 0
#define SUCCESS 0

#define MS_PER_SEC 1000
#define NS_PER_MS 1000000
#define INPUT_REDIRECTION "<"
#define OUTPUT_REDIRECTION ">"
#define PIPE_OPERATOR "|"
#define OUTPUT_FILE_MODE (S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH)

/* Write directly to stdout to avoid mixing stdio buffering with read/write. */
void write_string(char* str) {
    write(STDOUT_FILENO, str, strlen(str));
}

/* Display the exit status or signal and the command duration. */
void display_prompt(int status, int elapsed_time_ms) {
    char prompt_buffer[MAX_COMMAND_LENGTH];

    if (WIFEXITED(status)) {
        snprintf(
            prompt_buffer,
            sizeof(prompt_buffer),
            EXIT_PROMPT_FORMAT,
            WEXITSTATUS(status),
            elapsed_time_ms
        );
    }
    else if (WIFSIGNALED(status)) {
        snprintf(
            prompt_buffer,
            sizeof(prompt_buffer),
            SIGNAL_PROMPT_FORMAT,
            WTERMSIG(status),
            elapsed_time_ms
        );
    }
    else {
        snprintf(prompt_buffer, sizeof(prompt_buffer), "%s", PROMPT);
    }

    write_string(prompt_buffer);
}

/* Read one command line and convert it to a NUL-terminated string. */
ssize_t read_command(char* buffer) {
    ssize_t bytes_read = read(STDIN_FILENO, buffer, MAX_COMMAND_LENGTH - 1);

    if (bytes_read == ERROR) {
        perror("read");
        exit(EXIT_FAILURE);
    }

    buffer[bytes_read] = '\0';
    if (bytes_read > 0 && buffer[bytes_read - 1] == '\n') {
        buffer[bytes_read - 1] = '\0';
    }

    return bytes_read;
}

/* Split the command line into a NUL-terminated argument array. */
int parse_arguments(char* buffer, char* arguments[]) {
    int argument_count = 0;
    char* argument = strtok(buffer, ARGUMENT_DELIMITERS);

    while (argument != NULL && argument_count < MAX_ARGUMENTS) {
        arguments[argument_count++] = argument;
        argument = strtok(NULL, ARGUMENT_DELIMITERS);
    }
    arguments[argument_count] = NULL;

    return argument_count;
}

/*
 * Remove < and > redirections from an argument list and return their filenames.
 * The remaining arguments are compacted in place for execvp.
 */
bool parse_redirections(char* arguments[], char** input_file, char** output_file) {
    int write_index = 0;

    /* A missing filename means the operator cannot be applied. */
    *input_file = NULL;
    *output_file = NULL;

    for (int read_index = 0; arguments[read_index] != NULL; read_index++) {
        bool is_input = strcmp(arguments[read_index], INPUT_REDIRECTION) == SUCCESS;
        bool is_output = strcmp(arguments[read_index], OUTPUT_REDIRECTION) == SUCCESS;

        if (is_input || is_output) {
            char* file_name = arguments[read_index + 1];
            if (file_name == NULL) {
                return false;
            }

            if (is_input) {
                *input_file = file_name;
            }
            else {
                *output_file = file_name;
            }

            read_index++;
        }
        else {
            /* Compact the array in place, keeping only command arguments. */
            arguments[write_index++] = arguments[read_index];
        }
    }

    /* execvp expects the argument list to end at the first NULL pointer. */
    arguments[write_index] = NULL;
    return true;
}

/* Open a file and replace the target standard descriptor with it. */
void redirect(char* file_name, int flags, int target_fd) {
    int fd = open(file_name, flags, OUTPUT_FILE_MODE);

    if (fd == ERROR) {
        perror(file_name);
        exit(EXIT_FAILURE);
    }
    if (dup2(fd, target_fd) == ERROR) {
        perror("dup2");
        close(fd);
        exit(EXIT_FAILURE);
    }

    /* dup2 has installed the file on target_fd, so the original can be closed. */
    close(fd);
}

/* Apply any file redirections after the pipe descriptors have been connected. */
void apply_file_redirections(char* input_file, char* output_file) {
    if (input_file != NULL) {
        redirect(input_file, O_RDONLY, STDIN_FILENO);
    }
    if (output_file != NULL) {
        redirect(
            output_file,
            O_WRONLY | O_CREAT | O_TRUNC,
            STDOUT_FILENO
        );
    }
}

/*
 * Run one command, or connect two commands with a pipe.
 * File redirections, when present, override the corresponding pipe endpoint.
 */
void execute_command(char* left_arguments[], char* right_arguments[],
        char* left_input_file, char* left_output_file,
        char* right_input_file, char* right_output_file,
        int* status, int* elapsed_time_ms) {
    struct timespec start, stop;
    int pipe_fd[2] = {ERROR, ERROR};
    pid_t left_pid;
    pid_t right_pid = ERROR;
    int left_status;

    clock_gettime(CLOCK_MONOTONIC, &start);

    if (right_arguments != NULL && pipe(pipe_fd) == ERROR) {
        perror("pipe");
        exit(EXIT_FAILURE);
    }

    left_pid = fork();
    if (left_pid == ERROR) {
        perror("fork");
        if (right_arguments != NULL) {
            close(pipe_fd[0]);
            close(pipe_fd[1]);
        }
        exit(EXIT_FAILURE);
    }

    if (left_pid == CHILD_PROCESS) {
        if (right_arguments != NULL) {
            if (dup2(pipe_fd[1], STDOUT_FILENO) == ERROR) {
                perror("dup2");
                exit(EXIT_FAILURE);
            }
            close(pipe_fd[0]);
            close(pipe_fd[1]);
        }

        apply_file_redirections(left_input_file, left_output_file);
        execvp(left_arguments[0], left_arguments);
        perror("execvp");
        exit(EXIT_FAILURE);
    }

    if (right_arguments != NULL) {
        right_pid = fork();
        if (right_pid == ERROR) {
            perror("fork");
            close(pipe_fd[0]);
            close(pipe_fd[1]);
            waitpid(left_pid, NULL, NO_WAIT_OPTIONS);
            exit(EXIT_FAILURE);
        }

        if (right_pid == CHILD_PROCESS) {
            if (dup2(pipe_fd[0], STDIN_FILENO) == ERROR) {
                perror("dup2");
                exit(EXIT_FAILURE);
            }
            close(pipe_fd[0]);
            close(pipe_fd[1]);

            apply_file_redirections(right_input_file, right_output_file);
            execvp(right_arguments[0], right_arguments);
            perror("execvp");
            exit(EXIT_FAILURE);
        }

        /* Closing these in the parent lets the reader observe EOF promptly. */
        close(pipe_fd[0]);
        close(pipe_fd[1]);
        waitpid(left_pid, &left_status, NO_WAIT_OPTIONS);
        waitpid(right_pid, status, NO_WAIT_OPTIONS);
    }
    else {
        waitpid(left_pid, status, NO_WAIT_OPTIONS);
    }

    clock_gettime(CLOCK_MONOTONIC, &stop);
    *elapsed_time_ms = (stop.tv_sec - start.tv_sec) * MS_PER_SEC
                     + (stop.tv_nsec - start.tv_nsec) / NS_PER_MS;
}

/* Check whether command is the exit command. */
bool is_exit_command(char* command) {
    return command != NULL
        && strncmp(command, EXIT_COMMAND, sizeof(EXIT_COMMAND)) == SUCCESS;
}

int main() {
    char buffer[MAX_COMMAND_LENGTH];
    char* arguments[MAX_ARGUMENTS + 1];
    char** right_arguments;
    char* left_input_file;
    char* left_output_file;
    char* right_input_file;
    char* right_output_file;
    char* input_file;
    char* output_file;
    int pipe_index;
    int pipe_count;
    int status;
    int elapsed_time_ms;

    write_string(WELCOME_MESSAGE);
    write_string(PROMPT);

    while (true) {
        if (read_command(buffer) == READ_EOF) {
            write_string(NEWLINE);
            break;
        }

        if (parse_arguments(buffer, arguments) == 0) {
            write_string(PROMPT);
            continue;
        }

        if (is_exit_command(arguments[0])) {
            break;
        }

        /* This version supports one pipe connecting two commands. */
        pipe_index = -1;
        pipe_count = 0;
        for (int i = 0; arguments[i] != NULL; i++) {
            if (strcmp(arguments[i], PIPE_OPERATOR) == SUCCESS) {
                if (pipe_count == 0) {
                    pipe_index = i;
                }
                pipe_count++;
            }
        }

        if (pipe_count > 1) {
            fprintf(stderr, "Error: only one pipe is supported.\n");
            write_string(PROMPT);
            continue;
        }

        right_arguments = NULL;
        if (pipe_count == 1) {
            arguments[pipe_index] = NULL;
            right_arguments = &arguments[pipe_index + 1];
        }

        /* Parse redirections separately so each command keeps its own files. */
        input_file = NULL;
        output_file = NULL;
        if (!parse_redirections(arguments, &input_file, &output_file)) {
            fprintf(stderr, "Error: redirection missing a file name.\n");
            write_string(PROMPT);
            continue;
        }
        left_input_file = input_file;
        left_output_file = output_file;

        right_input_file = NULL;
        right_output_file = NULL;
        if (right_arguments != NULL
                && !parse_redirections(
                    right_arguments,
                    &right_input_file,
                    &right_output_file
                )) {
            fprintf(stderr, "Error: redirection missing a file name.\n");
            write_string(PROMPT);
            continue;
        }

        if (arguments[0] == NULL
                || (right_arguments != NULL && right_arguments[0] == NULL)) {
            fprintf(stderr, "Error: each side of the pipe needs a command.\n");
            write_string(PROMPT);
            continue;
        }

        execute_command(
            arguments,
            right_arguments,
            left_input_file,
            left_output_file,
            right_input_file,
            right_output_file,
            &status,
            &elapsed_time_ms
        );
        display_prompt(status, elapsed_time_ms);
    }

    write_string(GOODBYE_MESSAGE);
    return EXIT_SUCCESS;
}

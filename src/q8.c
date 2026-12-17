#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <errno.h>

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

/*
 * Display a string on the terminal.
 * Input: str - string to display.
 * Output: none (writes directly to standard output).
 */
void write_string(char* str) {
    write(STDOUT_FILENO, str, strlen(str));
}

/*
 * Display the result of the last command in the shell prompt.
 * Input: status - process status returned by waitpid().
 *        elapsed_time_ms - command execution time in milliseconds.
 * Output: none (displays the formatted prompt).
 */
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

/*
 * Read one command from standard input.
 * Input: buffer - destination buffer for the command.
 * Output: number of bytes read, or 0 when EOF is reached.
 *         The command is stored in buffer as a NUL-terminated string.
 */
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

/*
 * Split the command line into separate arguments.
 * Input: buffer - command line to parse (modified by strtok()).
 *        arguments - array used to store pointers to the arguments.
 * Output: number of arguments stored in the array.
 *         The array is terminated by NULL for execvp().
 */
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
 * Extract input/output redirections and remove them from the command arguments.
 * Input: arguments - NULL-terminated command argument array.
 *        input_file - receives the filename following '<', if present.
 *        output_file - receives the filename following '>', if present.
 * Output: true if the redirections are valid, false if a filename is missing.
 *         The arguments array is modified in place and remains NULL-terminated.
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

/*
 * Open a file and connect it to a standard file descriptor.
 * Input: file_name - path of the file to open.
 *        flags - opening mode (for example O_RDONLY or O_WRONLY).
 *        target_fd - standard descriptor to replace (stdin or stdout).
 * Output: none. Exits the child process if open() or dup2() fails.
 */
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

/*
 * Apply the file redirections requested for one command.
 * Input: input_file - input filename, or NULL if there is no '<' redirection.
 *        output_file - output filename, or NULL if there is no '>' redirection.
 * Output: none. Updates stdin and/or stdout when a filename is provided.
 */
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
 * Report a missing command clearly while preserving other execution errors.
 * Input: command - name of the command that could not be executed.
 * Output: none (writes the error message to standard error).
 */

void report_exec_error(char* command) {
    if (errno == ENOENT) {
        fprintf(stderr, "enseash: %s: command not found, please check the spelling and try again.\n", command);
    }
    else {
        perror(command);
    }
}

/*
 * Execute one command or connect two commands through a pipe.
 * Input: left_arguments - arguments of the first command.
 *        right_arguments - arguments of the second command, or NULL without a pipe.
 *        left_input_file / left_output_file - redirections for the first command.
 *        right_input_file / right_output_file - redirections for the second command.
 *        status - receives the status of the last executed command.
 *        elapsed_time_ms - receives the total execution time in milliseconds.
 * Output: none. Results are returned through status and elapsed_time_ms.
 *         File redirections override the corresponding pipe endpoint.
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

    /* Create the pipe only when a second command is present. */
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
            /* Send the first command's standard output to the pipe. */
            if (dup2(pipe_fd[1], STDOUT_FILENO) == ERROR) {
                perror("dup2");
                exit(EXIT_FAILURE);
            }
            close(pipe_fd[0]);
            close(pipe_fd[1]);
        }

        apply_file_redirections(left_input_file, left_output_file);
        execvp(left_arguments[0], left_arguments);
        report_exec_error(left_arguments[0]);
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
            /* Read the second command's standard input from the pipe. */
            if (dup2(pipe_fd[0], STDIN_FILENO) == ERROR) {
                perror("dup2");
                exit(EXIT_FAILURE);
            }
            close(pipe_fd[0]);
            close(pipe_fd[1]);

            apply_file_redirections(right_input_file, right_output_file);
            execvp(right_arguments[0], right_arguments);
            report_exec_error(right_arguments[0]);
            exit(EXIT_FAILURE);
        }

        /* Closing these in the parent lets the reader observe EOF promptly. */
        close(pipe_fd[0]);
        close(pipe_fd[1]);
        /* Wait for both children; the right command provides the final status. */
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

/*
 * Check whether the entered command is the shell exit command.
 * Input: command - first command argument to check.
 * Output: true if it matches "exit", false otherwise.
 */
bool is_exit_command(char* command) {
    return command != NULL
        && strncmp(command, EXIT_COMMAND, sizeof(EXIT_COMMAND)) == SUCCESS;
}

/*
 * Main entry point of the ENSEA shell.
 * Input: none.
 * Output: EXIT_SUCCESS when the shell terminates normally.
 *         Reads commands, parses pipes/redirections and launches processes.
 */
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

        /* Locate the pipe operator to separate the two commands. */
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

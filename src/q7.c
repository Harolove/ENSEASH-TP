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
#define OUTPUT_FILE_MODE (S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH)

/*
 * Display a string directly on standard output using write().
 * Input: str - string to display.
 * Output: none (writes directly to standard output).
 */
void write_string(char* str) {
    write(STDOUT_FILENO, str, strlen(str));
}

/*
 * Display the prompt with the exit status or signal number
 * and the command execution time in milliseconds.
 * Input: status - process status returned by waitpid().
 *        elapsed_time_ms - command execution time in milliseconds.
 * Output: none (displays the formatted prompt).
 */
void display_prompt(int status, int elapsed_time_ms) {
    char prompt_buffer[MAX_COMMAND_LENGTH];

    if (WIFEXITED(status)) {
        // Display the exit code and execution time after normal termination.
        snprintf(
            prompt_buffer,
            sizeof(prompt_buffer),
            EXIT_PROMPT_FORMAT,
            WEXITSTATUS(status),
            elapsed_time_ms
        );
    }
    else if (WIFSIGNALED(status)) {
        // Display the terminating signal number and execution time.
        snprintf(
            prompt_buffer,
            sizeof(prompt_buffer),
            SIGNAL_PROMPT_FORMAT,
            WTERMSIG(status),
            elapsed_time_ms
        );
    }
    else {
        // Use the default prompt if the process status is not recognized.
        snprintf(prompt_buffer, sizeof(prompt_buffer), "%s", PROMPT);
    }

    write_string(prompt_buffer);
}

/*
 * Read a command from standard input.
 * Input: buffer - destination buffer for the command.
 * Output: number of bytes read, or 0 when EOF is reached.
 *         The trailing newline character is removed if present.
 */
ssize_t read_command(char* buffer) {
    ssize_t bytes_read = read(STDIN_FILENO, buffer, MAX_COMMAND_LENGTH);

    if (bytes_read == ERROR) {
        perror("read");
        exit(EXIT_FAILURE);
    }

    buffer[bytes_read] = '\0'; // Terminate the string with '\0'.

    if (bytes_read > 0 && buffer[bytes_read - 1] == '\n') {
        buffer[bytes_read - 1] = '\0'; // Remove the trailing newline character.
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

    // Initialize the redirection filenames.
    *input_file = NULL;
    *output_file = NULL;

    for (int read_index = 0; arguments[read_index] != NULL; read_index++) {
        bool is_input = strcmp(arguments[read_index], INPUT_REDIRECTION) == SUCCESS;
        bool is_output = strcmp(arguments[read_index], OUTPUT_REDIRECTION) == SUCCESS;

        if (is_input || is_output) {
            char* file_name = arguments[read_index + 1];

            // A redirection operator must be followed by a filename.
            if (file_name == NULL) {
                return false;
            }

            if (is_input) {
                *input_file = file_name;
            }
            else {
                *output_file = file_name;
            }

            read_index++; // Skip the filename already processed.
        }
        else {
            // Compact the array by keeping only command arguments.
            arguments[write_index++] = arguments[read_index];
        }
    }

    // Restore the NULL terminator required by execvp().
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

    // Replace the target descriptor with the opened file.
    if (dup2(fd, target_fd) == ERROR) {
        perror("dup2");
        exit(EXIT_FAILURE);
    }

    close(fd); // Close the original descriptor after duplication.
}

/*
 * Execute a command in a child process with optional file redirections.
 * Input: arguments - NULL-terminated array containing the command and its arguments.
 *        input_file - input filename, or NULL if no input redirection is used.
 *        output_file - output filename, or NULL if no output redirection is used.
 *        status - pointer to the variable receiving the process status.
 *        elapsed_time_ms - pointer to the variable receiving the execution time.
 * Output: none. The parent waits for the child process to finish.
 *         The execution time is returned in milliseconds.
 */
void execute_command(char* arguments[], char* input_file, char* output_file,
        int* status, int* elapsed_time_ms) {
    struct timespec start, stop;

    // Record the start time using a monotonic clock.
    clock_gettime(CLOCK_MONOTONIC, &start);

    pid_t pid = fork();

    if (pid == ERROR) {
        perror("fork");
        exit(EXIT_FAILURE);
    }
    else if (pid == CHILD_PROCESS) {
        // Apply redirections only to the child process.
        if (input_file != NULL) {
            redirect(input_file, O_RDONLY, STDIN_FILENO);
        }

        if (output_file != NULL) {
            // Create the output file or truncate it if it already exists.
            redirect(
                output_file,
                O_WRONLY | O_CREAT | O_TRUNC,
                STDOUT_FILENO
            );
        }

        // Replace the child process with the requested command.
        execvp(arguments[0], arguments);
        perror("execvp");
        exit(EXIT_FAILURE);
    }
    else {
        // Parent process: wait for the child process to finish.
        waitpid(pid, status, NO_WAIT_OPTIONS);

        // Record the end time after the child process terminates.
        clock_gettime(CLOCK_MONOTONIC, &stop);

        // Convert the elapsed time from seconds and nanoseconds to milliseconds.
        *elapsed_time_ms = (stop.tv_sec - start.tv_sec) * MS_PER_SEC
                         + (stop.tv_nsec - start.tv_nsec) / NS_PER_MS;
    }
}

/*
 * Check whether the entered command matches the exit command.
 * Input: command - first argument entered by the user.
 * Output: true if the command is "exit", false otherwise.
 */
bool is_exit_command(char* command) {
    return command != NULL
        && strncmp(command, EXIT_COMMAND, sizeof(EXIT_COMMAND)) == SUCCESS;
}

/*
 * Display the welcome message and run the shell command loop.
 * Input: none.
 * Output: EXIT_SUCCESS when the shell terminates.
 *         The shell exits when the user enters "exit" or sends EOF (Ctrl+D).
 */
int main() {
    char buffer[MAX_COMMAND_LENGTH];
    char* arguments[MAX_ARGUMENTS + 1]; // +1 for the NULL terminator.
    int status;
    int elapsed_time_ms;
    char* input_file;
    char* output_file;

    write_string(WELCOME_MESSAGE);
    write_string(PROMPT);

    while (true) {
        // Exit the shell when the end of input is reached (Ctrl+D).
        if (read_command(buffer) == READ_EOF) {
            write_string(NEWLINE);
            break;
        }

        // Ignore empty commands.
        if (parse_arguments(buffer, arguments) == 0) {
            write_string(PROMPT);
            continue;
        }

        if (is_exit_command(arguments[0])) {
            break;
        }

        // Extract and validate redirections before executing the command.
        if (!parse_redirections(arguments, &input_file, &output_file)) {
            fprintf(stderr, "Error: redirection missing a file name.\n");
            write_string(PROMPT);
            continue;
        }

        // Ignore commands containing only redirection syntax.
        if (arguments[0] == NULL) {
            write_string(PROMPT);
            continue;
        }

        execute_command(
            arguments,
            input_file,
            output_file,
            &status,
            &elapsed_time_ms
        );

        display_prompt(status, elapsed_time_ms);
    }

    write_string(GOODBYE_MESSAGE);
    return EXIT_SUCCESS;
}
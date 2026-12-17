#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>
#include <sys/wait.h>
#include <time.h>

// Shell text and limits shared by the input and prompt-handling code.
#define WELCOME_MESSAGE "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
// "%%" prints a literal '%' with snprintf
#define EXIT_PROMPT_FORMAT "enseash [exit:%d|%d ms] %% "
#define SIGNAL_PROMPT_FORMAT "enseash [sign:%d|%d ms] %% "
#define EXIT_COMMAND "exit"
#define GOODBYE_MESSAGE "Bye bye...\n"
#define NEWLINE "\n"
#define MAX_COMMAND_LENGTH 1024
#define MAX_ARGUMENTS 64
#define ARGUMENT_DELIMITERS " "

// Sentinel values and API options used throughout the shell.
#define ERROR -1
#define CHILD_PROCESS 0
#define NO_WAIT_OPTIONS 0
#define READ_EOF 0
#define SUCCESS 0

#define MS_PER_SEC 1000
#define NS_PER_MS 1000000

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
 *         The command is stored as a NUL-terminated string.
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

    // Split the command line using spaces as delimiters.
    char* argument = strtok(buffer, ARGUMENT_DELIMITERS);

    while (argument != NULL && argument_count < MAX_ARGUMENTS) {
        arguments[argument_count++] = argument;
        argument = strtok(NULL, ARGUMENT_DELIMITERS);
    }

    // Add NULL at the end of the array, as required by execvp().
    arguments[argument_count] = NULL;

    return argument_count;
}

/*
 * Execute a command with its arguments in a child process.
 * Input: arguments - NULL-terminated array containing the command and its arguments.
 *        status - pointer to the variable receiving the process status.
 *        elapsed_time_ms - pointer to the variable receiving the execution time.
 * Output: none. The parent waits for the child process to finish.
 *         The execution time is returned in milliseconds.
 */
void execute_command(char* arguments[], int* status, int* elapsed_time_ms) {
    struct timespec start, stop;

    // Record the start time using a monotonic clock.
    clock_gettime(CLOCK_MONOTONIC, &start);

    pid_t pid = fork();

    if (pid == ERROR) {
        perror("fork");
        exit(EXIT_FAILURE);
    }

    else if (pid == CHILD_PROCESS) {
        // Use execvp() to execute a command with multiple arguments.
        execvp(arguments[0], arguments);
        perror("execvp"); // Reached only if execvp() fails.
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
 * Check whether the first argument matches the exit command.
 * Input: command - first argument entered by the user.
 * Output: true if the command is "exit", false otherwise.
 */
bool is_exit_command(char* command) {
    return strncmp(command, EXIT_COMMAND, sizeof(EXIT_COMMAND)) == SUCCESS;
}

/*
 * Display the welcome message and run the shell command loop.
 * Input: none.
 * Output: EXIT_SUCCESS when the shell terminates.
 *         The shell exits when the user enters "exit" or sends EOF (Ctrl+D).
 */
int main() {
    write_string(WELCOME_MESSAGE);

    char buffer[MAX_COMMAND_LENGTH];
    char* arguments[MAX_ARGUMENTS + 1]; // +1 for the NULL terminator
    int status;
    int elapsed_time_ms;

    write_string(PROMPT);

    while (true) {
        if (read_command(buffer) == READ_EOF) {
            write_string(NEWLINE); // Move to the next line after Ctrl+D.
            break;
        }

        parse_arguments(buffer, arguments);

        if (is_exit_command(arguments[0])) {
            break;
        }

        execute_command(arguments, &status, &elapsed_time_ms);
        display_prompt(status, elapsed_time_ms);
    }

    write_string(GOODBYE_MESSAGE);
    return EXIT_SUCCESS;
}
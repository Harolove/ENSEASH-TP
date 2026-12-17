#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>
#include <sys/wait.h>
#include <time.h>

#define WELCOME_MESSAGE "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
/* "%%" prints a literal '%' with snprintf */
#define EXIT_PROMPT_FORMAT "enseash [exit:%d|%d ms] %% "
#define SIGNAL_PROMPT_FORMAT "enseash [sign:%d|%d ms] %% "
#define EXIT_COMMAND "exit"
#define GOODBYE_MESSAGE "Bye bye...\n"
#define NEWLINE "\n"
#define MAX_COMMAND_LENGTH 1024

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
 * Execute a command in a child process and measure its execution time.
 * Input: command - name of the command to execute.
 *        status - pointer to the variable receiving the process status.
 *        elapsed_time_ms - pointer to the variable receiving the execution time.
 * Output: none. The parent process waits for the child to finish.
 *         The execution time is calculated in milliseconds.
 */
void execute_command(char* command, int* status, int* elapsed_time_ms) {
    struct timespec start, stop;

    // Record the start time using a monotonic clock.
    clock_gettime(CLOCK_MONOTONIC, &start);

    pid_t pid = fork();

    if (pid == ERROR) {
        perror("fork");
        exit(EXIT_FAILURE);
    }

    else if (pid == CHILD_PROCESS) {
        execlp(command, command, (char*) NULL);
        perror("execlp"); // Reached only if execlp() fails.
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
 * Input: command - command entered by the user.
 * Output: true if the command is "exit", false otherwise.
 */
bool is_exit_command(char* command) {
    return strcmp(command, EXIT_COMMAND) == SUCCESS;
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
    int status;
    int elapsed_time_ms;

    write_string(PROMPT);

    while (true) {
        if (read_command(buffer) == READ_EOF) {
            write_string(NEWLINE); // Move to the next line after Ctrl+D.
            break;
        }

        if (is_exit_command(buffer)) {
            break;
        }

        execute_command(buffer, &status, &elapsed_time_ms);
        display_prompt(status, elapsed_time_ms);
    }

    write_string(GOODBYE_MESSAGE);
    return EXIT_SUCCESS;
}
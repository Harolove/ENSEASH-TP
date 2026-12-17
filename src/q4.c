#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>
#include <sys/wait.h>

#define WELCOME_MESSAGE "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
/* "%%" prints a literal '%' with snprintf */
#define EXIT_PROMPT_FORMAT "enseash [exit:%d] %% "
#define SIGNAL_PROMPT_FORMAT "enseash [sign:%d] %% "
#define EXIT_COMMAND "exit"
#define GOODBYE_MESSAGE "Bye bye...\n"
#define NEWLINE "\n"
#define MAX_COMMAND_LENGTH 1024

#define ERROR -1
#define CHILD_PROCESS 0
#define NO_WAIT_OPTIONS 0
#define READ_EOF 0
#define SUCCESS 0

/*
 * Display a string directly on standard output using write().
 * Input: str - string to display.
 * Output: none (writes directly to standard output).
 */
void write_string(char* str) {
    write(STDOUT_FILENO, str, strlen(str));
}

/*
 * Display the prompt with the exit status or signal number of the last command.
 * Input: status - process status returned by waitpid().
 * Output: none (displays the formatted prompt).
 */
void display_prompt(int status) {
    char prompt_buffer[MAX_COMMAND_LENGTH];

    if (WIFEXITED(status)) {
        // Display the exit code if the process terminated normally.
        snprintf(prompt_buffer, sizeof(prompt_buffer), EXIT_PROMPT_FORMAT, WEXITSTATUS(status));
    }
    else if (WIFSIGNALED(status)) {
        // Display the signal number if the process was terminated by a signal.
        snprintf(prompt_buffer, sizeof(prompt_buffer), SIGNAL_PROMPT_FORMAT, WTERMSIG(status));
    }
    else {
        // Display the default prompt if the process status is not recognized.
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
 * Execute a command in a child process and retrieve its termination status.
 * Input: command - name of the command to execute.
 *        status - pointer to the variable receiving the process status.
 * Output: none. The parent process waits for the child to finish.
 */
void execute_command(char* command, int* status) {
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
        // Parent process: wait for the child and retrieve its status.
        waitpid(pid, status, NO_WAIT_OPTIONS);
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

    write_string(PROMPT);

    while (true) {
        if (read_command(buffer) == READ_EOF) {
            write_string(NEWLINE); // Move to the next line after Ctrl+D.
            break;
        }

        if (is_exit_command(buffer)) {
            break;
        }

        execute_command(buffer, &status);
        display_prompt(status);
    }

    write_string(GOODBYE_MESSAGE);
    return EXIT_SUCCESS;
}
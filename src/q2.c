#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>
#include <sys/wait.h>

#define WELCOME_MESSAGE "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
#define MAX_COMMAND_LENGTH 1024

#define ERROR -1
#define CHILD_PROCESS 0
#define NO_WAIT_OPTIONS 0

/*
 * Display a string directly on standard output using write().
 * Input: str - string to display.
 * Output: none (writes directly to standard output).
 */
void write_string(char* str) {
    write(STDOUT_FILENO, str, strlen(str));
}

/*
 * Read a command from standard input.
 * Input: buffer - destination buffer for the command.
 * Output: none. The command is stored as a NUL-terminated string.
 *         The trailing newline character is removed if present.
 */
void read_command(char* buffer) {
    ssize_t bytes_read = read(STDIN_FILENO, buffer, MAX_COMMAND_LENGTH);
    if (bytes_read == ERROR) {
        perror("read");
        exit(EXIT_FAILURE);
    }

    buffer[bytes_read] = '\0'; // Terminate the string with '\0'.
    if (bytes_read > 0 && buffer[bytes_read - 1] == '\n') {
        buffer[bytes_read - 1] = '\0'; // Remove the trailing newline character.
    }
}

/*
 * Execute a command in a child process.
 * Input: command - name of the command to execute.
 * Output: none. The parent process waits for the child to finish.
 */
void execute_command(char* command) {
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
        waitpid(pid, (int*) NULL, NO_WAIT_OPTIONS);
    }
}

/*
 * Display the welcome message and run the shell command loop.
 * Input: none.
 * Output: EXIT_SUCCESS when the program terminates.
 */
int main() {
    write_string(WELCOME_MESSAGE);

    char buffer[MAX_COMMAND_LENGTH];

    while (true) {
        write_string(PROMPT);
        read_command(buffer);
        execute_command(buffer);
    }

    return EXIT_SUCCESS;
}
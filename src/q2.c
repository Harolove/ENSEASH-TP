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

/* q1 : Raw write on stdout: printf does not mix well with read/write */
void write_string(char* str) {
    write(STDOUT_FILENO, str, strlen(str));
}

/* q2 : Read a command from stdin into the provided buffer */
void read_command(char* buffer) {
    ssize_t bytes_read = read(STDIN_FILENO, buffer, MAX_COMMAND_LENGTH);
    if (bytes_read == ERROR) {
        perror("read");
        exit(EXIT_FAILURE);
    }

    buffer[bytes_read] = '\0'; // '\0' terminate the string
    if (bytes_read > 0 && buffer[bytes_read - 1] == '\n') {
        buffer[bytes_read - 1] = '\0'; // Remove the newline character
    }
}

/* q2 : Execute a command using fork and exec */
void execute_command(char* command) {
    pid_t pid = fork();

    if (pid == ERROR) {
        perror("fork");
        exit(EXIT_FAILURE);
    }

    else if (pid == CHILD_PROCESS) {
        execlp(command, command, (char*) NULL);
        perror("execlp"); // Only reached if exec failed
        exit(EXIT_FAILURE);
    } 

    else {
        // Parent process
        // Wait for the child process to finish
        waitpid(pid, (int*) NULL, NO_WAIT_OPTIONS);
    }
}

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
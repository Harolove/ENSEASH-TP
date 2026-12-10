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

/* Raw write on stdout: printf does not mix well with read/write */
void write_string(char* str) {
    write(STDOUT_FILENO, str, strlen(str));
}

/* Display the prompt with the exit status or signal number and the elapsed time in milliseconds */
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

/* Read a command from stdin into the provided buffer */
ssize_t read_command(char* buffer) {
    ssize_t bytes_read = read(STDIN_FILENO, buffer, MAX_COMMAND_LENGTH);
    if (bytes_read == ERROR) {
        perror("read");
        exit(EXIT_FAILURE);
    }

    buffer[bytes_read] = '\0'; // '\0' terminate the string
    if (bytes_read > 0 && buffer[bytes_read - 1] == '\n') {
        buffer[bytes_read - 1] = '\0'; // Remove the newline character
    }

    return bytes_read;
}

/* Execute a command using fork and exec */
void execute_command(char* command, int* status, int* elapsed_time_ms) {
    struct timespec start, stop;
    clock_gettime(CLOCK_MONOTONIC, &start);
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
        waitpid(pid, status, NO_WAIT_OPTIONS);
        clock_gettime(CLOCK_MONOTONIC, &stop);
        *elapsed_time_ms = (stop.tv_sec - start.tv_sec) * MS_PER_SEC
                         + (stop.tv_nsec - start.tv_nsec) / NS_PER_MS;
    }
}

/* Check if the command is the exit command */
bool is_exit_command(char* command) {
    return strcmp(command, EXIT_COMMAND) == SUCCESS;
}

int main() {
    write_string(WELCOME_MESSAGE);

    char buffer[MAX_COMMAND_LENGTH];
    int status;
    int elapsed_time_ms;

    write_string(PROMPT);
    while (true) {
        if (read_command(buffer) == READ_EOF) {
            write_string(NEWLINE);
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
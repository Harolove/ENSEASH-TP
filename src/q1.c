#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define WELCOME_MESSAGE "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash %"

/*
 * Display a string directly on standard output using write().
 * Input: str - string to display.
 * Output: none (writes directly to standard output).
 */
void write_string(char* str)
{
    write(STDOUT_FILENO, str, strlen(str));
}

/*
 * Display the welcome message and the shell prompt.
 * Input: none.
 * Output: EXIT_SUCCESS when the program finishes.
 */
int main()
{
    write_string(WELCOME_MESSAGE);
    write_string(PROMPT);

    return EXIT_SUCCESS;
}

/* Compile with "gcc q1.c -o q1", then run with "./q1". */

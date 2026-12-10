#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define WELCOME_MESSAGE "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash %"

/* q1 : Raw write on stdout: printf does not mix well with read/write */

void write_string(char* str)
{
    write(STDOUT_FILENO, str, strlen(str));
}

int main()
{
    write_string(WELCOME_MESSAGE);
    write_string(PROMPT);

    return EXIT_SUCCESS;
}

/* Compile with "gcc q1.c -o q1", then run with "./q1". */

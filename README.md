# ENSEASH-TP — Ensea in the Shell

A micro-shell written in C as part of the ENSEA System Programming lab.

The objective is to develop a lightweight command interpreter capable of executing programs and displaying information about their execution.

## Project structure

As recommended in the lab instructions, **one source file is created per question**. Each version builds upon the previous one.

```text
ENSEASH-TP/
├── src/
│   ├── q1.c
│   ├── q2.c
│   ├── q3.c
│   ├── q4.c
│   ├── q5.c
│   ├── q6.c
│   ├── q7.c
│   ├── q8.c
│   └── q9.c
├── docs/
│   └── EnseaSH.pdf
├── README.md
```

## Implemented features

### Question 1 — Welcome message and prompt

[`q1.c`](src/q1.c)

Displays the welcome message and the shell prompt using the `write()` system call.

**Expected output:**

```bash
$ ./q1
Bienvenue dans le Shell ENSEA.
Pour quitter, tapez 'exit'.
enseash %
```

### Question 2 — REPL: Read-Eval-Print Loop


[`q2.c`](src/q2.c)

Introduces the main shell loop, allowing the user to enter and execute commands repeatedly.

The implementation is divided into three steps:

1. **Read (read_command):**

    - Reads user input using read().

    - Adds the null terminator ('\0').

    - Removes the trailing newline character.

2. **Execute (execute_command):**

    - fork() creates a child process.

    - The child executes the requested program using execlp().

    - If execution fails, the child displays an error and terminates.

    - The parent waits for the child using waitpid().

3.  **Repeat:**

    - Returns to the prompt after command execution.

**Example:**

```bash
enseash % date
jeu. 10 déc. 2026 08:51:59 CET
enseash %
```

### Question 3 — Exit command and Ctrl+D

[`q3.c`](src/q3.c)

Adds two ways to terminate the shell cleanly.
- exit: The is_exit_command function detects the exit command using strncmp().
- Ctrl+D: Generates an EOF condition. The read() system call returns 0, allowing the shell to terminate.
The shell displays Bye bye... before exiting.

**Example:**

```bash
enseash % exit
Bye bye...
$
```

### Question 4 — Exit code and signal reporting

[`q4.c`](src/q4.c)


Displays the termination status of the previous command directly in the prompt.

The implementation uses waitpid() to retrieve the child process status.

Two cases are handled:
- Normal termination:
  - WIFEXITED(status) checks whether the process exited normally.
  - WEXITSTATUS(status) retrieves its exit code.
- Signal termination:
  - WIFSIGNALED(status) checks whether the process was terminated by a signal.
  - WTERMSIG(status) retrieves the signal number.
The display_prompt function formats the prompt using snprintf(), before displaying it with write().

**Example:**

```bash
enseash % true
enseash [exit:0] % false
enseash [exit:1] % 
```


### Question 5 — Execution time measurement

[`q5.c`](src/q5.c)


Measures the execution time of each command and displays it in milliseconds.

The implementation uses:

clock_gettime()

CLOCK_MONOTONIC

The clock is read immediately before and after command execution. The elapsed time is calculated from the difference between the two timestamps.

**Example:**

```bash
enseash % date
Tue Dec  8 11:07:05 CET 2026
enseash [exit:0|29ms] %
```

### Question 6 — Complex commands and arguments

[`q6.c`](src/q6.c)

Adds support for commands containing multiple arguments.

Argument parsing (parse_arguments):

Uses strtok() to split the input string using spaces as delimiters.

Stores the arguments in a NULL-terminated array.

Limits the number of arguments using MAX_ARGUMENTS (64).

Command execution (execute_command):

Replaces execlp() with execvp().

Passes the complete argument array to the child process.

**Example:**

```bash
enseash % echo Hello world
Hello world
enseash [exit:0|20ms] %
```

### Question 7 — Management of input and output redirections (`stdin` and `stdout`)

[`q7.c`](src/q7.c)

Adds support for input (`<`) and output (`>`) redirections.

**Redirection parsing (`parse_redirections`):**
- Detects `<` and `>` operators in the argument array.
- Retrieves the filenames associated with each operator.
- Removes redirection operators and filenames from the argument array before command execution.
- Checks that each redirection has a filename.

**File redirection (`redirect`):**
- Uses `open()` to open the specified file.
- Uses `dup2()` to redirect the standard file descriptors:
  - `STDIN_FILENO` (0): redirects standard input.
  - `STDOUT_FILENO` (1): redirects standard output.
- Closes the original file descriptor after duplication.

**Command execution (`execute_command`):**
- Applies redirections in the child process only.
- Uses `O_RDONLY` for input redirection (`<`).
- Uses `O_WRONLY | O_CREAT | O_TRUNC` for output redirection (`>`).
- Executes the command using `execvp()`.

**Example:**

```bash
enseash % ls > filelist.txt
enseash [exit:0|1ms] % wc -l < filelist.txt
8
enseash [exit:0|4ms] %
```

In this example:
- `ls > filelist.txt` writes the output of `ls` into `filelist.txt` instead of displaying it in the terminal.
- `wc -l < filelist.txt` reads the contents of the file and counts the number of lines.
- The result is `44`.

**Important:** Redirections are performed in the child process, so the shell's own standard input and output remain unchanged.


## Contributors

| TRAN | Dignon | [@Harolove](https://github.com/Harolove) |

| RIEU | Pierric | [@GitHub](https://github.com/PierricRieu) |

### Contributions

[![Contributors](https://img.shields.io/github/contributors/Harolove/ENSEASH-TP?style=flat)](https://github.com/Harolove/ENSEASH-TP/graphs/contributors)

See the [complete contribution history](https://github.com/Harolove/ENSEASH-TP/graphs/contributors).

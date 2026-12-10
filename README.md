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
│   └── q6.c
├── docs/
│   ├── EnseaSH.pdf
│   └── LICENSE
├── Makefile
├── README.md
└── LICENSE
```

## Implemented features

### Question 1 — Welcome message and prompt

[`q1.c`](src/q1.c)

Displays the welcome message and the shell prompt using the `write()` system call.

**Expected output:**

```text
$ ./q1
Bienvenue dans le Shell ENSEA.
Pour quitter, tapez 'exit'.
enseash %
```

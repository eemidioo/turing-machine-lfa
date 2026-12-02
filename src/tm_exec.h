#ifndef TM_EXEC_H
#define TM_EXEC_H

#include "tm_parser.h"

#include <time.h>

#define MAX_MACHINES 16
#define MAX_STATES 128
#define MAX_TRANSITIONS 512
#define TAPE_SIZE 4096
#define TAPE_OFFSET 2048

typedef struct {
    char from[MAX_LEXEMA];
    char read;
    char write;
    MoveDirection dir;
    char to[MAX_LEXEMA];
} TMTransition;

typedef struct {
    char name[MAX_LEXEMA];
    char blank;
    StateParam states[MAX_STATES];
    size_t state_count;
    TMTransition transitions[MAX_TRANSITIONS];
    size_t trans_count;
} TMMachine;

typedef struct {
    unsigned long step;
    char state[MAX_LEXEMA];
    int head;
    char acao[128];
    int min_pos;
    int max_pos;
    char *cells;
} StepLog;

typedef struct {
    StepLog *items;
    size_t count;
    size_t capacity;
} StepLogList;

static void limparTela(void) {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

void TMExecuteProgram(InstList list);

#endif
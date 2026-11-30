#include "tm_exec.h"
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

static void esperarMs(int ms) {
    if (ms <= 0) return;
    clock_t inicio = clock();
    clock_t alvo = (clock_t)((double)ms * (double)CLOCKS_PER_SEC / 1000.0);
    while ((clock() - inicio) < alvo) {
        /* pausa curta portavel em C11 */
    }
}

static void escreverDevagar(const char *texto, int delay_ms) {
    if (delay_ms <= 0) {
        fputs(texto, stdout);
        fflush(stdout);
        return;
    }
    for (size_t i = 0; texto[i] != '\0'; i++) {
        putchar(texto[i]);
        fflush(stdout);
        esperarMs(delay_ms);
    }
}

static const char *dirToText(MoveDirection d) {
    switch (d) {
        case MOVE_LEFT:  return "esquerda";
        case MOVE_RIGHT: return "direita";
        case MOVE_STOP:  return "parado";
        default:         return "nenhum";
    }
}

static const char *dirToShort(MoveDirection d) {
    switch (d) {
        case MOVE_LEFT:  return "L";
        case MOVE_RIGHT: return "R";
        case MOVE_STOP:  return "S";
        default:         return "-";
    }
}

static StateParam *findState(TMMachine *m, const char *name) {
    for (size_t i = 0; i < m->state_count; i++) {
        if (strcmp(m->states[i].name, name) == 0)
            return &m->states[i];
    }
    return NULL;
}

static const char *findInitialState(TMMachine *m) {
    for (size_t i = 0; i < m->state_count; i++) {
        if (m->states[i].type == STATE_INITIAL)
            return m->states[i].name;
    }
    return NULL;
}

static TMTransition *findTransition(TMMachine *m, const char *state, char symbol) {
    for (size_t i = 0; i < m->trans_count; i++) {
        if (strcmp(m->transitions[i].from, state) == 0 && m->transitions[i].read == symbol)
            return &m->transitions[i];
    }
    return NULL;
}

static void recordStep(StepLogList *logs, unsigned long step, const char *state,
                       int head, const char *acao, const char *tape,
                       int min_pos, int max_pos) {
    StepLog entry;
    memset(&entry, 0, sizeof(entry));
    entry.step = step;
    strncpy(entry.state, state, MAX_LEXEMA - 1);
    entry.head = head;
    strncpy(entry.acao, acao, sizeof(entry.acao) - 1);
    entry.min_pos = min_pos;
    entry.max_pos = max_pos;

    size_t len = (size_t)(max_pos - min_pos + 1);
    entry.cells = malloc(len);
    if (entry.cells != NULL) {
        memcpy(entry.cells, &tape[min_pos], len);
    }

    da_append(logs, entry);
}

static void freeStepLogs(StepLogList *logs) {
    for (size_t i = 0; i < logs->count; i++) {
        free(logs->items[i].cells);
    }
    da_free(logs);
}

static void printHeader(const TMMachine *m, const char *input, unsigned long max_steps) {
    printf("============================================================\n");
    printf("MAQUINA : %s\n", m->name);
    printf("ENTRADA : \"%s\" | BRANCO: '%c' | LIMITE: %lu\n", input, m->blank, max_steps);
    printf("============================================================\n\n");
}

static void printBoxedTape(const char *titulo, const char *tape, int head, int min_pos, int max_pos) {
    int left = min_pos - 2;
    int right = max_pos + 2;
    if (left < 0) left = 0;
    if (right >= TAPE_SIZE) right = TAPE_SIZE - 1;

    if (titulo != NULL)
        printf("%s\n", titulo);

    printf("       ");
    for (int i = left; i <= right; i++) printf("+---");
    printf("+\n");

    printf("   ... ");
    for (int i = left; i <= right; i++) printf("| %c ", tape[i]);
    printf("| ...\n");

    printf("       ");
    for (int i = left; i <= right; i++) printf("+---");
    printf("+\n");

    printf("       ");
    for (int i = left; i <= right; i++) {
        if (i == head) printf("  ^ ");
        else           printf("    ");
    }
    printf("\n\n");
    fflush(stdout);
}

static void printCompactTape(const char *tape, int head, int min_pos, int max_pos) {
    int left = min_pos - 2;
    int right = max_pos + 2;
    if (left < 0) left = 0;
    if (right >= TAPE_SIZE) right = TAPE_SIZE - 1;

    printf("fita  : ... ");
    for (int i = left; i <= right; i++) printf("| %c ", tape[i]);
    printf("| ...\n");

    printf("            ");
    for (int i = left; i <= right; i++) {
        if (i == head) printf("  ^ ");
        else           printf("    ");
    }
    printf("\n\n");
}

static void printSummaryTable(const TMMachine *m, const char *input,
                              const char *resultado, const StepLogList *logs,
                              int global_min, int global_max) {
    int left = global_min - 1;
    int right = global_max + 1;
    if (left < 0) left = 0;
    if (right >= TAPE_SIZE) right = TAPE_SIZE - 1;

    limparTela();
    printf("================================================================================\n");
    printf("RESUMO DA EXECUCAO | Maquina: %s | Entrada: \"%s\" | Branco: '%c'\n",
           m->name, input, m->blank);
    printf("RESULTADO          | %s\n", resultado);
    printf("================================================================================\n\n");

    printf("%-5s | %-10s | %-28s | %s\n",
           "Passo", "Estado", "Transicao", "Fita (cabecote em [ ])");
    printf("------+------------+------------------------------+-----------------------------\n");

    for (size_t k = 0; k < logs->count; k++) {
        const StepLog *lg = &logs->items[k];
        printf("%03lu   | %-10s | %-28s | ... ",
               lg->step, lg->state, lg->acao);

        for (int i = left; i <= right; i++) {
            char c = m->blank;
            if (lg->cells != NULL && i >= lg->min_pos && i <= lg->max_pos) {
                c = lg->cells[i - lg->min_pos];
            }
            if (i == lg->head)
                printf("[%c]", c);
            else
                printf(" %c ", c);
        }
        printf(" ...\n");
    }

    printf("================================================================================\n");
    fflush(stdout);
}

static void runMachineOnTape(TMMachine *m, const char *input, unsigned long max_steps) {
    const char *init = findInitialState(m);
    if (init == NULL) {
        fprintf(stderr, "erro: maquina '%s' nao possui estado initial.\n", m->name);
        return;
    }

    char tape[TAPE_SIZE];
    char prev_tape[TAPE_SIZE];
    memset(tape, m->blank, sizeof(tape));

    size_t input_len = strlen(input);
    for (size_t i = 0; i < input_len && (TAPE_OFFSET + (int)i) < TAPE_SIZE; i++) {
        tape[TAPE_OFFSET + (int)i] = input[i];
    }

    int head = TAPE_OFFSET;
    int min_pos = TAPE_OFFSET;
    int max_pos = (input_len > 0) ? (TAPE_OFFSET + (int)input_len - 1) : TAPE_OFFSET;
    char current_state[MAX_LEXEMA];
    strcpy(current_state, init);

    StepLogList logs = {0};
    recordStep(&logs, 0, current_state, head, "(inicio)", tape, min_pos, max_pos);

    bool modo_direto = false;
    bool interrompido = false;
    char cmd[32];
    char resultado[256] = "";

    limparTela();
    printHeader(m, input, max_steps);
    printf("PASSO 0 (inicio)\n\n");
    printBoxedTape("Fita inicial:", tape, head, min_pos, max_pos);
    printf("Estado atual : %s\n", current_state);
    printf("Cabecote     : pos %d | lendo '%c'\n", head - TAPE_OFFSET, tape[head]);

    StateParam *st = findState(m, current_state);
    if (st && st->type == STATE_ACCEPT) {
        snprintf(resultado, sizeof(resultado), "ACEITA no estado '%s' (0 passos)", current_state);
        goto finalizar;
    }
    if (st && st->type == STATE_REJECT) {
        snprintf(resultado, sizeof(resultado), "REJEITADA no estado '%s' (0 passos)", current_state);
        goto finalizar;
    }

    printf("------------------------------------------------------------\n");
    printf("[Enter] passo a passo | [f] rodar direto | [q] sair > ");
    fflush(stdout);
    if (fgets(cmd, sizeof(cmd), stdin) == NULL || cmd[0] == 'f' || cmd[0] == 'F') {
        modo_direto = true;
        printf("\n");
    } else if (cmd[0] == 'q' || cmd[0] == 'Q') {
        printf("\nExecucao encerrada pelo usuario.\n");
        interrompido = true;
        goto finalizar;
    }

    for (unsigned long step = 1; step <= max_steps; step++) {
        char sym = tape[head];
        TMTransition *tr = findTransition(m, current_state, sym);

        if (tr == NULL) {
            snprintf(resultado, sizeof(resultado),
                     "REJEITADA (sem transicao para '%s' lendo '%c')", current_state, sym);
            goto finalizar;
        }

        memcpy(prev_tape, tape, sizeof(tape));
        int prev_head = head;
        int prev_min = min_pos;
        int prev_max = max_pos;
        int prev_pos = head - TAPE_OFFSET;

        char write_sym = (tr->write == '\0') ? m->blank : tr->write;
        tape[head] = write_sym;

        if (tr->dir == MOVE_RIGHT) head++;
        else if (tr->dir == MOVE_LEFT) head--;

        if (head < 0 || head >= TAPE_SIZE) {
            snprintf(resultado, sizeof(resultado), "ERRO (cabecote saiu dos limites da fita)");
            goto finalizar;
        }
        if (head < min_pos) min_pos = head;
        if (head > max_pos) max_pos = head;

        int new_pos = head - TAPE_OFFSET;
        strcpy(current_state, tr->to);

        char regra_curta[128];
        snprintf(regra_curta, sizeof(regra_curta), "%s, '%c' -> '%c', %s, %s",
                 tr->from, tr->read, write_sym, dirToShort(tr->dir), tr->to);
        recordStep(&logs, step, current_state, head, regra_curta, tape, min_pos, max_pos);

        char acao_txt[320];
        snprintf(acao_txt, sizeof(acao_txt),
                 "Transicao : %s leu '%c' -> escreveu '%c', moveu %s (%d -> %d), foi para %s\n\n",
                 tr->from, tr->read, write_sym, dirToText(tr->dir), prev_pos, new_pos, tr->to);

        st = findState(m, current_state);
        bool terminou = (st && (st->type == STATE_ACCEPT || st->type == STATE_REJECT));

        if (modo_direto) {
            printf("passo %lu | %s leu '%c' -> '%c', %s -> %s (pos %d, lendo '%c')\n",
                   step, tr->from, tr->read, write_sym, dirToText(tr->dir),
                   current_state, new_pos, tape[head]);
            printCompactTape(tape, head, min_pos, max_pos);
        } else {
            bool repetindo = false;
            while (true) {
                limparTela();
                printHeader(m, input, max_steps);

                if (repetindo) {
                    printf("PASSO %lu (repetindo)\n\n", step);
                    printBoxedTape("Fita antes:", prev_tape, prev_head, prev_min, prev_max);
                    esperarMs(250);
                    escreverDevagar(acao_txt, 24);
                    esperarMs(200);
                    printBoxedTape("Fita depois:", tape, head, min_pos, max_pos);
                } else {
                    printf("PASSO %lu\n", step);
                    escreverDevagar(acao_txt, 12);
                    printBoxedTape("Fita:", tape, head, min_pos, max_pos);
                }

                printf("Estado atual : %s\n", current_state);
                printf("Cabecote     : pos %d | lendo '%c'\n", new_pos, tape[head]);

                if (terminou)
                    break;

                printf("------------------------------------------------------------\n");
                printf("[Enter] continuar | [r] repetir | [f] ir ate o fim | [q] sair > ");
                fflush(stdout);
                if (fgets(cmd, sizeof(cmd), stdin) == NULL) {
                    modo_direto = true;
                    break;
                }
                if (cmd[0] == 'r' || cmd[0] == 'R') {
                    repetindo = true;
                    continue;
                }
                if (cmd[0] == 'f' || cmd[0] == 'F') {
                    modo_direto = true;
                    printf("\n--- continuando direto ate o final ---\n\n");
                    break;
                }
                if (cmd[0] == 'q' || cmd[0] == 'Q') {
                    printf("\nExecucao interrompida pelo usuario no passo %lu.\n", step);
                    interrompido = true;
                    goto finalizar;
                }
                break;
            }
        }

        if (st && st->type == STATE_ACCEPT) {
            snprintf(resultado, sizeof(resultado),
                     "ACEITA no estado '%s' (%lu passos)", current_state, step);
            goto finalizar;
        }
        if (st && st->type == STATE_REJECT) {
            snprintf(resultado, sizeof(resultado),
                     "REJEITADA no estado '%s' (%lu passos)", current_state, step);
            goto finalizar;
        }
    }

    snprintf(resultado, sizeof(resultado), "LIMITE ATINGIDO (%lu passos)", max_steps);

finalizar:
    if (!interrompido) {
        printf("\n============================================================\n");
        printf("RESULTADO: %s\n", resultado);
        printf("============================================================\n");
        printf("[l] ver tabela completa | [Enter] encerrar > ");
        fflush(stdout);

        if (fgets(cmd, sizeof(cmd), stdin) != NULL && (cmd[0] == 'l' || cmd[0] == 'L')) {
            printSummaryTable(m, input, resultado, &logs, min_pos, max_pos);
            printf("\n[Enter] encerrar > ");
            fflush(stdout);
            if (fgets(cmd, sizeof(cmd), stdin) != NULL) {
                /* aguarda confirmacao para encerrar */
            }
        }
    }

    freeStepLogs(&logs);
}

void TMExecuteProgram(InstList list) {
    if (list.errors > 0) {
        fprintf(stderr, "execucao cancelada: %zu erro(s) encontrado(s) no codigo.\n", list.errors);
        return;
    }

    TMMachine machines[MAX_MACHINES];
    size_t machine_count = 0;
    TMMachine *curr_m = NULL;
    TMTransition curr_tr;
    bool in_task = false;
    bool has_write = false;
    unsigned long max_steps = 1000;

    for (size_t i = 0; i < list.count; i++) {
        Instruction ins = list.items[i];

        switch (ins.action) {
            case ACTION_BUILD:
                if (machine_count < MAX_MACHINES) {
                    curr_m = &machines[machine_count++];
                    memset(curr_m, 0, sizeof(*curr_m));
                    strcpy(curr_m->name, ins.param.id);
                    curr_m->blank = '_';
                }
                break;

            case ACTION_ENDBUILD:
                if (curr_m != NULL) {
                    for (size_t t = 0; t < curr_m->trans_count; t++) {
                        if (curr_m->transitions[t].read == '\0')
                            curr_m->transitions[t].read = curr_m->blank;
                        if (curr_m->transitions[t].write == '\0')
                            curr_m->transitions[t].write = curr_m->blank;
                    }
                }
                curr_m = NULL;
                in_task = false;
                break;

            case ACTION_BLANK:
                if (curr_m != NULL)
                    curr_m->blank = ins.param.symbol;
                break;

            case ACTION_STATE:
                if (curr_m != NULL && curr_m->state_count < MAX_STATES)
                    curr_m->states[curr_m->state_count++] = ins.param.state;
                break;

            case ACTION_TASK:
                if (curr_m != NULL) {
                    memset(&curr_tr, 0, sizeof(curr_tr));
                    strcpy(curr_tr.from, ins.param.task.state);
                    curr_tr.read = ins.param.task.symbol;
                    curr_tr.write = ins.param.task.symbol;
                    curr_tr.dir = MOVE_STOP;
                    in_task = true;
                    has_write = false;
                }
                break;

            case ACTION_WRITE:
                if (in_task) {
                    curr_tr.write = ins.param.symbol;
                    has_write = true;
                }
                break;

            case ACTION_MOVE:
                if (in_task)
                    curr_tr.dir = ins.param.dir;
                break;

            case ACTION_ENDTASK:
                if (curr_m != NULL && in_task && curr_m->trans_count < MAX_TRANSITIONS) {
                    strcpy(curr_tr.to, ins.param.id);
                    if (!has_write)
                        curr_tr.write = curr_tr.read;
                    curr_m->transitions[curr_m->trans_count++] = curr_tr;
                }
                in_task = false;
                break;

            case ACTION_LIMIT:
                max_steps = ins.param.number;
                break;

            case ACTION_TAPE: {
                TMMachine *target = NULL;
                for (size_t m = 0; m < machine_count; m++) {
                    if (strcmp(machines[m].name, ins.param.tape.id) == 0) {
                        target = &machines[m];
                        break;
                    }
                }
                if (target == NULL) {
                    fprintf(stderr, "erro: maquina '%s' nao encontrada.\n", ins.param.tape.id);
                } else {
                    runMachineOnTape(target, ins.param.tape.tape, max_steps);
                }
                break;
            }

            default:
                break;
        }
    }
}
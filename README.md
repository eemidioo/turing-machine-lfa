# TM Task — Simulador de Máquina de Turing

Implementação em C da linguagem **TM Task**, usada para descrever e simular Máquinas de Turing. O programa lê um arquivo `.tmt`, faz a análise léxica e sintática das instruções e executa a simulação da fita diretamente no terminal.

## Recursos implementados

- **Lexer e Parser (`tm_lexer`, `tm_parser`):** tokenização, validação de sintaxe e geração da lista de instruções.
- **Motor de execução (`tm_exec`):** simulação da fita com visualização passo a passo, indicação de fita infinita (`...`), posição do cabeçote (`^`) e detalhamento de cada transição.
- **Controles interativos no terminal:**
  - `Enter`: avança para o próximo passo
  - `r`: repete o passo atual exibindo a fita antes e depois da transição
  - `f`: executa direto até o final
  - `q`: interrompe a execução
  - `l` (ao final): exibe a tabela completa com o histórico de todos os passos

## Requisitos

- Compilador C com suporte a C11 (GCC, Clang ou `cc`)
- `make` (opcional)

## Como compilar e executar

Com `make`:

```bash
make                 # gera build/tm
make run             # executa examples/divisivel_por_3.tmt
make clean           # remove build/
```

Ou compilando diretamente com `gcc` (por exemplo, no Windows/MinGW):

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -Isrc main.c src/tm_lexer.c src/tm_parser.c src/tm_exec.c -o tm.exe
```

Para executar qualquer arquivo `.tmt`:

```bash
./build/tm examples/divisivel_por_3.tmt
./build/tm examples/palindromo.tmt
```

No Windows (PowerShell):

```powershell
.\tm.exe examples/divisivel_por_3.tmt
.\tm.exe examples/palindromo.tmt
```

## Estrutura

```text
.
├── Makefile
├── README.md
├── main.c
├── src/
│   ├── tm_lexer.h / tm_lexer.c    # análise léxica e tabela de palavras reservadas
│   ├── tm_parser.h / tm_parser.c  # análise sintática e montagem das instruções
│   └── tm_exec.h / tm_exec.c      # motor de execução da fita e interface no terminal
├── examples/
│   ├── divisivel_por_3.tmt        # reconhecedor de binários divisíveis por 3
│   └── palindromo.tmt             # reconhecedor de palíndromos em {a, b}*
└── docs/
    └── linguagem.md               # gramática e referência da linguagem
```

## Exemplo mínimo

```tm
build incremento
    blank '_'
    state q0 initial
    state qf accept

    task q0, '1'
        write '1'
        move R
    endtask qf
endbuild

tape "1011" into incremento
```

A sintaxe completa está em [docs/linguagem.md](docs/linguagem.md).
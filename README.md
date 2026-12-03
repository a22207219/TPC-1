# TP2 — Simulador de substituição de páginas

Sistemas Operativos 2026/27 — Carlos Centeio (a22207219)

Repositório previsto: https://github.com/a22207219/TPC-2 (por criar/publicar e convidar os docentes).

## Compilar e executar no Linux / DOLOS (CLion)

O código-base usa sockets UNIX e não executa nativamente em Windows. Utilize o contentor DOLOS ou Linux/WSL. No CLion, configure **Settings > Build, Execution, Deployment > Toolchains > Remote Host** (SSH para DOLOS, por omissão `aluno@localhost:2222`), Deployment/SFTP para `/home/aluno/trabalho2` e CMake com build directory `build`. Abra a pasta que contém CMakeLists.txt, selecione essa toolchain e compile ambos os targets (Build All). No terminal Linux:

```sh
cmake -S . -B build
cmake --build build
```

### Execução automática

```sh
OSSIM_SEED=2026 bash run.sh --sched FIFO --vm LRU --vpages 6 --pframes 3 --threshold 1 --scen scenarios/localidade.csv
OSSIM_SEED=2026 bash run.sh --sched RR --vm CLOCK --vpages 6 --pframes 5 --threshold 1 --scen scenarios/rr_a.csv --scen scenarios/rr_b.csv --scen scenarios/rr_c.csv
```

Trocar `--vm` por FIFO, RANDOM, LRU, NRU ou CLOCK. O script lança o simulador antes das aplicações, aguarda o fim de todas, guarda os logs em `logs/` e mostra as estatísticas. Use `LOG_DIR=...` para definir a pasta. Não execute duas instâncias do simulador ao mesmo tempo (socket fixo `/tmp/scheduler.sock`).

### Dois terminais ou debugger

Terminal 1: `./build/ossim --sched FIFO --vm LRU --vpages 6 --pframes 3 --threshold 1`

Terminal 2: `./build/application scenarios/localidade.csv`

No CLion, crie uma configuração para cada target com os argumentos acima e working directory na raiz do projeto. Pode pôr breakpoints em `page_request`, `evict`, `lru_eviction`, `nru_eviction`, `clock_eviction` e `schedule_step`. Termine o simulador com Ctrl+C quando a aplicação acabar.

## Parâmetros

| Argumento | Por omissão | Significado |
|---|---|---|
| `--vm` | FIFO | FIFO, RANDOM, LRU, NRU, CLOCK |
| `--sched` | FIFO | FIFO ou RR (quantum de 500 ms) |
| `--vpages` | 16 | Páginas virtuais por processo, numeradas 1 a N |
| `--pframes` | 10 | Frames físicas partilhadas |
| `--threshold` | 3 | Nº de frames livres a garantir antes de alocar numa falta; 0 e 1 substituem apenas quando cheias |
| `--help` | — | Ajuda |

`OSSIM_SEED=2026` fixa a semente de RANDOM; sem a variável, utiliza o tempo real. NRU limpa os bits R antes do acesso 5, 9, 13, etc. (período de 4 referências). LRU utiliza um timestamp lógico incremental em cada referência. As referências de um burst são processadas uma única vez no primeiro dispatch, mesmo quando RR interrompe e retoma o burst; não existem offsets temporais de acesso no CSV.

## Cenários e reprodução

| Ficheiro | Parâmetros (vpages/pframes/threshold) | Objetivo |
|---|---|---|
| basico.csv | 30/20/1 | Código-base: dois bursts, 12 páginas distintas; sem pressão de memória |
| localidade.csv | 6/3/1 | Reutilizar página 1 e distinguir FIFO de LRU |
| localidade_forte.csv | 6/3/1 | Reutilização intensa da página 1; testar vantagem de LRU |
| swap.csv | 6/3/1 | Swap-in, swap-out, páginas limpas e novas escritas |
| referencias.csv | 6/3/1 | NRU e CLOCK: referência recente e segunda oportunidade |
| rr_a.csv, rr_b.csv, rr_c.csv | 6/5/1 | Três aplicações concorrentes com bursts superiores a 500 ms e E/S |

Formato: `tempo_CPU_ms,tempo_bloqueio_ms,nice,[paginas]`. Nice não é usado no TP2. Número positivo lê; negativo escreve. Veja `FORMATO_CSV.md`.

```sh
python3 tests/validate.py
python3 tests/edge_cases.py
ctest --test-dir build --output-on-failure
```

`tests/validate.py` repete as simulações e verifica as decisões de memória com um modelo independente em Python, usando a implementação glibc de rand para RANDOM. Os resultados são agregados em `results/summary.csv`; cada diretório tem logs do simulador e das aplicações. Os PIDs, tempos e a ordem de chegada de aplicações concorrentes podem variar. Os resultados de RR devem ser interpretados com essa ressalva.

## Implementação

- `application.c` / `burst_queue.c`: leitura do CSV, pedidos RUN e BLOCK, espera por ACK e DONE.
- `ossim.c`: ciclo de 10 ms, receção de pedidos, filas, escalonamento, memória.
- `queue.c`: filas COMMAND, READY, BLOCKED e sockets UNIX; tabela de páginas dimensionada por `--vpages`.
- `scheduler.c`: FIFO não preemptivo; RR interrompe após 500 ms, reencaminha para o fim de READY e retoma o tempo restante.
- `virtmem.c`: page hit/fault, gestão de frames, escolha de vítima, swap em hash por (PID, VPN), contadores e logs.
- `virtmem_types.h`: PTE (present, referenced, dirty, last_accessed), descritor de frame e ordem de substituição.

Correções ao código-base: VPN de 1 a N usa índice VPN-1; o zero inválido do cenário original foi retirado; o ficheiro foi colocado em `scenarios/` como indica a documentação e o alvo archive; limpeza de descritores após evicção evita libertação duplicada; `--vpages` agora dimensiona as tabelas; timestamp lógico distingue acessos no mesmo milissegundo. O threshold é aplicado apenas em faltas, para evitar expulsar páginas numa referência que seria hit; o threshold 0 continua a permitir substituição por falta de frame. Uma página nova nasce dirty, tal como na base; swap-in conserva a cópia no disco e volta limpa. Swap é simulado em memória, não I/O físico.

## Entrega

O ZIP inclui as fontes, relatório, cenários e resultados. Para regenerar: `cmake --build build --target archive`. Publicar o código em GitHub e convidar docentes; enviar o ZIP e relatório conforme enunciado. Consultar `DEFESA.md` para estudo e demonstração.

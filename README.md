# TP2 — Substituição de páginas

Sistemas Operativos 2026/27 · Carlos Centeio (a22207219)  
[Relatório](Relatorio_TP2_Carlos_Centeio.pdf) · [Repositório](https://github.com/a22207219/TPC-1)

O simulador permite comparar as faltas de página e as operações de swap com FIFO, RANDOM, LRU, NRU e CLOCK.

## Compilação

Com o Docker a correr, abrir o terminal na pasta que contém `ossim.c` e `run.sh`.

**Windows (PowerShell)**

```powershell
docker run --rm -it --mount "type=bind,source=$($PWD.Path),target=/workspace" -w /workspace ubuntu:24.04 bash
```

**Linux ou macOS**

```bash
docker run --rm -it -v "$PWD:/workspace" -w /workspace ubuntu:24.04 bash
```

**Dentro do contentor Ubuntu**

```bash
apt-get update && apt-get install -y build-essential
mkdir -p build
gcc ossim.c queue.c scheduler.c virtmem.c -o build/ossim
gcc application.c burst_queue.c -o build/application
```

## Cenários

Cada linha do CSV indica o tempo de CPU e de bloqueio em milissegundos, o valor de `nice` e a sequência de páginas. Um número negativo representa uma escrita. Por exemplo, `-2` indica uma escrita na página 2.

Para criar os dois exemplos caso ainda não existam, executar no mesmo contentor.

```bash
mkdir -p scenarios
test -f scenarios/defesa.csv || echo '300,0,0,[1,-2,3,1,4,2,5,1]' > scenarios/defesa.csv
test -f scenarios/rr_defesa.csv || echo '1300,0,0,[1,2,3,4]' > scenarios/rr_defesa.csv
```

## FIFO com uma aplicação

O escalonamento mantém-se em FIFO. Apenas a política de substituição de páginas varia entre execuções.

```bash
for vm in FIFO RANDOM LRU NRU CLOCK; do
  OSSIM_SEED=2026 bash run.sh --sched FIFO --vm "$vm" --vpages 6 --pframes 3 --threshold 1 --scen scenarios/defesa.csv
done
```

Resultados para oito acessos e três frames físicas, com a semente 2026.

| Política | Faltas de página | Swap-in | Swap-out |
|---|---:|---:|---:|
| FIFO | 6 | 1 | 3 |
| RANDOM | 7 | 2 | 4 |
| LRU | 7 | 2 | 4 |
| NRU | 6 | 1 | 3 |
| CLOCK | 6 | 1 | 3 |

A primeira substituição ocorre ao pedir a página 4. FIFO retira a página 1 porque entrou primeiro. LRU retira a página 2 porque a página 1 acabou de ser consultada. O acesso seguinte é à página 2, o que dá um acerto em FIFO e uma falta em LRU.

## Round Robin com três aplicações (opcional)

Cada aplicação pede 1300 ms de CPU. Com um quantum de 500 ms, cada uma executa em três períodos de 500, 500 e 300 ms.

```bash
for vm in FIFO RANDOM LRU NRU CLOCK; do
  OSSIM_SEED=2026 bash run.sh --sched RR --vm "$vm" --vpages 6 --pframes 3 --threshold 1 \
    --scen scenarios/rr_defesa.csv --scen scenarios/rr_defesa.csv --scen scenarios/rr_defesa.csv
done
```

## Registos

O script indica a pasta de cada execução. Para consultar os acessos, as páginas substituídas e as decisões de escalonamento da última simulação, usar o comando seguinte.

```bash
grep -E 'ACCESS|EVICT|SWAP-IN|DISPATCH|PREEMPT|DONE' "$(ls -td logs/*/ | head -1)ossim.log"
```

As estatísticas são acumuladas. A última linha de resultados contém os totais da simulação.

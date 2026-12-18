# TP2 — Simulador de substituição de páginas

Sistemas Operativos 2026/27 — Carlos Centeio (a22207219)

Repositório: https://github.com/a22207219/TPC-1

## 1. Abrir e compilar no Windows (Docker + CLion)

Abrir Docker Desktop e o projeto no CLion (pasta que contém ossim.c). Usar o terminal do CLion ou o PowerShell. O código utiliza sockets UNIX: não compilar com MinGW.

No PowerShell, na configuração usada na demonstração:

```powershell
cd "C:\Users\junio\Downloads\TPC-1-main\TPC-1-main"
docker run --rm -it --mount "type=bind,source=$($PWD.Path),target=/workspace" -w /workspace ossim-t3:latest bash
```

A imagem ossim-t3:latest foi criada no TP3 com docker compose build. Se a localização do projeto for diferente, ajustar o cd. Se já estiver dentro do contentor, passar à compilação.

Dentro do contentor, confirmar que os ficheiros .c estão na pasta atual:

```bash
ls
mkdir -p build
gcc ossim.c queue.c scheduler.c virtmem.c -o build/ossim
gcc application.c burst_queue.c -o build/application
```

Compilação direta com GCC: o snapshot descarregado do GitHub não inclui tests/test_scheduler.c, referenciado pelo CMakeLists.txt. Com essa pasta recuperada, também é possível compilar com CMake.

## 2. Preparar e mostrar os cenários da defesa

Criar estes dois cenários se ainda não existirem:

```bash
mkdir -p scenarios
echo '300,0,0,[1,-2,3,1,4,2,5,1]' > scenarios/defesa.csv
echo '1300,0,0,[1,2,3,4]' > scenarios/rr_defesa.csv
```

```bash
cat scenarios/defesa.csv
cat scenarios/rr_defesa.csv
```

Formato: tempo de CPU em ms, tempo de bloqueio em ms, nice, lista de páginas. Nice não é utilizado no TP2. Página positiva = leitura; negativa = escrita.

## 3. FIFO e LRU — Demonstrar a primeira substituição

### FIFO

```bash
bash run.sh --sched FIFO --vm FIFO --vpages 6 --pframes 3 --threshold 1 --scen scenarios/defesa.csv
grep -E 'ACCESS|EVICT' "$(ls -td logs/*/ | head -1)ossim.log"
```

FIFO substitui a página 1 quando é pedida a página 4, porque a página 1 entrou primeiro.

### LRU

```bash
bash run.sh --sched FIFO --vm LRU --vpages 6 --pframes 3 --threshold 1 --scen scenarios/defesa.csv
grep -E 'ACCESS|EVICT' "$(ls -td logs/*/ | head -1)ossim.log"
```

LRU substitui a página 2 no mesmo pedido, porque a página 1 foi referenciada novamente e a página 2 tem o último acesso mais antigo.

## 4. Comparar os cinco algoritmos

```bash
for vm in FIFO RANDOM LRU NRU CLOCK; do
  OSSIM_SEED=2026 bash run.sh --sched FIFO --vm "$vm" --vpages 6 --pframes 3 --threshold 1 --scen scenarios/defesa.csv
done
```

Resultados obtidos em Docker Desktop em 18/12/2026, com o mesmo cenário (8 referências, 3 frames):

| Algoritmo | Faults | Hits | Swap-in | Swap-out | Swap total |
|---|---:|---:|---:|---:|---:|
| FIFO | 6 | 2 | 1 | 3 | 4 |
| RANDOM | 7 | 1 | 2 | 4 | 6 |
| LRU | 7 | 1 | 2 | 4 | 6 |
| NRU | 6 | 2 | 1 | 3 | 4 |
| CLOCK | 6 | 2 | 1 | 3 | 4 |

FIFO, NRU e CLOCK tiveram menos faltas neste cenário. Não há um algoritmo universalmente melhor. RANDOM utiliza a semente 2026.

### NRU — limpar bits de referência

```bash
bash run.sh --sched FIFO --vm NRU --vpages 6 --pframes 3 --threshold 1 --scen scenarios/defesa.csv
grep -E 'RESET|CHOOSE|EVICT|SWAP-IN' "$(ls -td logs/*/ | head -1)ossim.log"
```

Nesta implementação, os bits R são limpos a cada quatro referências (antes do acesso 5, 9, 13...). NRU prefere R=0; em caso de empate, usa a ordem de entrada. Não confundir com as quatro classes usadas no TP3.

### CLOCK — segunda oportunidade

```bash
bash run.sh --sched FIFO --vm CLOCK --vpages 6 --pframes 3 --threshold 1 --scen scenarios/defesa.csv
grep -E 'CHOOSE|SECOND-CHANCE|EVICT|SWAP-IN' "$(ls -td logs/*/ | head -1)ossim.log"
```

O cursor percorre as frames circularmente. Limpa R=1 e avança; substitui quando encontra R=0.

## 5. RR com três aplicações (tarefa opcional)

```bash
bash run.sh --sched RR --vm LRU --vpages 6 --pframes 3 --threshold 1 --scen scenarios/rr_defesa.csv --scen scenarios/rr_defesa.csv --scen scenarios/rr_defesa.csv
grep -E 'DISPATCH|PREEMPT|DONE' "$(ls -td logs/*/ | head -1)ossim.log"
```

Cada aplicação necessita de 1300 ms de CPU: 500 + 500 + 300 ms. Há duas preempções por aplicação, seis no total. As referências de cada burst são processadas uma única vez, não em cada retoma. O tempo total de CPU é 3900 ms.

Resultados da demonstração com LRU: 12 acessos, 12 faults, 0 swap-in e 9 swap-out. As estatísticas são acumuladas; não somar as três linhas repetidas.

## 6. Consultar logs

Depois de qualquer simulação:

```bash
cat "$(ls -td logs/*/ | head -1)ossim.log"
grep -E 'ACCESS|EVICT|SWAP-IN' "$(ls -td logs/*/ | head -1)ossim.log"
grep -E 'DISPATCH|PREEMPT|DONE' "$(ls -td logs/*/ | head -1)ossim.log"
```

Estes comandos consultam o log da última execução; usar logo após o cenário pretendido. O script guarda também os logs das aplicações na pasta indicada por “Logs:”. O socket UNIX é fixo: não executar dois simuladores simultaneamente no mesmo contentor.

## 7. Parâmetros e conceitos

| Argumento | Significado |
|---|---|
| --sched FIFO ou RR | Algoritmo de escalonamento |
| --vm FIFO, RANDOM, LRU, NRU ou CLOCK | Algoritmo de substituição |
| --vpages 6 | Páginas virtuais disponíveis por processo |
| --pframes 3 | Frames físicas partilhadas |
| --threshold 1 | Frames livres a garantir antes de alocar numa falta; com zero ou um, substitui quando cheias |
| --scen | CSV da aplicação; repetir para lançar aplicações concorrentes |

- HIT: página presente na RAM. FAULT: página não presente; pode ser nova ou vir de swap.
- VPN: número da página virtual; PFN: número da frame física.
- R: referenciada; D: modificada (dirty).
- SWAP-OUT: guardar uma página modificada antes de a expulsar. SWAP-IN: recuperar do swap uma página anteriormente guardada.
- No TP2, uma página nova nasce dirty, seguindo a convenção do código-base; swap-in deixa-a limpa.
- O swap é simulado numa hash em memória, não constitui I/O real no disco.

## 8. Ficheiros para mostrar no CLion

| Ficheiro | Funções e conceitos |
|---|---|
| ossim.c | Ciclo de simulação, tick de 10 ms, pedidos e páginas |
| application.c / burst_queue.c | Leitura dos CSV; RUN / BLOCK; ACK / DONE |
| queue.c | Filas COMMAND, READY e BLOCKED; sockets UNIX |
| pcb.h | PCB: PID, estado, tempo, tabela de páginas |
| scheduler.c | schedule_step: FIFO, preempção RR, regresso à READY |
| scheduler.h | TIME_SLICE_MS = 500 (alterar aqui o quantum, recompilar) |
| virtmem.c | page_request, page_eviction, evict, fifo_eviction, random_eviction, lru_eviction, nru_eviction, clock_eviction |
| virtmem_types.h | PTE, descritores de frame e estruturas de memória |

LRU usa timestamp lógico incremental para distinguir referências no mesmo milissegundo. As páginas 1 a N são indexadas por VPN-1; a tabela é dimensionada por --vpages; a libertação de frames remove os descritores e as entradas associadas. O threshold é aplicado em faults, não em hits.

## 9. Nota sobre o relatório e a versão do GitHub

O relatório Relatorio_TP2_Carlos_Centeio.pdf descreve experiências anteriores com basico.csv, localidade.csv, localidade_forte.csv, swap.csv, referencias.csv, rr_a.csv, rr_b.csv e rr_c.csv, bem como testes em tests/ e resultados em results/. Estas pastas não estavam presentes no ZIP TPC-1-main.zip consultado. Os cenários defesa.csv e rr_defesa.csv foram acrescentados para a demonstração de 18/12/2026; os valores acima pertencem a estas novas execuções e não substituem os resultados do relatório original. Recuperar os ficheiros originais para reprodução integral. O PDF ainda menciona TPC-2 como endereço previsto, diferente do repositório TPC-1 indicado acima.

Para sair do contentor: exit.

# TP2 — Simulador de substituição de páginas

Sistemas Operativos 2026/27 — Carlos Centeio (a22207219)

Repositório: https://github.com/a22207219/TPC-1

## 1. Abrir e compilar no Windows (Docker + CLion)

Abrir o Docker Desktop (com contentores Linux) e descarregar o projeto do [GitHub](https://github.com/a22207219/TPC-1) em **Code > Download ZIP**. Extrair o ZIP e abrir no CLion a pasta que contém os ficheiros `ossim.c`, `application.c` e `run.sh`. Usar o terminal do CLion (PowerShell) ou abrir o PowerShell nessa pasta. O código utiliza sockets UNIX: não compilar com MinGW no Windows.

Não é necessário ter uma imagem Docker previamente criada nem um ficheiro Docker Compose. O TP2 funciona de forma autónoma com Ubuntu 24.04. É necessária uma ligação à Internet para obter a imagem (se ainda não estiver instalada) e instalar o compilador em cada novo contentor.

### 1.1. No PowerShell (Windows)

Confirmar a pasta em que se está:

```powershell
Get-Location
Get-ChildItem
```

Caso os ficheiros estejam dentro de uma subpasta `TPC-1-main`, entrar nessa pasta com `cd TPC-1-main`. Executar a partir da pasta do projeto:

```powershell
docker run --rm -it --mount "type=bind,source=$($PWD.Path),target=/workspace" -w /workspace ubuntu:24.04 bash
```

O Docker descarrega automaticamente a imagem Ubuntu se ainda não estiver instalada. O diretório atual fica montado em `/workspace`, sem depender de um caminho específico do computador.

### 1.2. Dentro do contentor Ubuntu (terminal Bash)

Quando aparecer um prompt semelhante a `root@...:/workspace#`, instalar as ferramentas de compilação:

```bash
apt-get update
apt-get install -y build-essential
```

Confirmar a localização dos ficheiros:

```bash
ls
```

Se aparecer apenas uma pasta `TPC-1-main` (por exemplo, depois de extrair um ZIP dentro de outra pasta com o mesmo nome), entrar nela:

```bash
cd TPC-1-main
ls
```

Se ainda não se encontrar o código, usar `find /workspace -name ossim.c` para localizar o ficheiro e entrar na pasta que o contém. Não compilar até que `ossim.c`, `application.c`, `queue.c`, `scheduler.c` e `virtmem.c` apareçam no resultado de `ls`.

Compilar os dois executáveis com os comandos utilizados na demonstração:

```bash
mkdir -p build
gcc ossim.c queue.c scheduler.c virtmem.c -o build/ossim
gcc application.c burst_queue.c -o build/application
ls -l build/ossim build/application
```

Compilação direta com GCC: o snapshot descarregado do GitHub não inclui tests/test_scheduler.c, referenciado pelo CMakeLists.txt. Com essa pasta recuperada, também é possível compilar com CMake.

Manter o contentor aberto durante a demonstração e executar os comandos das secções seguintes nesse terminal Bash. Copiar apenas os comandos, não o texto do prompt nem os resultados. Ao sair com `exit`, a opção `--rm` elimina o contentor; os ficheiros do projeto e logs gravados na pasta montada mantêm-se. Numa nova sessão, voltar a instalar as ferramentas se necessário.

## 2. Preparar e mostrar os cenários da defesa

Criar estes dois cenários se ainda não existirem:

```bash
mkdir -p scenarios
test -f scenarios/defesa.csv || echo '300,0,0,[1,-2,3,1,4,2,5,1]' > scenarios/defesa.csv
test -f scenarios/rr_defesa.csv || echo '1300,0,0,[1,2,3,4]' > scenarios/rr_defesa.csv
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

Resultados obtidos em Docker Desktop em 18/12/2026 e confirmados em 21/12/2026, com o mesmo cenário (8 referências, 3 frames):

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

Nesta implementação, os bits R são limpos a cada quatro referências (antes do acesso 5, 9, 13...). NRU prefere R=0; em caso de empate, usa a ordem de entrada. Nesta versão, a escolha não é feita pelas quatro classes clássicas de NRU (R/D).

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

### 5.1. Comparar os cinco algoritmos com escalonamento RR

Executar o mesmo cenário de três aplicações, alterando apenas o algoritmo de substituição:

```bash
for vm in FIFO RANDOM LRU NRU CLOCK; do
  printf '\n=== RR / %s ===\n' "$vm"
  OSSIM_SEED=2026 bash run.sh --sched RR --vm "$vm" --vpages 6 --pframes 3 --threshold 1 --scen scenarios/rr_defesa.csv --scen scenarios/rr_defesa.csv --scen scenarios/rr_defesa.csv || break
  log="$(ls -td logs/*/ | head -1)ossim.log"
  grep -E 'DISPATCH|PREEMPT|DONE' "$log"
  grep -E 'EVICT|SWAP-IN|SECOND-CHANCE|RESET' "$log"
  grep ' stats:' "$log" | tail -1
done
```

O ciclo executa os cinco testes de forma sequencial. Em cada execução:

- O escalonador é sempre RR, com quantum de 500 ms e três aplicações de 1300 ms de CPU cada.
- Esperam-se nove DISPATCH, seis PREEMPT e três DONE; os PID, a ordem de chegada e os tempos absolutos podem variar.
- O algoritmo de substituição muda entre FIFO, RANDOM, LRU, NRU e CLOCK. Comparar as vítimas (EVICT), faltas de página e operações de swap; RANDOM usa a semente 2026.
- As estatísticas são acumuladas para a simulação, pelo que a última linha resume o resultado sem somar as linhas repetidas.

O teste RR/LRU foi executado em 18/12/2026 e novamente em 21/12/2026: 12 acessos, 12 faults, 0 swap-in e 9 swap-out (fault-rate 1.000). Os comandos acima permitem demonstrar também RR/FIFO, RR/RANDOM, RR/NRU e RR/CLOCK em condições comparáveis; os resultados dessas quatro combinações devem ser confirmados durante a execução, não são apresentados como resultados já medidos.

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

### 8.1. Localização exata dos algoritmos de substituição

Linhas de `virtmem.c` confirmadas no código desta versão:

| Algoritmo | Localização | O que mostrar |
|---|---|---|
| FIFO | 384–386: `fifo_eviction` | Linha 385: remove o primeiro elemento (mais antigo). |
| RANDOM | 388–396: `random_eviction` | Linhas 390–395: seleção aleatória de uma vítima, com rejeição para evitar viés. |
| LRU | 398–404: `lru_eviction` | Linhas 401–403: procura o menor `last_accessed`. |
| NRU | 406–412: `nru_eviction` | Linhas 409–411: prefere uma frame com `use_bit=0`; se necessário, retira a primeira. |
| CLOCK | 414–428: `clock_eviction` | Linhas 418–424: avança o cursor circular, expulsa se R=0 ou limpa R=1 e dá segunda oportunidade. |

Outras linhas importantes em `virtmem.c`:

| Linhas | Função |
|---|---|
| 17–18 | Nomes dos cinco algoritmos; `NRU_PERIOD = 4`. |
| 217–226 e 235–236 | `reset_references`: limpa os bits R de quatro em quatro acessos. |
| 228–272 | `page_request`: trata HIT/FAULT e carrega ou recupera a página. |
| 274–298 | `page_eviction`: escolhe a vítima, faz swap-out se dirty; 291–295 sincronizam os bits R depois de CLOCK. |
| 367–370 | Lê `OSSIM_SEED` e inicializa o gerador aleatório. |
| 430–443 | Atualiza `last_accessed` e `use_bit`. |
| 451–465 | `evict`: seleção do algoritmo no switch; FIFO 458, RANDOM 459, LRU 460, NRU 461, CLOCK 462. |

Para localizar rapidamente no terminal ou abrir a respetiva função no CLion:

```bash
grep -nE 'fifo_eviction|random_eviction|lru_eviction|nru_eviction|clock_eviction|NRU_PERIOD|SECOND-CHANCE' virtmem.c
nl -ba virtmem.c | sed -n '384,462p'
```

### 8.2. Localização do escalonamento FIFO e RR

| Ficheiro e linha | O que mostrar |
|---|---|
| `scheduler.c:10` | Lista dos dois algoritmos: FIFO e RR. |
| `scheduler.h:7` | `#define TIME_SLICE_MS 500`: quantum de RR (500 ms). |
| `scheduler.c:28–38` | `finish_burst`: comunica DONE à aplicação e coloca o PCB na fila COMMAND. |
| `scheduler.c:41–67` | `schedule_step`: lógica de execução e escalonamento; FIFO continua até terminar o burst. |
| `scheduler.c:51–54` | Preempção de RR ao atingir o quantum; PCB volta à fila READY. |
| `scheduler.c:57–63` | Retira o próximo PCB da READY, reinicia o quantum e faz DISPATCH. |
| `scheduler.c:70` | Seleção de RR ou FIFO ao chamar `schedule_step`. |

```bash
grep -nE 'SCHED_RR|TIME_SLICE_MS|PREEMPT|DISPATCH' scheduler.c scheduler.h
nl -ba scheduler.c | sed -n '28,70p'
```

No CLion, abrir o ficheiro indicado e usar Ctrl+G para ir à linha. As numerações correspondem ao código consultado e podem mudar se forem acrescentadas ou removidas linhas.

## 9. Nota sobre o relatório e a versão do GitHub

O relatório Relatorio_TP2_Carlos_Centeio.pdf descreve experiências anteriores com basico.csv, localidade.csv, localidade_forte.csv, swap.csv, referencias.csv, rr_a.csv, rr_b.csv e rr_c.csv, bem como testes em tests/ e resultados em results/. Estas pastas não estavam presentes no ZIP TPC-1-main.zip consultado. Os cenários defesa.csv e rr_defesa.csv foram acrescentados para a demonstração de 18/12/2026; os valores acima pertencem a estas novas execuções e não substituem os resultados do relatório original. Recuperar os ficheiros originais para reprodução integral. O PDF ainda menciona TPC-2 como endereço previsto, diferente do repositório TPC-1 indicado acima.

Para sair do contentor: exit.

# Guia de defesa oral — TP2

## 1. Demonstrar a execução

Compile os dois alvos (`cmake -S . -B build && cmake --build build`). Execute os comandos do README, primeiro FIFO com uma aplicação, depois RR com três. Use os cinco valores de --vm. O simulador imprime ACCESS (HIT/FAULT), CHOOSE (candidatos com R e timestamp), EVICT (vítima e ação), SWAP-IN, DISPATCH, PREEMPT, DONE e stats. Cada aplicação imprime Elapsed, CPU e BLOCKED. A última linha stats é acumulada e contém os totais das três aplicações em RR.

## 2. Entender e alterar o código

| Pedido provável | Onde alterar | O que acontece |
|---|---|---|
| Alterar quantum | scheduler.h, TIME_SLICE_MS | RR usa esse valor para interromper; recompilar. |
| Alterar intervalo de limpeza NRU | virtmem.c, NRU_PERIOD | Período em número de acessos. |
| Trocar o desempate de NRU | virtmem.c, nru_eviction | Escolher a última página R=0 em vez da primeira; justificar novo desempate. |
| Alterar política de LRU | virtmem.c, lru_eviction | Trocar `<` por `>` seleciona a mais recentemente utilizada (MRU), já não é LRU. |
| Alterar número de frames | --pframes na execução | Menos frames tendem a aumentar pressão de memória. |
| Fixar aleatoriedade | OSSIM_SEED=2026 | Reproduz a sequência de rand, desde que a ordem de pedidos seja igual. |

## 3. Inputs e decisões de substituição

`100,0,0,[1,2,3,1,4]` representa um burst CPU de 100 ms, sem bloqueio, nice 0 e 5 leituras. Com 3 frames, acessos 1,2,3 dão três faults; o quarto acesso à página 1 dá hit. O quinto (página 4) dá fault e precisa de substituir uma página:

- FIFO: página 1 (primeira a entrar), apesar de ter sido acedida no quarto acesso.
- LRU: página 2 (último acesso foi o segundo; página 3 foi o terceiro e página 1 o quarto).
- NRU: antes do quinto acesso limpa R. Todas as páginas estão R=0; desempate por ordem FIFO (página 1). Em `referencias.csv`, há acessos depois da limpeza que permitem distinguir R=0 de R=1.
- CLOCK: começa em f0; dá segunda oportunidade a f0, f1, f2 (limpa R); volta a f0 e expulsa a página 1. O cursor aponta depois para f1.
- RANDOM: escolhe uma das três frames residentes, segundo rand e semente. Não escolhe frame livre.

Uma página nova é dirty por convenção do código-base. Se for expulsa, há swap-out. Se for pedida de novo, há swap-in e fica limpa. Uma leitura não volta a sujá-la; escrita negativa no CSV suja-a. Uma página limpa com cópia em swap pode ser expulsa sem nova escrita. A tabela de páginas usa a chave (PID, VPN); VPN 1 de A não é a VPN 1 de B.

## 4. Escalonamento

FIFO mantém um burst na CPU até terminar, mesmo que entre outro processo. Depois retira o primeiro PCB de READY. RR usa a mesma fila, mas ao fim de 500 ms, se o burst ainda não terminou, coloca o PCB no fim e escolhe o próximo. Com A=700, B=800, C=650 ms todos inicialmente READY, uma ordem possível é A500, B500, C500, A200, B300, C150 (antes de considerar novos bursts/E/S). Não é uma promessa da ordem real de admissão. DONE é enviado só no fim do burst. A lista de páginas é servida na primeira entrada no CPU, não em cada retoma. As aplicações comunicam via socket: RUN -> ACK -> DONE -> BLOCK se necessário -> ACK -> DONE.

## 5. Justificar o relatório

Compare faults (hits = acessos - faults), swap-in (leituras), swap-out (escritas), swap total (soma). Não confundir page fault com swap-in: a primeira alocação não precisa de ler disco. Os algoritmos podem ter o mesmo número de faults e diferentes escritas se expulsarem páginas dirty diferentes. O RANDOM depende da semente. LRU aproveita localidade temporal mas não ganha necessariamente em todos os casos. NRU aproxima recência com bits e CLOCK dá segunda oportunidade de forma circular. No RR, várias aplicações partilham frames e o entrelaçamento pode alterar resultados; a prioridade nice não é usada. O swap é uma estrutura em memória, não uma medição de disco físico.

## Perguntas curtas

- O que é present? Indica se a página está residente em RAM.
- O que é dirty? Página modificada/sem cópia válida no backing store, requer escrita antes de expulsão.
- O que é referenced? Bit marcado em cada referência e limpo por NRU/CLOCK.
- Porquê timestamp lógico? Os acessos num mesmo burst podem ocorrer no mesmo milissegundo; o contador distingue a ordem exata.
- O que faz `free_pages`? Liberta apenas frames que ainda pertencem ao PID e elimina as suas entradas de swap.
- Como validar? Candidatos e decisões nos logs, modelo independente em `tests/validate.py`, testes C de escalonamento.

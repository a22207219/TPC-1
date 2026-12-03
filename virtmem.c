//
// Subsistema de memória virtual (thread única — Trabalho 2).
//

#include "virtmem_types.h"
#include "virtmem.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "queue.h"

/* Mesma ordem do enum eviction_algo_en. */
const char* eviction_algo_str[] = { "FIFO", "RANDOM", "LRU", "NRU", "CLOCK", NULL };
#define NRU_PERIOD 4  // período em referências de memória (relógio lógico)

static eviction_algo_en eviction_algo = FIFO;

static int npageacc = 0;
static int npagefaults = 0;
static int nswapin = 0;
static int nswapout = 0;

int set_eviction_algo(const char *ev_str) {
    for (int i = 0; eviction_algo_str[i] != NULL; i++) {
        if (strcasecmp(eviction_algo_str[i], ev_str) == 0) {
            eviction_algo = (eviction_algo_en) i;
            return eviction_algo;
        }
    }
    return -1;
}

const char *get_eviction_algo_str(void) {
    return eviction_algo_str[eviction_algo];
}

/* ------------------------------------------------------------------ */
/* Criação de estruturas                                              */
/* ------------------------------------------------------------------ */

frame_table_t *create_frame_table(int num_pframes) {
    if (num_pframes <= 0) {
        printf("create_frame_table: invalid num_pframes=%d\n", num_pframes);
        return NULL;
    }

    frame_table_t *ft = malloc(sizeof(frame_table_t));
    if (!ft) {
        printf("Cannot allocate memory for frame table\n");
        return NULL;
    }

    ft->frames = calloc((size_t)num_pframes, sizeof(frame_desc_t));
    if (!ft->frames) {
        printf("Cannot allocate memory for frame descriptors\n");
        free(ft);
        return NULL;
    }
    ft->num_pframes = num_pframes;
    for (int i = 0; i < num_pframes; ++i) ft->frames[i].pid = -1;

    if (init_free_stack(&ft->free_stack, num_pframes) < 0) {
        free(ft->frames);
        free(ft);
        return NULL;
    }
    if (init_eviction_arr(&ft->eviction_order, num_pframes) < 0) {
        printf("Cannot allocate memory for eviction order\n");
        free(ft->free_stack.ids);
        free(ft->frames);
        free(ft);
        return NULL;
    }
    return ft;
}

int create_page_table(page_table_t *pt, int num_vpages) {
    if (pt == NULL || num_vpages <= 0) {
        printf("Invalid page table\n");
        return -1;
    }
    pt->ptes = malloc((size_t)num_vpages * sizeof(pte_t));
    if (pt->ptes == NULL) {
        printf("Cannot allocate memory for page table\n");
        return -1;
    }
    pt->nvalid = num_vpages;
    for (int i = 0; i < num_vpages; ++i) {
        pt->ptes[i].pfn = INVALID_PFN;
        pt->ptes[i].present = 0;
        pt->ptes[i].referenced = 0;
        pt->ptes[i].dirty = 0;
        pt->ptes[i].last_accessed = 0;
    }
    return 0;
}

int is_active(pte_t *page) {
    return page != NULL && page->present;
}

int is_valid(pte_t *page) {
    return page != NULL && page->pfn != INVALID_PFN;
}

pte_t *find_page(page_table_t *pt, int32_t vpn) {
    if (pt == NULL || vpn <= 0 || (uint32_t)vpn > pt->nvalid) {
        return NULL;
    }
    return &pt->ptes[vpn - 1];
}

/* ------------------------------------------------------------------ */
/* Pilha de frames livres                                            */
/* ------------------------------------------------------------------ */

int init_free_stack(free_stack_t *stack, int num_pframes) {
    if (stack == NULL || num_pframes <= 0) {
        printf("Invalid free stack\n");
        return -1;
    }
    stack->ids = malloc((size_t)num_pframes * sizeof(uint32_t));
    if (stack->ids == NULL) {
        printf("Cannot allocate memory for free stack\n");
        return -1;
    }
    stack->top = num_pframes - 1;
    stack->max_size = num_pframes;
    for (int i = 0; i < num_pframes; ++i) stack->ids[i] = i;
    return 0;
}

int push_free_frame(free_stack_t *stack, int pfn) {
    if (stack == NULL || pfn < 0 || stack->top >= (stack->max_size - 1)) {
        return 0;
    }
    stack->ids[++(stack->top)] = (uint32_t)pfn;
    return 1;
}

// FIFO na prática: devolve o elemento mais antigo (fundo) e faz shift.
int pop_free_frame(free_stack_t *stack) {
    if (stack == NULL || stack->top < 0) return INVALID_PFN;
    int pfn = stack->ids[0];
    for (int i = 1; i <= stack->top; ++i) stack->ids[i - 1] = stack->ids[i];
    stack->top--;
    return pfn;
}

/* ------------------------------------------------------------------ */
/* Swap (backing store)                                              */
/* ------------------------------------------------------------------ */

int swap_out(swap_hash_t *swap, frame_desc_t *fd) {
    pte_t *pte = fd->pte;
    uint64_t page_key = (((uint64_t)fd->pid) << 32) | ((uint64_t)fd->vpn);

    // B4: se a página já lá está (foi swap-in sem apagar), atualiza no lugar.
    swapped_page_t *existing = NULL;
    HASH_FIND(hh, swap->pages, &page_key, sizeof(uint64_t), existing);
    if (existing) {
        existing->dirty = pte->dirty;
        existing->last_accessed = pte->last_accessed;
        nswapout++;
        return 0;
    }

    swapped_page_t *swapped_page = malloc(sizeof(swapped_page_t));
    if (!swapped_page) {
        printf("Cannot allocate memory for swapped page\n");
        return -1;
    }
    swapped_page->page_id = page_key;
    swapped_page->dirty = pte->dirty;
    swapped_page->last_accessed = pte->last_accessed;
    HASH_ADD(hh, swap->pages, page_id, sizeof(uint64_t), swapped_page);
    swap->num_swapped += 1;
    nswapout++;
    return 0;
}

void destroy_swap(swap_hash_t *swap) {
    if (swap == NULL) return;
    swapped_page_t *swapped_page, *tmp;
    HASH_ITER(hh, swap->pages, swapped_page, tmp) {
        HASH_DEL(swap->pages, swapped_page);
        free(swapped_page);
    }
    swap->num_swapped = 0;
}

int swap_in(swap_hash_t *swap, frame_desc_t *fd) {
    pte_t *pte = fd->pte;
    uint64_t page_key = (((uint64_t)fd->pid) << 32) | ((uint64_t)fd->vpn);
    swapped_page_t *swapped_page = NULL;
    HASH_FIND(hh, swap->pages, &page_key, sizeof(uint64_t), swapped_page);
    if (!swapped_page) {
        printf("vpn %d of process %d not found in swap\n", fd->vpn, fd->pid);
        return -1;
    }
    // A cópia em swap mantém-se: a página volta limpa e, se não for escrita,
    // não precisa de ser escrita outra vez na próxima evicção.
    pte->dirty = 0;
    pte->last_accessed = swapped_page->last_accessed;
    nswapin++;
    return 0;
}

/* ------------------------------------------------------------------ */
/* Pedido e evicção de páginas                                       */
/* ------------------------------------------------------------------ */

/* Em NRU, limpar referências de todas as páginas residentes a cada período.
 * O período é medido em acessos, para tornar os testes independentes do relógio real. */
static void reset_references(frame_table_t *ft) {
    array_t *a = &ft->eviction_order;
    for (int i = 0; i <= a->top; ++i) {
        a->ids[i].use_bit = 0;
        ft->frames[a->ids[i].pfn].pte->referenced = 0;
    }
    printf("[VM NRU] RESET reference bits after %d accesses\n", npageacc);
}

pte_t *page_request(pcb_t *pcb, frame_table_t *ft, swap_hash_t *swap,
                    int vpn, int is_write, int threshold) {
    pte_t *pte = find_page(&pcb->page_table, vpn);
    if (!pte) {
        fprintf(stderr, "ERROR: invalid vpn %d for process %d\n", vpn, pcb->pid);
        return NULL;
    }
    if (eviction_algo == NRU && npageacc && npageacc % NRU_PERIOD == 0)
        reset_references(ft);
    ++npageacc;
    int hit = is_active(pte);
    if (!hit) {
        ++npagefaults;
        // Só libertar frames quando um pedido precisa de uma nova frame.
        // threshold 0 e 1: substituição a pedido quando a RAM está cheia.
        if (page_eviction(ft, swap, threshold > 0 ? threshold : 1) < 0) return NULL;
        int pfn = pop_free_frame(&ft->free_stack);
        if (pfn == INVALID_PFN) return NULL;
        frame_desc_t *fd = &ft->frames[pfn];
        fd->pte = pte;
        fd->pid = pcb->pid;
        fd->vpn = vpn;
        if (is_valid(pte)) {
            if (swap_in(swap, fd) < 0) {
                fd->pte = NULL; fd->pid = -1; fd->vpn = 0;
                push_free_frame(&ft->free_stack, pfn);
                return NULL;
            }
            printf("[VM %s] SWAP-IN pid=%d vpn=%d frame=%d\n", get_eviction_algo_str(), pcb->pid, vpn, pfn);
        } else {
            // Convenção do código-base: primeira alocação cria uma página dirty.
            pte->dirty = 1;
        }
        pte->pfn = pfn;
        pte->present = 1;
    }
    pte->referenced = 1;
    pte->last_accessed = (uint32_t)npageacc; // timestamp lógico: distingue acessos no mesmo ms
    if (is_write) pte->dirty = 1;
    update_eviction_array(&ft->eviction_order, pte->pfn, pte->last_accessed);
    printf("[VM %s] ACCESS seq=%d pid=%d vpn=%d op=%s %s frame=%d dirty=%d\n",
           get_eviction_algo_str(), npageacc, pcb->pid, vpn, is_write ? "W" : "R",
           hit ? "HIT" : "FAULT", pte->pfn, pte->dirty);
    return pte;
}

int page_eviction(frame_table_t *ft, swap_hash_t *swap, int32_t min_pages_threshold) {
    while (ft->free_stack.top + 1 < min_pages_threshold) {
        int evict_pfn = evict(&ft->eviction_order);
        if (evict_pfn == INVALID_PFN) return -1;
        frame_desc_t *fd = &ft->frames[evict_pfn];
        pte_t *pte = fd->pte;
        if (!pte || !pte->present) return -1;
        printf("[VM %s] EVICT pid=%d vpn=%u frame=%d dirty=%d action=%s\n",
               get_eviction_algo_str(), fd->pid, fd->vpn, evict_pfn, pte->dirty,
               pte->dirty ? "SWAP-OUT" : "DISCARD");
        if (pte->dirty && swap_out(swap, fd) < 0) return -1;
        pte->present = 0;
        pte->referenced = 0;
        pte->dirty = 0;
        // Manter pfn != INVALID_PFN como marcador de existência no swap (base).
        fd->pte = NULL; fd->pid = -1; fd->vpn = 0;
        push_free_frame(&ft->free_stack, evict_pfn);
        // CLOCK pode ter limpo bits durante a procura; sincronizar PTEs.
        for (int i = 0; i <= ft->eviction_order.top; ++i) {
            array_elem_t *e = &ft->eviction_order.ids[i];
            ft->frames[e->pfn].pte->referenced = e->use_bit;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Libertação de páginas quando o processo termina                   */
/* ------------------------------------------------------------------ */

int free_frames_from_memory(frame_table_t *frame_table, int32_t pid) {
    int count = 0;
    for (int i = 0; i < frame_table->num_pframes; i++) {
        frame_desc_t *fd = &frame_table->frames[i];
        if (fd->pte && fd->pid == pid) {
            push_free_frame(&frame_table->free_stack, i);
            remove_from_eviction_array(&frame_table->eviction_order, i);   // B3
            if (fd->pte) fd->pte->pfn = INVALID_PFN;
            fd->pte = NULL;
            fd->pid = -1;
            fd->vpn = 0;
            count++;
        }
    }
    return count;
}

int swap_del(swap_hash_t *swap, int32_t pid, int32_t vpn) {
    uint64_t page_key = (((uint64_t)pid) << 32) | ((uint64_t)vpn);
    swapped_page_t *swapped_page = NULL;
    HASH_FIND(hh, swap->pages, &page_key, sizeof(uint64_t), swapped_page);
    if (!swapped_page) return 0;
    HASH_DEL(swap->pages, swapped_page);
    free(swapped_page);
    swap->num_swapped -= 1;
    return 1;
}

int free_frames_from_swap(swap_hash_t *swap, int32_t pid, int32_t pages) {
    int count = 0;
    for (int i = 0; i < pages; i++) {
        count += swap_del(swap, pid, i + 1);
    }
    return count;
}

void free_pages(frame_table_t *frame_table, swap_hash_t *swap, pcb_t *pcb) {
    int mem = free_frames_from_memory(frame_table, pcb->pid);
    int sw  = free_frames_from_swap(swap, pcb->pid, pcb->page_table.nvalid);
    for (uint32_t i = 0; i < pcb->page_table.nvalid; i++) {
        pcb->page_table.ptes[i].pfn = INVALID_PFN;
        pcb->page_table.ptes[i].present = 0;
    }
    printf("Process %d terminated: freed %d pframes from RAM, %d vpages from swap\n", pcb->pid, mem, sw);
    printf("%s stats: accesses=%d faults=%d swap-in=%d swap-out=%d fault-rate=%.3f\n",
           get_eviction_algo_str(), npageacc, npagefaults, nswapin, nswapout,
           npageacc ? (float)npagefaults / (float)npageacc : 0.0f);
}

/* ------------------------------------------------------------------ */
/* Estrutura de ordem de evicção                                     */
/* ------------------------------------------------------------------ */

int init_eviction_arr(array_t *array, int num_pframes) {
    if (array == NULL || num_pframes <= 0) return -1;
    array->ids = malloc((size_t)num_pframes * sizeof(array_elem_t));
    if (array->ids == NULL) {
        printf("Cannot allocate memory for eviction array\n");
        return -1;
    }
    array->top = -1;
    array->max_size = num_pframes;
    array->last_index = 0;
    const char *seed = getenv("OSSIM_SEED");
    unsigned value = seed ? (unsigned)strtoul(seed, NULL, 10) : (unsigned)time(NULL);
    srand(value);
    printf("[VM] random seed=%u\n", value);
    return 0;
}

/* Retirar um elemento mantendo a ordem de entrada. O cursor CLOCK é um PFN. */
static int32_t remove_at(array_t *a, int index) {
    if (!a || index < 0 || index > a->top) return INVALID_PFN;
    int32_t pfn = (int32_t)a->ids[index].pfn;
    for (int i = index; i < a->top; ++i) a->ids[i] = a->ids[i + 1];
    --a->top;

    return pfn;
}

int32_t fifo_eviction(array_t *a) {
    return remove_at(a, 0);
}

static int32_t random_eviction(array_t *a) {
    if (!a || a->top < 0) return INVALID_PFN;
    unsigned n = (unsigned)a->top + 1;
    // Rejeitar a cauda para não introduzir viés de rand() % n.
    unsigned r, limit = (unsigned)RAND_MAX + 1u;
    limit -= limit % n;
    do { r = (unsigned)rand(); } while (r >= limit);
    return remove_at(a, (int)(r % n));
}

static int32_t lru_eviction(array_t *a) {
    if (!a || a->top < 0) return INVALID_PFN;
    int victim = 0;
    for (int i = 1; i <= a->top; ++i)
        if (a->ids[i].last_accessed < a->ids[victim].last_accessed) victim = i;
    return remove_at(a, victim);
}

static int32_t nru_eviction(array_t *a) {
    if (!a || a->top < 0) return INVALID_PFN;
    // Preferir R=0. Empate pela ordem de entrada; se todos R=1, usar o primeiro.
    for (int i = 0; i <= a->top; ++i)
        if (!a->ids[i].use_bit) return remove_at(a, i);
    return remove_at(a, 0);
}

static int32_t clock_eviction(array_t *a) {
    if (!a || a->top < 0) return INVALID_PFN;
    // Anel de frames físicas: a posição permanece válida mesmo após remoções.
    for (;;) {
        int pfn = a->last_index;
        a->last_index = (pfn + 1) % a->max_size;
        for (int i = 0; i <= a->top; ++i) {
            if (a->ids[i].pfn != (uint32_t)pfn) continue;
            if (!a->ids[i].use_bit) return remove_at(a, i);
            printf("[VM CLOCK] SECOND-CHANCE frame=%d\n", pfn);
            a->ids[i].use_bit = 0;
            break;
        }
    }
}

int update_eviction_array(array_t *a, int pfn, uint32_t current_time_ms) {
    if (!a || pfn < 0 || pfn >= a->max_size) return 0;
    for (int i = 0; i <= a->top; ++i) {
        if (a->ids[i].pfn == (uint32_t)pfn) {
            a->ids[i].last_accessed = current_time_ms;
            a->ids[i].use_bit = 1;
            return 1;
        }
    }
    if (a->top + 1 >= a->max_size) return 0;
    a->ids[++a->top] = (array_elem_t){ .pfn = (uint32_t)pfn,
                                     .use_bit = 1, .last_accessed = current_time_ms };
    return 1;
}

void remove_from_eviction_array(array_t *a, int pfn) {
    if (!a) return;
    for (int i = 0; i <= a->top; ++i)
        if (a->ids[i].pfn == (uint32_t)pfn) { remove_at(a, i); return; }
}

int evict(array_t *a) {
    if (!a || a->top < 0) return INVALID_PFN;
    printf("[VM %s] CHOOSE cursor=%d candidates:", get_eviction_algo_str(), a->last_index);
    for (int i = 0; i <= a->top; ++i)
        printf(" f%u(R=%u,t=%u)", a->ids[i].pfn, a->ids[i].use_bit, a->ids[i].last_accessed);
    putchar('\n');
    switch (eviction_algo) {
        case FIFO: return fifo_eviction(a);
        case RANDOM: return random_eviction(a);
        case LRU: return lru_eviction(a);
        case NRU: return nru_eviction(a);
        case CLOCK: return clock_eviction(a);
    }
    return INVALID_PFN;
}

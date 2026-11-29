#ifndef SUYZISSOS_MEMORY_H
#define SUYZISSOS_MEMORY_H
#include <stdint.h>
#include <stdbool.h>
#define PAGE_SIZE 4096UL
extern uint64_t boot_dtb_ptr;
bool memory_init(uint64_t dtb_address);
void *page_alloc(void);
bool page_free(void *address);
uint64_t memory_total_pages(void);
uint64_t memory_free_pages(void);
uint64_t memory_ram_base(void);
uint64_t memory_ram_size(void);
#endif

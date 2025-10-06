#include "boot/boot_info.h"
#include "drivers/ata/ata.h"
#include "drivers/timer/pit.h"
#include "drivers/vga/vga_console.h"
#include "kernel/arch/x86/gdt/gdt.h"
#include "kernel/arch/x86/idt/idt.h"
#include "kernel/arch/x86/pic/pic.h"
#include "kernel/arch/x86/tss/tss.h"
#include "kernel/memory/buffer_cache.h"
#include "kernel/memory/kheap.h"
#include "kernel/memory/pmm.h"
#include "kernel/memory/vmm.h"
#include <kernel/io/io.h>

void kmain(boot_info_t *boot_info) {
  vga_console_clear();
  vga_console_set_color(VGA_LIGHT_CYAN, VGA_BLACK);

  printf("=== OS Boot Sequence ===\n");
  printf("[1/11] Initializing GDT...\n");
  gdt_init();

  printf("[2/11] Initializing IDT and PIC...\n");
  idt_init();

  printf("[3/11] Unmasking IRQs...\n");
  pic_clear_mask(0);
  pic_clear_mask(1);

  printf("[4/11] Initializing PIT...\n");
  pit_init(100);

  printf("[5/11] Initializing PMM...\n");
  pmm_init(boot_info);

  printf("[6/11] Initializing Heap...\n");
  kheap_init();

  printf("[7/11] Initializing VMM...\n");
  vmm_init();

  printf("[8/11] Initializing TSS...\n");
  tss_init();

  printf("[9/11] Initializing ATA...\n");
  ata_init();

  printf("[10/11] Initializing Buffer Cache...\n");
  cache_init();

  printf("\n=== Testing Memory Subsystems ===\n");

  // Test VMM: créer un nouvel espace d'adressage
  printf("[VMM Test] Creating user address space...\n");
  address_space_t *user_as = vmm_create_address_space();
  if (user_as) {
    printf("[VMM Test] User address space created at 0x%p\n", user_as->page_directory);
    
    // Allouer une page physique
    void *phys_page = pmm_alloc_pages(0);
    if (phys_page) {
      printf("[VMM Test] Allocated physical page at 0x%p\n", phys_page);
      
      // Mapper à une adresse virtuelle user (ex: 0x400000 = 4MB)
      uintptr_t virt_addr = 0x400000;
      int ret = vmm_map_page(user_as, virt_addr, (uintptr_t)phys_page, 
                              PAGE_PRESENT | PAGE_WRITE | PAGE_USER);
      
      if (ret == 0) {
        printf("[VMM Test] Mapped virtual 0x%p -> physical 0x%p\n", 
               (void*)virt_addr, phys_page);
        
        // Vérifier le mapping
        uintptr_t resolved = vmm_get_physical_address(user_as, virt_addr);
        printf("[VMM Test] Resolution check: 0x%p -> 0x%p %s\n",
               (void*)virt_addr, (void*)resolved,
               (resolved == (uintptr_t)phys_page) ? "[OK]" : "[FAIL]");
      }
      
      // Cleanup
      vmm_unmap_page(user_as, virt_addr);
      pmm_free_pages(phys_page, 0);
    }
    
    vmm_destroy_address_space(user_as);
    printf("[VMM Test] Address space destroyed\n");
  }

  printf("\n[Cache Test] Writing and reading sector...\n");
  uint8_t test_data[512];
  for (int i = 0; i < 512; i++) {
    test_data[i] = i % 256;
  }

  cache_write_sector(1, 0, test_data);
  cache_flush();

  uint8_t read_buffer[512];
  cache_read_sector(1, 0, read_buffer);

  printf("[Cache Test] First bytes: 0x%02x 0x%02x 0x%02x 0x%02x\n",
         read_buffer[0], read_buffer[1], read_buffer[2], read_buffer[3]);

  printf("[11/11] Enabling interrupts...\n");
  asm volatile("sti");
  printf("\n");

  vga_console_set_color(VGA_GREEN, VGA_BLACK);
  printf("\n=== System Ready ===\n");
  printf("Memory: %d KB free / %d KB total\n",
         (int)(pmm_get_free_memory() / 1024),
         (int)(pmm_get_total_memory() / 1024));
  printf("TSS loaded - Ready for ring 3!\n");
  vga_console_set_color(VGA_WHITE, VGA_BLACK);

  while (1) {
    asm volatile("hlt");
  }
}
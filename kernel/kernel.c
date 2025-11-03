#include "drivers/input/keyboard.h"
#include "drivers/timer/pit.h"
#include "drivers/vga/vga_console.h"
#include "drivers/ata/ata.h"
#include "kernel/arch/x86/gdt/gdt.h"
#include "kernel/arch/x86/idt/idt.h"
#include "kernel/arch/x86/pic/pic.h"
#include "kernel/arch/x86/tss/tss.h"
#include "kernel/memory/kheap.h"
#include "kernel/memory/pmm.h"
#include "kernel/memory/vmm.h"
#include "kernel/scheduler/scheduler.h"
#include "kernel/fs/fs_init.h"
#include "kernel/fs/vfs/vfs.h"
#include <kernel/io/io.h>
#include <kernel/standard/string.h>
#include <kernel/standard/standard.h>

void kmain(boot_info_t *boot_info) {
  // Initialize VGA console
  vga_init();
  vga_set_color(VGA_COLOR_BLUE, VGA_COLOR_BLACK);

  keyboard_init();

  // Initialize GDT
  printf("[1/12] Initializing GDT...\n");
  gdt_init();

  // Initialize IDT and PIC
  printf("[2/12] Initializing IDT and PIC...\n");
  idt_init();
  pic_clear_mask(0); // Enable timer IRQ
  pic_clear_mask(1); // Enable keyboard IRQ

  // Initialize PIT (100 Hz = 10ms ticks)
  printf("[3/12] Initializing PIT at 100 Hz...\n");
  pit_init(PIT_FREQ_1000HZ);

  // Initialize memory
  printf("[4/12] Initializing PMM...\n");
  pmm_init(boot_info);

  printf("[5/12] Initializing VMM...\n");
  vmm_init();
  vmm_extend_direct_mapping(pmm_get_memory_end());

  printf("[6/12] Initializing kmap...\n");
  kmap_init();

  printf("[7/12] Finalizing PMM...\n");
  pmm_finalize_init();
  vmm_switch_to_pmm();

  printf("[8/10] Initializing Heap...\n");
  kheap_init();

  printf("[9/10] Initializing ATA...\n");
  ata_init();

  printf("[10/10] Initializing Filesystem...\n");
  fs_init();

  printf("[11/12] Initializing TSS...\n");
  tss_init();

  printf("[12/12] Enabling interrupts...\n");
  asm volatile("sti");

  // Show system status
  vga_set_color(VGA_COLOR_GREEN, VGA_COLOR_BLACK);
  printf("\n=== System Ready ===\n");
  printf("Memory: %u KB free / %u KB total\n",
         (uint32_t)(pmm_get_free_memory() / 1024),
         (uint32_t)(pmm_get_total_memory() / 1024));

  vga_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLACK);
  
  // Test filesystem - Mount FAT16
  printf("\n=== Mounting Filesystem ===\n");
  
  int mounted = 0;
  // Try mounting on drive 0 first (primary master)
  if (fs_mount_fat16(0, 0, 65536, "/") == 0) {
      printf("✓ Mounted FAT16 from drive 0\n");
      mounted = 1;
  } else {
      // Try drive 1 (primary slave)
      if (fs_mount_fat16(1, 0, 65536, "/") == 0) {
          printf("✓ Mounted FAT16 from drive 1\n");
          mounted = 1;
      }
  }
  
  if (!mounted) {
      printf("✗ No FAT16 filesystem found!\n");
      printf("  Make sure disk.img is attached as second drive\n");
      while(1) asm volatile("hlt");
  }
  
  // List root directory
  printf("\n=== Root Directory ===\n");
  vfs_node_t *root = fs_get_root();
  if (root) {
      dirent_t dirent;
      int file_count = 0;
      
      for (int i = 0; i < 20; i++) {
          if (vfs_readdir(root, i, &dirent) == 0) {
              printf("  [%s] %-12s", 
                     dirent.type == VFS_DIRECTORY ? "DIR " : "FILE",
                     dirent.name);
              
              // Try to get file size for files
              if (dirent.type == VFS_FILE) {
                  vfs_node_t *file = vfs_open(dirent.name[0] == '/' ? dirent.name : 
                                            strcpy((char[256]){"/"}, dirent.name), 0);
                  if (file) {
                      printf(" (%u bytes)", file->size);
                      vfs_close(file);
                  }
              }
              printf("\n");
              file_count++;
          } else {
              break;
          }
      }
      
      if (file_count == 0) {
          printf("  (empty)\n");
      }
  }
  
  // Try to read TEST.TXT if it exists
  printf("\n=== Reading TEST.TXT ===\n");
  vfs_node_t *test_file = vfs_open("/TEST.TXT", 0);
  if (test_file) {
      printf("✓ Opened TEST.TXT (size: %u bytes)\n", test_file->size);
      
      // Allocate buffer for file content
      char *buffer = (char*)kmalloc(test_file->size + 1);
      if (buffer) {
          memset(buffer, 0, test_file->size + 1);
          
          int bytes_read = vfs_read(test_file, 0, test_file->size, buffer);
          if (bytes_read > 0) {
              printf("✓ Read %d bytes\n", bytes_read);
              printf("\nFile content:\n");
              printf("-------------------\n");
              printf("%s", buffer);
              if (buffer[bytes_read-1] != '\n') printf("\n");
              printf("-------------------\n");
          } else {
              printf("✗ Failed to read file (error: %d)\n", bytes_read);
          }
          
          kfree(buffer);
      } else {
          printf("✗ Failed to allocate buffer\n");
      }
      
      vfs_close(test_file);
  } else {
      printf("✗ TEST.TXT not found\n");
      printf("  The disk image should contain TEST.TXT\n");
  }
  
  // Try to read another file if it exists
  printf("\n=== Reading HELLO.TXT ===\n");
  vfs_node_t *hello_file = vfs_open("/HELLO.TXT", 0);
  if (hello_file) {
      printf("✓ Opened HELLO.TXT (size: %u bytes)\n", hello_file->size);
      
      char *buffer = (char*)kmalloc(hello_file->size + 1);
      if (buffer) {
          memset(buffer, 0, hello_file->size + 1);
          
          int bytes_read = vfs_read(hello_file, 0, hello_file->size, buffer);
          if (bytes_read > 0) {
              printf("✓ Read %d bytes\n", bytes_read);
              printf("\nFile content:\n");
              printf("-------------------\n");
              printf("%s", buffer);
              if (buffer[bytes_read-1] != '\n') printf("\n");
              printf("-------------------\n");
          } else {
              printf("✗ Failed to read file\n");
          }
          
          kfree(buffer);
      }
      
      vfs_close(hello_file);
  } else {
      printf("✗ HELLO.TXT not found\n");
  }
  
  // Final status
  vga_set_color(VGA_COLOR_GREEN, VGA_COLOR_BLACK);
  printf("\n=== Filesystem Test Complete ===\n");
  vga_set_color(VGA_COLOR_WHITE, VGA_COLOR_BLACK);
  
  printf("\nSystem halted. Next step: ELF loader!\n");
  
  while (1) {
    asm volatile("hlt");
  }
}
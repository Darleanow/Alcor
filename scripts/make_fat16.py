#!/usr/bin/env python3
"""
Minimal FAT16 disk image creator for OS development
Creates disk.img only if it doesn't exist
"""

import struct
import os
import sys

def create_fat16_image(filename="disk.img", size_mb=32):
    # Check if file already exists
    if os.path.exists(filename):
        print(f"[DISK] {filename} already exists, skipping creation")
        return
    
    print(f"[DISK] Creating {filename} ({size_mb}MB FAT16)...")
    
    # Constants
    bytes_per_sector = 512
    sectors_per_cluster = 8  # 4KB clusters for 32MB disk
    reserved_sectors = 1
    num_fats = 2
    root_entries = 512
    total_sectors = (size_mb * 1024 * 1024) // bytes_per_sector
    
    # Calculate FAT size
    root_dir_sectors = (root_entries * 32) // bytes_per_sector
    data_sectors = total_sectors - reserved_sectors - root_dir_sectors
    clusters = data_sectors // sectors_per_cluster
    sectors_per_fat = ((clusters * 2) + bytes_per_sector - 1) // bytes_per_sector
    
    # Create image
    img = bytearray(total_sectors * bytes_per_sector)
    
    # Boot sector
    img[0:3] = b'\xEB\x3C\x90'
    img[3:11] = b'MSDOS5.0'
    struct.pack_into('<H', img, 0x0B, bytes_per_sector)
    img[0x0D] = sectors_per_cluster
    struct.pack_into('<H', img, 0x0E, reserved_sectors)
    img[0x10] = num_fats
    struct.pack_into('<H', img, 0x11, root_entries)
    struct.pack_into('<H', img, 0x13, 0 if total_sectors >= 65536 else total_sectors)
    img[0x15] = 0xF8  # Media type
    struct.pack_into('<H', img, 0x16, sectors_per_fat)
    struct.pack_into('<H', img, 0x18, 63)   # Sectors/track
    struct.pack_into('<H', img, 0x1A, 255)  # Heads
    struct.pack_into('<I', img, 0x20, total_sectors if total_sectors >= 65536 else 0)
    
    # Extended boot record
    img[0x24] = 0x80
    img[0x26] = 0x29
    img[0x2B:0x36] = b'NO NAME    '
    img[0x36:0x3E] = b'FAT16   '
    img[0x1FE:0x200] = b'\x55\xAA'
    
    # FAT tables
    fat_offset = reserved_sectors * bytes_per_sector
    for i in range(num_fats):
        offset = fat_offset + (i * sectors_per_fat * bytes_per_sector)
        struct.pack_into('<H', img, offset, 0xFFF8)  # Media descriptor
        struct.pack_into('<H', img, offset + 2, 0xFFFF)  # EOC
    
    # Add one test file: TEST.TXT
    root_offset = (reserved_sectors + num_fats * sectors_per_fat) * bytes_per_sector
    test_content = b"FAT16 filesystem ready!\n"
    
    # Directory entry for TEST.TXT
    entry = bytearray(32)
    entry[0:11] = b'TEST    TXT'
    entry[0x0B] = 0x20  # Archive attribute
    struct.pack_into('<H', entry, 0x1A, 2)  # First cluster = 2
    struct.pack_into('<I', entry, 0x1C, len(test_content))
    img[root_offset:root_offset + 32] = entry
    
    # File data at cluster 2
    data_start = root_offset + (root_dir_sectors * bytes_per_sector)
    img[data_start:data_start + len(test_content)] = test_content
    
    # Update FAT for file
    for i in range(num_fats):
        fat_entry_offset = fat_offset + (i * sectors_per_fat * bytes_per_sector) + (2 * 2)
        struct.pack_into('<H', img, fat_entry_offset, 0xFFFF)  # EOC for cluster 2
    
    # Write to file
    with open(filename, 'wb') as f:
        f.write(img)
    
    print(f"✓ Created {filename} ({size_mb}MB FAT16)")

if __name__ == "__main__":
    # Use first argument as filename if provided, otherwise disk.img
    filename = sys.argv[1] if len(sys.argv) > 1 else "disk.img"
    create_fat16_image(filename, 32)
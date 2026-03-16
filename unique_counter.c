#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>

#define BITMAP_SIZE (1ULL << 30)   // 1 GB (2 bits × 2^32)

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s <input_file>\n", argv[0]);
        return 1;
    }

    /* --- mmap input file --- */
    int in_fd = open(argv[1], O_RDONLY);
    if (in_fd < 0) {
        perror("open input");
        return 1;
    }

    struct stat st;
    if (fstat(in_fd, &st) != 0) {
        perror("fstat");
        return 1;
    }

    size_t input_size = st.st_size;
    size_t count = input_size / sizeof(uint32_t);

    uint32_t *data = mmap(NULL, input_size,
                          PROT_READ, MAP_PRIVATE,
                          in_fd, 0);
    if (data == MAP_FAILED) {
        perror("mmap input");
        return 1;
    }

    /* --- mmap bitmap file --- */
    int bm_fd = open("bitmap.bin", O_RDWR | O_CREAT | O_TRUNC, 0666);
    if (bm_fd < 0) {
        perror("open bitmap");
        return 1;
    }

    if (ftruncate(bm_fd, BITMAP_SIZE) != 0) {
        perror("ftruncate");
        return 1;
    }

    uint8_t *bitmap = mmap(NULL, BITMAP_SIZE,
                           PROT_READ | PROT_WRITE,
                           MAP_SHARED, bm_fd, 0);
    if (bitmap == MAP_FAILED) {
        perror("mmap bitmap");
        return 1;
    }

    for (size_t i = 0; i < count; i++) {
        uint32_t x = data[i];
	/*
	 * All you need is 2 bits per number, so every byte in bitmap stores
	 * the result of 4 numbers.
	 */
        uint8_t *byte = &bitmap[x >> 2];
        uint8_t shift = (x & 3) * 2;
        uint8_t state = (*byte >> shift) & 0x3;
	/*
	 * state machine:
	 * state == 0 --> not seen
	 * state == 1 --> seen once
	 * state == 2 --> seen more than once
	 */
        if (state == 0) {
            *byte |= (1 << shift);          // 00 -> 01
        } else if (state == 1) {
            *byte &= ~(1 << shift);
            *byte |= (2 << shift);          // 01 -> 10
        }
    }

    /* --- count results --- */
    uint64_t unique = 0;
    uint64_t seen_once = 0;

    for (uint64_t i = 0; i < BITMAP_SIZE; i++) {
        uint8_t b = bitmap[i];
        for (int j = 0; j < 4; j++) {
            uint8_t state = (b >> (j * 2)) & 0x3;
            if (state == 1) {
                unique++;
                seen_once++;
            } else if (state == 2) {
                unique++;
            }
        }
    }

    printf("Unique numbers : %lu\n", unique);
    printf("Seen once      : %lu\n", seen_once);

    /* --- cleanup --- */
    munmap(data, input_size);
    munmap(bitmap, BITMAP_SIZE);
    close(in_fd);
    close(bm_fd);

    return 0;
}


// convert the contents of stdin to their ASCII values (e.g., 
// '\n' = 10) and spit out the <prog> array used in Figure 1 in
// Thompson's paper.
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define CHUNK_SIZE 4096


int main(void) { 
    // write file contents to buffer 
    size_t capacity = CHUNK_SIZE;
    size_t length = 0; 
    char *buffer = malloc(capacity);

    if (!buffer) {
        fprintf(stderr, "Failed to allocate memory\n");
        return 1;
    }

    while (1) {
        ssize_t bytes_read = read(STDIN_FILENO,
            buffer + length,
            capacity - length);
        // Error
        if (bytes_read < 0) {
            fprintf(stderr, "Failed to read from stdin\n");
            free(buffer);
            return 1;
        }
        // EOF
        if (bytes_read == 0) {
            break;
        }

        length += bytes_read;
        // Resize buffer if needed
        if (length >= capacity) {
            capacity *= 2;
            char *tmp = realloc(buffer, capacity);
            if (!tmp) {
                fprintf(stderr, "Failed to reallocate memory\n");
                free(buffer);
                return 1;
            }
            buffer = tmp;
        }
    }

    // Print the character array (copied from seed. c :) )
    printf("char prog[] = {\n");
    for (size_t i = 0; i < length; i++) {
        printf("\t%d,%c", buffer[i], ((i + 1) % 8 == 0) ? '\n' : ' ');
    }
    printf("0 };\n");
    // Print the seed program 
    fwrite(buffer, 1, length, stdout);
    free(buffer);
	return 0;
}

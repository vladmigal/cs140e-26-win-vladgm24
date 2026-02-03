#include <assert.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "libunix.h"

// allocate buffer, read entire file into it, return it.   
// buffer is zero padded to a multiple of 4.
//
//  - <size> = exact nbytes of file.
//  - for allocation: round up allocated size to 4-byte multiple, pad
//    buffer with 0s. 
//
// fatal error: open/read of <name> fails.
//   - make sure to check all system calls for errors.
//   - make sure to close the file descriptor (this will
//     matter for later labs).
// 
void *read_file(unsigned *size, const char *name) {
    // How: 
    //    - use stat() to get the size of the file.
    //    - round up to a multiple of 4.
    //    - allocate a buffer
    //    - zero pads to a multiple of 4.
    //    - read entire file into buffer (read_exact())
    //    - fclose() the file descriptor
    //    - make sure any padding bytes have zeros.
    //    - return it.   
    // unimplemented();
    int file_ds = open(name, O_RDONLY);
    struct stat sb; 
    // basic error checking
    if (file_ds < 0) {
        panic("Error opening file %s\n", name);
    } else if (fstat(file_ds, &sb) < 0) {
        panic("Error getting file size for %s\n", name);
    }
    // write size
    *size = sb.st_size;
    // round up to nearest multiple of 4 by masking the lower 2 bits
    unsigned padded_size = (sb.st_size + 3) & ~3; 
    void *buffer = calloc(1, padded_size);
    if (!buffer) {
        panic("calloc failed for %s", name);
    }
    // uses read() under the hood
    read_exact(file_ds, buffer, sb.st_size);

    if (close(file_ds) < 0) {
        panic("Error closing file %s\n", name);
    }
    return buffer; // assume caller calls exit to free
}

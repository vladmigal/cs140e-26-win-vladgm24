// engler, cs140e: your code to find the tty-usb device on your laptop.
#include <assert.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>

#include "libunix.h"

#define _SVID_SOURCE
#include <dirent.h>
static const char *ttyusb_prefixes[] = {
    "ttyUSB",	// linux
    "ttyACM",   // linux
    "cu.SLAB_USB", // mac os
    "cu.usbserial", // mac os
    // if your system uses another name, add it.
	0
};

static int filter(const struct dirent *d) {
    // scan through the prefixes, returning 1 when you find a match.
    // 0 if there is no match.
    for (int i = 0; ttyusb_prefixes[i]; i++) {
        if (strncmp(d->d_name, ttyusb_prefixes[i], strlen(ttyusb_prefixes[i])) == 0) {
            return 1;
        }
    }
    return 0;
}

// find the TTY-usb device (if any) by using <scandir> to search for
// a device with a prefix given by <ttyusb_prefixes> in /dev
// returns:
//  - device name.
// error: panic's if 0 or more than 1 devices.
char *find_ttyusb(void) {
    // use <alphasort> in <scandir>
    // return a malloc'd name so doesn't corrupt.
    struct dirent **namelist;
    const char *tty_dir = "/dev";
    int n = scandir(tty_dir, &namelist, filter, alphasort);
    if (n < 0) {
        panic("scandir failed");
    } else if (n == 0) {
        panic("no ttyusb devices found");
    } else if (n > 1) {
        panic("multiple ttyusb devices found");
    }
    // recommended in readme
    char *fullpath = strdupf("/dev/%s", namelist[0]->d_name);

    // free memory allocated by scandir
    free(namelist[0]);
    free(namelist);
    
    return fullpath; // assume caller frees 
}

// return the most recently mounted ttyusb (the one
// mounted last).  use the modification time 
// returned by state.
char *find_ttyusb_last(void) {
    struct dirent **namelist;
    const char *tty_dir = "/dev";
    int n = scandir(tty_dir, &namelist, filter, alphasort);
    if (n < 0) {
        panic("scandir failed");
    } else if (n == 0) {
        panic("no ttyusb devices found");
    }

    int fd = -1;
    time_t newest_time = 0;
    char *newest_path = NULL;

    for (int i = 0; i < n; i++) {
        char *fullpath = strdupf("/dev/%s", namelist[i]->d_name);
        struct stat sb;
        if (stat(fullpath, &sb) < 0) {
            free(fullpath);
            panic("stat failed for %s", fullpath);
        }
        // get most recent tiem 
        if (sb.st_mtime > newest_time) {
            newest_time = sb.st_mtime;
            if (newest_path) free(newest_path);
            newest_path = fullpath; // keep this one
        } else {
            free(fullpath);
        }

        free(namelist[i]);
    }
    free(namelist);

    // free(newest_path);

    return newest_path; // assume caller frees
}

// return the oldest mounted ttyusb (the one mounted
// "first") --- use the modification returned by
// stat()
char *find_ttyusb_first(void) {
    struct dirent **namelist;
    const char *tty_dir = "/dev";
    int n = scandir(tty_dir, &namelist, filter, alphasort);
    if (n < 0) {
        panic("scandir failed");
    } else if (n == 0) {
        panic("no ttyusb devices found");
    }

    int fd = -1;
    time_t oldest_time = ~0; // set to max time
    char *oldest_path = NULL;

    for (int i = 0; i < n; i++) {
        char *fullpath = strdupf("/dev/%s", namelist[i]->d_name);
        struct stat sb;
        if (stat(fullpath, &sb) < 0) {
            free(fullpath);
            panic("stat failed for %s", fullpath);
        }
        // get the oldest time
        if (sb.st_mtime < oldest_time) {
            oldest_time = sb.st_mtime;
            if (oldest_path) free(oldest_path);
            oldest_path = fullpath; // keep this one
        } else {
            free(fullpath);
        }

        free(namelist[i]);
    }
    free(namelist);
    // free(oldest_path);

    return oldest_path; // assume caller frees 
}

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

typedef struct {
    uint32_t ratio;
    uint32_t period_us;
} XCPMForcedIdleConfig;

#define XCPM_SET_FORCED_IDLE _IOWR('X', 11, XCPMForcedIdleConfig)

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s RATIO PERIOD_US\n", argv[0]);
        return 2;
    }

    XCPMForcedIdleConfig config = {
        .ratio = (uint32_t)strtoul(argv[1], NULL, 10),
        .period_us = (uint32_t)strtoul(argv[2], NULL, 10),
    };
    if (config.ratio > 100 || config.period_us > 1000000) {
        fprintf(stderr, "Invalid ratio or period\n");
        return 2;
    }

    int fd = open("/dev/xcpm", O_RDWR);
    if (fd < 0) {
        fprintf(stderr, "Cannot open /dev/xcpm: %s\n", strerror(errno));
        return 1;
    }
    if (ioctl(fd, XCPM_SET_FORCED_IDLE, &config) < 0) {
        fprintf(stderr, "XCPM ioctl 0x%lx failed: %s\n",
                (unsigned long)XCPM_SET_FORCED_IDLE, strerror(errno));
        close(fd);
        return 1;
    }
    close(fd);
    return 0;
}

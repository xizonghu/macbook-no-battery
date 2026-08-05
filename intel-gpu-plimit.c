#include <IOKit/IOKitLib.h>
#include <mach/mach.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    uint64_t limit = 0;
    if (argc == 2) {
        char *end = NULL;
        limit = strtoull(argv[1], &end, 0);
        if (end == argv[1] || *end != '\0' || limit > UINT32_MAX) {
            fprintf(stderr, "Usage: %s [LIMIT]\n", argv[0]);
            return 2;
        }
    } else if (argc != 1) {
        fprintf(stderr, "Usage: %s [LIMIT]\n", argv[0]);
        return 2;
    }

    io_service_t service = IOServiceGetMatchingService(
        kIOMainPortDefault, IOServiceMatching("AGPM"));
    if (service == IO_OBJECT_NULL) {
        fprintf(stderr, "AGPM service not found\n");
        return 1;
    }

    io_connect_t connection = IO_OBJECT_NULL;
    kern_return_t result = IOServiceOpen(
        service, mach_task_self(), 0, &connection);
    IOObjectRelease(service);
    if (result != KERN_SUCCESS) {
        fprintf(stderr, "IOServiceOpen failed: 0x%x\n", result);
        return 1;
    }

    const char type[] = "gpu-internal-plimit-notification";
    result = IOConnectCallMethod(connection, 0x1ca5,
        &limit, 1, type, strlen(type), NULL, NULL, NULL, NULL);
    IOServiceClose(connection);
    if (result != KERN_SUCCESS) {
        fprintf(stderr, "kAGPMSetPlimit failed: 0x%x\n", result);
        return 1;
    }

    printf("Intel GPU PLimit set to %llu\n", limit);
    return 0;
}

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SMC_SELECTOR 2
#define SMC_CMD_READ_BYTES 5
#define SMC_CMD_WRITE_BYTES 6
#define SMC_CMD_READ_INDEX 8
#define SMC_CMD_READ_KEYINFO 9

typedef struct {
    uint8_t major;
    uint8_t minor;
    uint8_t build;
    uint8_t reserved;
    uint16_t release;
} SMCVersion;

typedef struct {
    uint16_t version;
    uint16_t length;
    uint32_t cpuPLimit;
    uint32_t gpuPLimit;
    uint32_t memPLimit;
} SMCPLimitData;

typedef struct {
    uint32_t dataSize;
    uint32_t dataType;
    uint8_t dataAttributes;
} SMCKeyInfoData;

typedef struct {
    uint32_t key;
    SMCVersion vers;
    SMCPLimitData pLimitData;
    SMCKeyInfoData keyInfo;
    uint8_t result;
    uint8_t status;
    uint8_t data8;
    uint32_t data32;
    uint8_t bytes[32];
} SMCParamStruct;

typedef struct {
    uint32_t size;
    uint32_t type;
    uint8_t bytes[32];
} SMCValue;

static io_connect_t connection;

static uint32_t fourcc(const char *text)
{
    return ((uint32_t)(uint8_t)text[0] << 24) |
           ((uint32_t)(uint8_t)text[1] << 16) |
           ((uint32_t)(uint8_t)text[2] << 8) |
           (uint32_t)(uint8_t)text[3];
}

static void fourcc_text(uint32_t value, char text[5])
{
    text[0] = (char)(value >> 24);
    text[1] = (char)(value >> 16);
    text[2] = (char)(value >> 8);
    text[3] = (char)value;
    text[4] = '\0';
}

static int smc_call(SMCParamStruct *input, SMCParamStruct *output)
{
    size_t output_size = sizeof(*output);
    kern_return_t result = IOConnectCallStructMethod(
        connection, SMC_SELECTOR, input, sizeof(*input), output, &output_size);

    if (result != KERN_SUCCESS) {
        fprintf(stderr, "AppleSMC call failed: 0x%x\n", result);
        return -1;
    }
    if (output->result != 0) {
        fprintf(stderr, "AppleSMC returned error: 0x%x\n", output->result);
        return -1;
    }
    return 0;
}

static int smc_key_info(const char key[5], SMCKeyInfoData *info)
{
    SMCParamStruct input = {0};
    SMCParamStruct output = {0};

    input.key = fourcc(key);
    input.data8 = SMC_CMD_READ_KEYINFO;
    if (smc_call(&input, &output) != 0)
        return -1;
    *info = output.keyInfo;
    return 0;
}

static int smc_read(const char key[5], SMCValue *value)
{
    SMCParamStruct input = {0};
    SMCParamStruct output = {0};
    SMCKeyInfoData info;

    if (smc_key_info(key, &info) != 0 || info.dataSize > sizeof(value->bytes))
        return -1;

    input.key = fourcc(key);
    input.keyInfo.dataSize = info.dataSize;
    input.data8 = SMC_CMD_READ_BYTES;
    if (smc_call(&input, &output) != 0)
        return -1;

    value->size = info.dataSize;
    value->type = info.dataType;
    memcpy(value->bytes, output.bytes, info.dataSize);
    return 0;
}

static int smc_write(const char key[5], const uint8_t *bytes, uint32_t size)
{
    SMCParamStruct input = {0};
    SMCParamStruct output = {0};
    SMCKeyInfoData info;

    if (smc_key_info(key, &info) != 0)
        return -1;
    if (size != info.dataSize || size > sizeof(input.bytes)) {
        fprintf(stderr, "%s expects %u bytes, got %u\n", key, info.dataSize, size);
        return -1;
    }

    input.key = fourcc(key);
    input.keyInfo.dataSize = size;
    input.data8 = SMC_CMD_WRITE_BYTES;
    memcpy(input.bytes, bytes, size);
    return smc_call(&input, &output);
}

static int smc_open(void)
{
    io_service_t service = IOServiceGetMatchingService(
        kIOMasterPortDefault, IOServiceMatching("AppleSMC"));
    if (service == IO_OBJECT_NULL) {
        fprintf(stderr, "AppleSMC service not found\n");
        return -1;
    }

    kern_return_t result = IOServiceOpen(service, mach_task_self(), 0, &connection);
    IOObjectRelease(service);
    if (result != KERN_SUCCESS) {
        fprintf(stderr, "Cannot open AppleSMC: 0x%x\n", result);
        return -1;
    }
    return 0;
}

static int fan_count(void)
{
    SMCValue value;
    if (smc_read("FNum", &value) != 0 || value.size < 1)
        return -1;
    return value.bytes[0];
}

static int set_fan_mode(uint8_t mode)
{
    int count = fan_count();
    if (count < 1 || count > 15)
        return -1;

    for (int fan = 0; fan < count; fan++) {
        char key[5] = {'F', "0123456789ABCDEF"[fan], 'M', 'd', '\0'};
        if (smc_write(key, &mode, sizeof(mode)) != 0)
            return -1;
    }
    return 0;
}

static int set_fan_speed(int rpm)
{
    int count = fan_count();
    if (count < 1 || count > 15)
        return -1;

    if (set_fan_mode(1) != 0)
        return -1;

    for (int fan = 0; fan < count; fan++) {
        char key[5] = {'F', "0123456789ABCDEF"[fan], 'T', 'g', '\0'};
        SMCValue value;
        uint8_t bytes[4];
        uint32_t size;

        if (smc_read(key, &value) != 0)
            return -1;
        if (value.type == fourcc("flt ") && value.size == sizeof(float)) {
            float encoded = (float)rpm;
            memcpy(bytes, &encoded, sizeof(encoded));
            size = sizeof(encoded);
        } else if (value.type == fourcc("fpe2") && value.size == 2) {
            uint16_t encoded = (uint16_t)(rpm * 4);
            bytes[0] = (uint8_t)(encoded >> 8);
            bytes[1] = (uint8_t)encoded;
            size = 2;
        } else {
            fprintf(stderr, "%s has unsupported fan format\n", key);
            return -1;
        }
        if (smc_write(key, bytes, size) != 0)
            return -1;
    }

    printf("Set %d fan(s) to %d RPM\n", count, rpm);
    return 0;
}

static int print_key(const char key[5])
{
    SMCValue value;
    char type[5];
    if (smc_read(key, &value) != 0)
        return -1;

    fourcc_text(value.type, type);
    printf("%s [%s] =", key, type);
    for (uint32_t index = 0; index < value.size; index++)
        printf(" %02x", value.bytes[index]);
    if (value.type == fourcc("fpe2") && value.size == 2) {
        unsigned raw = ((unsigned)value.bytes[0] << 8) | value.bytes[1];
        printf(" (%.0f RPM)", raw / 4.0);
    } else if (value.type == fourcc("flt ") && value.size == sizeof(float)) {
        float raw;
        memcpy(&raw, value.bytes, sizeof(raw));
        printf(" (%.0f RPM)", raw);
    }
    putchar('\n');
    return 0;
}

static int print_temperature(const char key[5])
{
    SMCValue value;
    double temperature;
    if (smc_read(key, &value) != 0)
        return -1;

    if (value.type == fourcc("sp78") && value.size == 2) {
        int16_t raw = (int16_t)(((uint16_t)value.bytes[0] << 8) | value.bytes[1]);
        temperature = raw / 256.0;
    } else if (value.type == fourcc("flt ") && value.size == sizeof(float)) {
        float raw;
        memcpy(&raw, value.bytes, sizeof(raw));
        temperature = raw;
    } else {
        fprintf(stderr, "%s has unsupported temperature format\n", key);
        return -1;
    }

    printf("%.0f\n", temperature);
    return 0;
}

static int list_keys(void)
{
    SMCValue value;
    if (smc_read("#KEY", &value) != 0 || value.size != 4)
        return -1;

    uint32_t count = ((uint32_t)value.bytes[0] << 24) |
                     ((uint32_t)value.bytes[1] << 16) |
                     ((uint32_t)value.bytes[2] << 8) |
                     value.bytes[3];
    for (uint32_t index = 0; index < count; index++) {
        SMCParamStruct input = {0};
        SMCParamStruct output = {0};
        char key[5];

        input.data8 = SMC_CMD_READ_INDEX;
        input.data32 = index;
        if (smc_call(&input, &output) != 0)
            return -1;
        fourcc_text(output.key, key);
        puts(key);
    }
    return 0;
}

static void usage(const char *name)
{
    fprintf(stderr, "Usage: %s read KEY | temp KEY | fan RPM | auto | list\n", name);
}

int main(int argc, char **argv)
{
    if (argc < 2 || smc_open() != 0) {
        usage(argv[0]);
        return 1;
    }

    int result = 1;
    if (strcmp(argv[1], "read") == 0 && argc == 3 && strlen(argv[2]) == 4) {
        result = print_key(argv[2]);
    } else if (strcmp(argv[1], "temp") == 0 && argc == 3 && strlen(argv[2]) == 4) {
        result = print_temperature(argv[2]);
    } else if (strcmp(argv[1], "fan") == 0 && argc == 3) {
        int rpm = atoi(argv[2]);
        if (rpm >= 1000 && rpm <= 7000)
            result = set_fan_speed(rpm);
    } else if (strcmp(argv[1], "auto") == 0 && argc == 2) {
        result = set_fan_mode(0);
        if (result == 0)
            puts("Restored automatic fan control");
    } else if (strcmp(argv[1], "list") == 0 && argc == 2) {
        result = list_keys();
    } else {
        usage(argv[0]);
    }

    IOServiceClose(connection);
    return result == 0 ? 0 : 1;
}

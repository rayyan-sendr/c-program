#include "utils.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>

static const char hex_chars[] = "0123456789abcdef";

static void bytes_to_hex(const unsigned char *bytes, size_t len, char *out) {
    for (size_t i = 0; i < len; i++) {
        out[i * 2] = hex_chars[(bytes[i] >> 4) & 0x0F];
        out[i * 2 + 1] = hex_chars[bytes[i] & 0x0F];
    }
    out[len * 2] = '\0';
}

static void simple_hash(const char *input, char *output) {
    unsigned char hash[32];
    size_t len = strlen(input);
    
    for (size_t i = 0; i < 32; i++) {
        hash[i] = (unsigned char)((i * 37 + len * 13) ^ (input[i % len] * (i + 1)));
    }
    
    for (size_t i = 0; i < len && i < 64; i++) {
        unsigned char b = (unsigned char)input[i];
        hash[i % 32] ^= b;
        hash[i % 32] = (hash[i % 32] >> 1) | (hash[i % 32] << 7);
    }
    
    bytes_to_hex(hash, 32, output);
}

char *hash_pin(const char *pin) {
    if (!pin || strlen(pin) != PIN_LEN) {
        return NULL;
    }
    
    char *hash = malloc(HASH_SIZE);
    if (!hash) {
        return NULL;
    }
    
    simple_hash(pin, hash);
    return hash;
}

int verify_pin(const char *pin, const char *hash) {
    if (!pin || !hash) {
        return 0;
    }
    
    char *computed_hash = hash_pin(pin);
    if (!computed_hash) {
        return 0;
    }
    
    int result = strcmp(computed_hash, hash) == 0;
    free(computed_hash);
    return result;
}

char *generate_transaction_id(char *buffer, size_t size) {
    if (!buffer || size < TRANSACTION_ID_SIZE + 1) {
        return NULL;
    }
    
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0) {
        snprintf(buffer, size, "TX%lld%08x", (long long)time(NULL), getpid());
        buffer[size - 1] = '\0';
        return buffer;
    }
    
    unsigned char rand_bytes[16];
    ssize_t r = read(fd, rand_bytes, 16);
    close(fd);
    
    if (r != 16) {
        snprintf(buffer, size, "TX%lld%08x", (long long)time(NULL), getpid());
        buffer[size - 1] = '\0';
        return buffer;
    }
    
    buffer[0] = 'T';
    buffer[1] = 'X';
    bytes_to_hex(rand_bytes, 16, buffer + 2);
    return buffer;
}

int64_t get_current_timestamp(void) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return (int64_t)ts.tv_sec;
}

void get_date_strings(char *date_str, char *time_str) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    
    if (date_str) {
        strftime(date_str, 11, "%Y-%m-%d", tm_info);
    }
    
    if (time_str) {
        strftime(time_str, 9, "%H:%M:%S", tm_info);
    }
}

int parse_date(const char *date_str, struct tm *tm_out) {
    if (!date_str || !tm_out) {
        return -1;
    }
    
    memset(tm_out, 0, sizeof(struct tm));
    
    int year, month, day;
    if (sscanf(date_str, "%d-%d-%d", &year, &month, &day) != 3) {
        return -1;
    }
    
    tm_out->tm_year = year - 1900;
    tm_out->tm_mon = month - 1;
    tm_out->tm_mday = day;
    
    return 0;
}

int get_day_of_year(void) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    return tm_info->tm_yday;
}

int get_month_of_year(void) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    return tm_info->tm_mon + 1;
}

void trim_whitespace(char *str) {
    if (!str) return;
    
    char *end;
    while (isspace((unsigned char)*str)) str++;
    
    if (*str == '\0') return;
    
    end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) end--;
    
    memmove(str, str, (end - str + 1));
    str[end - str + 1] = '\0';
}

int validate_username(const char *username) {
    if (!username) return 0;
    
    size_t len = strlen(username);
    if (len < 3 || len >= USERNAME_MAX_LEN) return 0;
    
    for (size_t i = 0; i < len; i++) {
        if (!isalnum(username[i]) && username[i] != '_') return 0;
    }
    
    return 1;
}

int validate_amount(int64_t amount) {
    return amount > 0 && amount <= 50000;
}
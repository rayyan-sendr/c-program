#ifndef UTILS_H
#define UTILS_H

#include <stddef.h>
#include <stdint.h>
#include <time.h>

#define HASH_SIZE 64
#define TRANSACTION_ID_SIZE 32
#define USERNAME_MAX_LEN 32
#define PIN_LEN 4

char *hash_pin(const char *pin);
int verify_pin(const char *pin, const char *hash);
char *generate_transaction_id(char *buffer, size_t size);
int64_t get_current_timestamp(void);
void get_date_strings(char *date_str, char *time_str);
int parse_date(const char *date_str, struct tm *tm_out);
int get_day_of_year(void);
int get_month_of_year(void);
void trim_whitespace(char *str);
int validate_username(const char *username);
int validate_amount(int64_t amount);

#endif
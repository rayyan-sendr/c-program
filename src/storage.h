#ifndef STORAGE_H
#define STORAGE_H

#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include "utils.h"

#define INITIAL_BALANCE 10000
#define MAX_TRANSACTIONS 1000
#define MAX_DAY_LIMIT 100000
#define MAX_MONTH_LIMIT 500000
#define MAX_TRANSACTION_AMOUNT 50000

typedef enum {
    TRANSACTION_DEPOSIT,
    TRANSACTION_WITHDRAW,
    TRANSACTION_TRANSFER
} TransactionType;

typedef struct {
    char id[33];
    TransactionType type;
    int64_t amount;
    int64_t timestamp;
    char date[11];
    char time[9];
    char recipient[USERNAME_MAX_LEN + 1];
} Transaction;

typedef struct {
    char username[USERNAME_MAX_LEN + 1];
    char pin_hash[HASH_SIZE];
    int64_t balance;
    int64_t day_spent;
    int64_t month_spent;
    int day_of_year;
    int month_of_year;
    int transaction_count;
    Transaction transactions[MAX_TRANSACTIONS];
    int64_t processed_ids[100];
    int processed_id_count;
} User;

typedef struct {
    int fd;
    char lock_file[512];
    char data_file[512];
    User user;
    int locked;
} Session;

int storage_init(const char *data_dir);
Session *storage_begin_transaction(const char *username);
int storage_commit(Session *session);
int storage_rollback(Session *session);
int storage_find_user(const char *username, User *user_out);
int storage_user_exists(const char *username);
int storage_create_user(const char *username, const char *pin_hash);
int storage_update_user(Session *session);
int storage_add_transaction(Session *session, const Transaction *tx);
int storage_check_duplicate_tx(Session *session, const char *tx_id);
void storage_close(void);

#endif
#ifndef TRANSACTIONS_H
#define TRANSACTIONS_H

#include "storage.h"

int transaction_deposit(Session *session, int64_t amount);
int transaction_withdraw(Session *session, int64_t amount);
int transaction_transfer(Session *session, const char *recipient, int64_t amount);
int64_t transaction_get_balance(Session *session);
int transaction_get_history(Session *session, Transaction **transactions, int *count);
int transaction_commit(Session *session);

#endif
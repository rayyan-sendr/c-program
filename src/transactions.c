#include "transactions.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int check_limits(Session *session, int64_t amount, int is_deduction) {
    if (!session) return -1;
    
    int current_day = get_day_of_year();
    int current_month = get_month_of_year();
    int64_t day_spent = session->user.day_spent;
    int64_t month_spent = session->user.month_spent;
    
    if (session->user.day_of_year != current_day) {
        day_spent = 0;
        session->user.day_of_year = current_day;
    }
    
    if (session->user.month_of_year != current_month) {
        month_spent = 0;
        session->user.month_of_year = current_month;
    }
    
    if (is_deduction) {
        if (amount > MAX_TRANSACTION_AMOUNT) {
            return -2;
        }
        
        int64_t new_day_spent = day_spent + amount;
        if (new_day_spent > MAX_DAY_LIMIT) {
            return -3;
        }
        
        int64_t new_month_spent = month_spent + amount;
        if (new_month_spent > MAX_MONTH_LIMIT) {
            return -4;
        }
    }
    
    return 0;
}

static int create_transaction(Session *session, TransactionType type, int64_t amount, const char *recipient) {
    Transaction tx;
    memset(&tx, 0, sizeof(Transaction));
    
    generate_transaction_id(tx.id, sizeof(tx.id));
    tx.type = type;
    tx.amount = amount;
    tx.timestamp = get_current_timestamp();
    
    char date_str[11], time_str[9];
    get_date_strings(date_str, time_str);
    strncpy(tx.date, date_str, sizeof(tx.date) - 1);
    strncpy(tx.time, time_str, sizeof(tx.time) - 1);
    
    if (recipient) {
        strncpy(tx.recipient, recipient, sizeof(tx.recipient) - 1);
    }
    
    if (storage_check_duplicate_tx(session, tx.id)) {
        return -10;
    }
    
    return storage_add_transaction(session, &tx);
}

int transaction_deposit(Session *session, int64_t amount) {
    if (!session || !session->locked) return -1;
    if (!validate_amount(amount)) return -2;
    
    session->user.balance += amount;
    
    if (create_transaction(session, TRANSACTION_DEPOSIT, amount, NULL) != 0) {
        session->user.balance -= amount;
        return -3;
    }
    
    return 0;
}

int transaction_withdraw(Session *session, int64_t amount) {
    if (!session || !session->locked) return -1;
    if (!validate_amount(amount)) return -2;
    
    if (session->user.balance < amount) {
        return -3;
    }
    
    if (check_limits(session, amount, 1) != 0) {
        return -4;
    }
    
    int current_day = get_day_of_year();
    int current_month = get_month_of_year();
    
    if (session->user.day_of_year != current_day) {
        session->user.day_spent = 0;
        session->user.day_of_year = current_day;
    }
    
    if (session->user.month_of_year != current_month) {
        session->user.month_spent = 0;
        session->user.month_of_year = current_month;
    }
    
    session->user.balance -= amount;
    session->user.day_spent += amount;
    session->user.month_spent += amount;
    
    if (create_transaction(session, TRANSACTION_WITHDRAW, amount, NULL) != 0) {
        session->user.balance += amount;
        session->user.day_spent -= amount;
        session->user.month_spent -= amount;
        return -5;
    }
    
    return 0;
}

int transaction_transfer(Session *session, const char *recipient, int64_t amount) {
    if (!session || !session->locked) return -1;
    if (!recipient || !validate_username(recipient)) return -2;
    if (!validate_amount(amount)) return -3;
    
    if (strcmp(session->user.username, recipient) == 0) {
        return -4;
    }
    
    User recipient_user;
    if (storage_find_user(recipient, &recipient_user) != 0) {
        return -5;
    }
    
    if (session->user.balance < amount) {
        return -6;
    }
    
    if (check_limits(session, amount, 1) != 0) {
        return -7;
    }
    
    int current_day = get_day_of_year();
    int current_month = get_month_of_year();
    
    if (session->user.day_of_year != current_day) {
        session->user.day_spent = 0;
        session->user.day_of_year = current_day;
    }
    
    if (session->user.month_of_year != current_month) {
        session->user.month_spent = 0;
        session->user.month_of_year = current_month;
    }
    
    Session *recipient_session = storage_begin_transaction(recipient);
    if (!recipient_session) {
        return -8;
    }
    
    recipient_session->user.balance += amount;
    session->user.balance -= amount;
    session->user.day_spent += amount;
    session->user.month_spent += amount;
    
    if (create_transaction(session, TRANSACTION_TRANSFER, amount, recipient) != 0) {
        session->user.balance += amount;
        session->user.day_spent -= amount;
        session->user.month_spent -= amount;
        recipient_session->user.balance -= amount;
        storage_rollback(recipient_session);
        free(recipient_session);
        return -9;
    }
    
    Transaction tx;
    memset(&tx, 0, sizeof(Transaction));
    generate_transaction_id(tx.id, sizeof(tx.id));
    tx.type = TRANSACTION_TRANSFER;
    tx.amount = amount;
    tx.timestamp = get_current_timestamp();
    
    char date_str[11], time_str[9];
    get_date_strings(date_str, time_str);
    strncpy(tx.date, date_str, sizeof(tx.date) - 1);
    strncpy(tx.time, time_str, sizeof(tx.time) - 1);
    strncpy(tx.recipient, session->user.username, sizeof(tx.recipient) - 1);
    
    if (storage_add_transaction(recipient_session, &tx) != 0) {
        storage_rollback(recipient_session);
        free(recipient_session);
        return -10;
    }
    
    if (storage_commit(recipient_session) != 0) {
        storage_rollback(recipient_session);
        free(recipient_session);
        return -11;
    }
    
    free(recipient_session);
    return 0;
}

int64_t transaction_get_balance(Session *session) {
    if (!session) return -1;
    return session->user.balance;
}

int transaction_get_history(Session *session, Transaction **transactions, int *count) {
    if (!session || !transactions || !count) return -1;
    
    *transactions = session->user.transactions;
    *count = session->user.transaction_count;
    
    return 0;
}

int transaction_commit(Session *session) {
    if (!session || !session->locked) return -1;
    return storage_commit(session);
}
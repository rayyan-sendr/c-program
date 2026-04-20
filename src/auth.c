#include "auth.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

int auth_register(const char *username, const char *pin) {
    if (!username || !pin) {
        return -1;
    }
    
    if (!validate_username(username)) {
        return -2;
    }
    
    if (strlen(pin) != PIN_LEN) {
        return -3;
    }
    
    for (int i = 0; i < PIN_LEN; i++) {
        if (!isdigit(pin[i])) {
            return -3;
        }
    }
    
    if (storage_user_exists(username)) {
        return -4;
    }
    
    char *hash = hash_pin(pin);
    if (!hash) {
        return -5;
    }
    
    int result = storage_create_user(username, hash);
    free(hash);
    
    return result;
}

Session *auth_login(const char *username, const char *pin) {
    if (!username || !pin) {
        return NULL;
    }
    
    User user;
    if (storage_find_user(username, &user) != 0) {
        return NULL;
    }
    
    if (!verify_pin(pin, user.pin_hash)) {
        return NULL;
    }
    
    return storage_begin_transaction(username);
}

int auth_logout(Session *session) {
    if (!session) {
        return -1;
    }
    
    storage_rollback(session);
    free(session);
    return 0;
}
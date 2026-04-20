#define _DEFAULT_SOURCE

#include "storage.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/file.h>
#include <sys/stat.h>

static char g_data_dir[512] = "data";
static char g_lock_file[512];
static char g_data_file[512];

static int acquire_lock(int fd, int exclusive) {
    struct flock lock;
    memset(&lock, 0, sizeof(lock));
    lock.l_type = exclusive ? F_WRLCK : F_RDLCK;
    lock.l_whence = SEEK_SET;
    lock.l_start = 0;
    lock.l_len = 0;
    
    int retries = 10;
    while (retries > 0) {
        if (fcntl(fd, F_SETLK, &lock) == 0) {
            return 0;
        }
        if (errno == EACCES || errno == EAGAIN) {
            usleep(100000);
            retries--;
            continue;
        }
        return -1;
    }
    return -1;
}

static int release_lock(int fd) {
    struct flock lock;
    memset(&lock, 0, sizeof(lock));
    lock.l_type = F_UNLCK;
    lock.l_whence = SEEK_SET;
    lock.l_start = 0;
    lock.l_len = 0;
    return fcntl(fd, F_SETLK, &lock);
}

int storage_init(const char *data_dir) {
    size_t dlen = 0;
    if (data_dir) {
        dlen = strlen(data_dir);
        if (dlen > sizeof(g_data_dir) - 10) dlen = sizeof(g_data_dir) - 10;
        strncpy(g_data_dir, data_dir, dlen);
        g_data_dir[dlen] = '\0';
    }
    
    mkdir(g_data_dir, 0755);
    
    snprintf(g_lock_file, sizeof(g_lock_file), "%.*s/lock", (int)dlen, g_data_dir);
    snprintf(g_data_file, sizeof(g_data_file), "%.*s/users.dat", (int)dlen, g_data_dir);
    
    int fd = open(g_data_file, O_CREAT | O_RDWR, 0644);
    if (fd < 0) {
        return -1;
    }
    close(fd);
    
    return 0;
}

static int load_user_from_file(const char *username, User *user_out) {
    FILE *fp = fopen(g_data_file, "r");
    if (!fp) return -1;
    
    char line[4096];
    while (fgets(line, sizeof(line), fp)) {
        User tmp;
        memset(&tmp, 0, sizeof(User));
        
        char *token = strtok(line, "|");
        if (!token) continue;
        strncpy(tmp.username, token, USERNAME_MAX_LEN);
        
        token = strtok(NULL, "|");
        if (!token) continue;
        strncpy(tmp.pin_hash, token, HASH_SIZE - 1);
        
        token = strtok(NULL, "|");
        if (!token) continue;
        tmp.balance = atoll(token);
        
        token = strtok(NULL, "|");
        if (!token) continue;
        tmp.day_spent = atoll(token);
        
        token = strtok(NULL, "|");
        if (!token) continue;
        tmp.month_spent = atoll(token);
        
        token = strtok(NULL, "|");
        if (!token) continue;
        tmp.day_of_year = atoi(token);
        
        token = strtok(NULL, "|");
        if (!token) continue;
        tmp.month_of_year = atoi(token);
        
        token = strtok(NULL, "|");
        if (!token) continue;
        tmp.transaction_count = atoi(token);
        
        if (strcmp(tmp.username, username) == 0) {
            memcpy(user_out, &tmp, sizeof(User));
            fclose(fp);
            return 0;
        }
    }
    
    fclose(fp);
    return -1;
}

int storage_user_exists(const char *username) {
    User tmp;
    return load_user_from_file(username, &tmp) == 0;
}

int storage_find_user(const char *username, User *user_out) {
    return load_user_from_file(username, user_out);
}

int storage_create_user(const char *username, const char *pin_hash) {
    if (storage_user_exists(username)) {
        return -1;
    }
    
    int lock_fd = open(g_lock_file, O_CREAT | O_RDWR, 0644);
    if (lock_fd < 0) return -1;
    
    if (acquire_lock(lock_fd, 1) != 0) {
        close(lock_fd);
        return -1;
    }
    
    FILE *fp = fopen(g_data_file, "a");
    if (!fp) {
        release_lock(lock_fd);
        close(lock_fd);
        return -1;
    }
    
    int current_day = get_day_of_year();
    int current_month = get_month_of_year();
    
    fprintf(fp, "%s|%s|%lld|%lld|%lld|%d|%d|%d\n",
            username, pin_hash,
            (long long)INITIAL_BALANCE,
            (long long)0,
            (long long)0,
            current_day,
            current_month,
            0);
    
    fclose(fp);
    release_lock(lock_fd);
    close(lock_fd);
    
    return 0;
}

static int write_user_to_temp(const char *username, const User *user) {
    char temp_file[512];
    size_t dlen = strlen(g_data_dir);
    if (dlen > sizeof(temp_file) - 20) dlen = sizeof(temp_file) - 20;
    snprintf(temp_file, sizeof(temp_file), "%.*s/temp_%d.tmp", (int)dlen, g_data_dir, getpid());
    
    FILE *temp = fopen(temp_file, "w");
    if (!temp) return -1;
    
    FILE *src = fopen(g_data_file, "r");
    if (src) {
        char line[4096];
        int found = 0;
        while (fgets(line, sizeof(line), src)) {
            User tmp;
            memset(&tmp, 0, sizeof(User));
            
            char *token = strtok(line, "|");
            if (!token) continue;
            strncpy(tmp.username, token, USERNAME_MAX_LEN);
            
            if (strcmp(tmp.username, username) != 0) {
                fputs(line, temp);
            } else {
                found = 1;
            }
        }
        fclose(src);
        
        if (!found) {
            fclose(temp);
            unlink(temp_file);
            return -1;
        }
    } else {
        fclose(temp);
        unlink(temp_file);
        return -1;
    }
    
    fprintf(temp, "%s|%s|%lld|%lld|%lld|%d|%d|%d\n",
            user->username, user->pin_hash,
            (long long)user->balance,
            (long long)user->day_spent,
            (long long)user->month_spent,
            user->day_of_year,
            user->month_of_year,
            user->transaction_count);
    
    fclose(temp);
    
    if (rename(temp_file, g_data_file) != 0) {
        unlink(temp_file);
        return -1;
    }
    
    return 0;
}

Session *storage_begin_transaction(const char *username) {
    Session *session = calloc(1, sizeof(Session));
    if (!session) return NULL;
    
    int lock_fd = open(g_lock_file, O_CREAT | O_RDWR, 0644);
    if (lock_fd < 0) {
        free(session);
        return NULL;
    }
    
    if (acquire_lock(lock_fd, 1) != 0) {
        close(lock_fd);
        free(session);
        return NULL;
    }
    
    if (load_user_from_file(username, &session->user) != 0) {
        release_lock(lock_fd);
        close(lock_fd);
        free(session);
        return NULL;
    }
    
    session->fd = lock_fd;
    session->locked = 1;
    strncpy(session->lock_file, g_lock_file, sizeof(session->lock_file) - 1);
    strncpy(session->data_file, g_data_file, sizeof(session->data_file) - 1);
    
    return session;
}

int storage_commit(Session *session) {
    if (!session || !session->locked) return -1;
    
    int result = write_user_to_temp(session->user.username, &session->user);
    
    release_lock(session->fd);
    close(session->fd);
    session->locked = 0;
    
    return result;
}

int storage_rollback(Session *session) {
    if (!session) return -1;
    
    if (session->locked) {
        release_lock(session->fd);
        close(session->fd);
        session->locked = 0;
    }
    
    return 0;
}

int storage_update_user(Session *session) {
    if (!session || !session->locked) return -1;
    return write_user_to_temp(session->user.username, &session->user);
}

int storage_add_transaction(Session *session, const Transaction *tx) {
    if (!session || !tx || !session->locked) return -1;
    
    if (session->user.transaction_count >= MAX_TRANSACTIONS) {
        return -1;
    }
    
    memcpy(&session->user.transactions[session->user.transaction_count], tx, sizeof(Transaction));
    session->user.transaction_count++;
    
    return storage_update_user(session);
}

int storage_check_duplicate_tx(Session *session, const char *tx_id) {
    if (!session || !tx_id) return 0;
    
    for (int i = 0; i < session->user.transaction_count; i++) {
        if (strcmp(session->user.transactions[i].id, tx_id) == 0) {
            return 1;
        }
    }
    
    return 0;
}

void storage_close(void) {
}
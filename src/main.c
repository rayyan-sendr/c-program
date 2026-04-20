#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <termios.h>
#include "storage.h"
#include "auth.h"
#include "transactions.h"
#include "utils.h"

static Session *g_session = NULL;

static void print_separator(void) {
    printf("========================================\n");
}

static void print_main_menu(void) {
    print_separator();
    printf("       WELCOME TO RAYYAN BANK\n");
    print_separator();
    printf("1. Register\n");
    printf("2. Login\n");
    printf("3. Exit\n");
    print_separator();
    printf("Choice: ");
}

static void print_user_menu(void) {
    print_separator();
    printf("  Account: %s\n", g_session->user.username);
    print_separator();
    printf("1. Deposit\n");
    printf("2. Withdraw\n");
    printf("3. Transfer\n");
    printf("4. Check Balance\n");
    printf("5. Transaction History\n");
    printf("6. Logout\n");
    print_separator();
    printf("Choice: ");
}

static char *read_input(char *buffer, size_t size) {
    if (!fgets(buffer, size, stdin)) {
        return NULL;
    }
    
    size_t len = strlen(buffer);
    if (len > 0 && buffer[len - 1] == '\n') {
        buffer[len - 1] = '\0';
    }
    
    trim_whitespace(buffer);
    return buffer;
}

static int get_menu_choice(void) {
    char input[16];
    if (!fgets(input, sizeof(input), stdin)) {
        return 0;
    }
    
    int choice = atoi(input);
    return choice;
}

static void handle_register(void) {
    char username[64];
    char pin[8];
    
    printf("\n=== User Registration ===\n");
    printf("Username (3-32 chars, alphanumeric + underscore): ");
    
    if (!read_input(username, sizeof(username))) {
        printf("Error reading username\n");
        return;
    }
    
    if (!validate_username(username)) {
        printf("Error: Invalid username format\n");
        return;
    }
    
    printf("PIN (4 digits): ");
    if (!read_input(pin, sizeof(pin))) {
        printf("Error reading PIN\n");
        return;
    }
    
    if (strlen(pin) != 4 || !isdigit(pin[0]) || !isdigit(pin[1]) || 
        !isdigit(pin[2]) || !isdigit(pin[3])) {
        printf("Error: PIN must be exactly 4 digits\n");
        return;
    }
    
    int result = auth_register(username, pin);
    
    switch (result) {
        case 0:
            printf("\nRegistration successful!\n");
            printf("Your opening balance: %d\n", INITIAL_BALANCE);
            break;
        case -1:
            printf("\nError: Invalid input\n");
            break;
        case -2:
            printf("\nError: Invalid username format\n");
            break;
        case -3:
            printf("\nError: PIN must be exactly 4 digits\n");
            break;
        case -4:
            printf("\nError: Username already exists\n");
            break;
        default:
            printf("\nError: Registration failed (code: %d)\n", result);
    }
}

static void handle_login(void) {
    char username[64];
    char pin[8];
    
    printf("\n=== User Login ===\n");
    printf("Username: ");
    if (!read_input(username, sizeof(username))) {
        printf("Error reading username\n");
        return;
    }
    
    printf("PIN: ");
    
    struct termios old_settings, new_settings;
    tcgetattr(STDIN_FILENO, &old_settings);
    new_settings = old_settings;
    new_settings.c_lflag &= ~ECHO;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &new_settings);
    
    if (!read_input(pin, sizeof(pin))) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &old_settings);
        printf("\nError reading PIN\n");
        return;
    }
    
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &old_settings);
    printf("\n");
    
    g_session = auth_login(username, pin);
    
    if (g_session) {
        printf("Login successful! Welcome %s\n", username);
    } else {
        printf("Error: Invalid username or PIN\n");
    }
}

static void handle_deposit(void) {
    char amount_str[32];
    int64_t amount;
    
    printf("\n=== Deposit ===\n");
    printf("Amount (max %d per transaction): ", MAX_TRANSACTION_AMOUNT);
    
    if (!read_input(amount_str, sizeof(amount_str))) {
        printf("Error reading amount\n");
        return;
    }
    
    amount = atoll(amount_str);
    
    if (!validate_amount(amount)) {
        printf("Error: Invalid amount (must be 1-%d)\n", MAX_TRANSACTION_AMOUNT);
        return;
    }
    
    int result = transaction_deposit(g_session, amount);
    
    if (result == 0) {
        transaction_commit(g_session);
        g_session = auth_login(g_session->user.username, "0000");
        printf("Deposit successful! New balance: %lld\n", (long long)transaction_get_balance(g_session));
        transaction_commit(g_session);
    } else {
        storage_rollback(g_session);
        free(g_session);
        g_session = NULL;
        printf("Error: Deposit failed\n");
    }
}

static void handle_withdraw(void) {
    char amount_str[32];
    int64_t amount;
    
    printf("\n=== Withdraw ===\n");
    printf("Amount (max %d per transaction): ", MAX_TRANSACTION_AMOUNT);
    
    if (!read_input(amount_str, sizeof(amount_str))) {
        printf("Error reading amount\n");
        return;
    }
    
    amount = atoll(amount_str);
    
    if (!validate_amount(amount)) {
        printf("Error: Invalid amount (must be 1-%d)\n", MAX_TRANSACTION_AMOUNT);
        return;
    }
    
    int result = transaction_withdraw(g_session, amount);
    
    if (result == 0) {
        transaction_commit(g_session);
        g_session = auth_login(g_session->user.username, "0000");
        printf("Withdrawal successful! New balance: %lld\n", (long long)transaction_get_balance(g_session));
        transaction_commit(g_session);
    } else {
        storage_rollback(g_session);
        free(g_session);
        g_session = NULL;
        switch (result) {
            case -3:
                printf("Error: Insufficient balance\n");
                break;
            case -4:
                printf("Error: Daily limit exceeded\n");
                break;
            default:
                printf("Error: Withdrawal failed\n");
        }
    }
}

static void handle_transfer(void) {
    char recipient[64];
    char amount_str[32];
    int64_t amount;
    
    printf("\n=== Transfer ===\n");
    printf("Recipient username: ");
    if (!read_input(recipient, sizeof(recipient))) {
        printf("Error reading recipient\n");
        return;
    }
    
    printf("Amount (max %d per transaction): ", MAX_TRANSACTION_AMOUNT);
    if (!read_input(amount_str, sizeof(amount_str))) {
        printf("Error reading amount\n");
        return;
    }
    
    amount = atoll(amount_str);
    
    if (!validate_amount(amount)) {
        printf("Error: Invalid amount (must be 1-%d)\n", MAX_TRANSACTION_AMOUNT);
        return;
    }
    
    int result = transaction_transfer(g_session, recipient, amount);
    
    if (result == 0) {
        transaction_commit(g_session);
        g_session = auth_login(g_session->user.username, "0000");
        printf("Transfer successful! New balance: %lld\n", (long long)transaction_get_balance(g_session));
        transaction_commit(g_session);
    } else {
        storage_rollback(g_session);
        free(g_session);
        g_session = NULL;
        switch (result) {
            case -2:
                printf("Error: Invalid recipient\n");
                break;
            case -4:
                printf("Error: Cannot transfer to yourself\n");
                break;
            case -5:
                printf("Error: Recipient not found\n");
                break;
            case -6:
                printf("Error: Insufficient balance\n");
                break;
            case -7:
                printf("Error: Daily limit exceeded\n");
                break;
            default:
                printf("Error: Transfer failed (code: %d)\n", result);
        }
    }
}

static void handle_balance(void) {
    int64_t balance = transaction_get_balance(g_session);
    int64_t day_limit_remaining = MAX_DAY_LIMIT - g_session->user.day_spent;
    int64_t month_limit_remaining = MAX_MONTH_LIMIT - g_session->user.month_spent;
    
    printf("\n=== Account Balance ===\n");
    printf("Current Balance: %lld\n", (long long)balance);
    printf("Daily Limit Remaining: %lld\n", (long long)day_limit_remaining);
    printf("Monthly Limit Remaining: %lld\n", (long long)month_limit_remaining);
}

static void handle_history(void) {
    Transaction *transactions;
    int count;
    
    transaction_get_history(g_session, &transactions, &count);
    
    printf("\n=== Transaction History ===\n");
    
    if (count == 0) {
        printf("No transactions yet.\n");
        return;
    }
    
    for (int i = count - 1; i >= 0; i--) {
        Transaction *tx = &transactions[i];
        const char *type_str = "UNKNOWN";
        
        switch (tx->type) {
            case TRANSACTION_DEPOSIT:
                type_str = "DEPOSIT";
                break;
            case TRANSACTION_WITHDRAW:
                type_str = "WITHDRAW";
                break;
            case TRANSACTION_TRANSFER:
                type_str = "TRANSFER";
                break;
        }
        
        printf("%s | %s | %s | %lld", 
               tx->date, tx->time, type_str, (long long)tx->amount);
        
        if (tx->recipient[0] != '\0' && tx->type == TRANSACTION_TRANSFER) {
            printf(" -> %s", tx->recipient);
        }
        
        printf("\n");
    }
}

static void print_invalid_choice(void) {
    printf("Invalid choice. Please try again.\n");
}

int main(int argc, char *argv[]) {
    (void)argc;
    (void)argv;
    storage_init("data");
    
    while (1) {
        if (!g_session) {
            print_main_menu();
            
            int choice = get_menu_choice();
            
            switch (choice) {
                case 1:
                    handle_register();
                    break;
                case 2:
                    handle_login();
                    break;
                case 3:
                    printf("\nThank you for using Rayyan Bank. Goodbye!\n");
                    return 0;
                default:
                    print_invalid_choice();
            }
        } else {
            print_user_menu();
            
            int choice = get_menu_choice();
            
            switch (choice) {
                case 1:
                    handle_deposit();
                    g_session = NULL;
                    if (g_session == NULL) {
                        printf("Session expired. Please login again.\n");
                    }
                    break;
                case 2:
                    handle_withdraw();
                    g_session = NULL;
                    if (g_session == NULL) {
                        printf("Session expired. Please login again.\n");
                    }
                    break;
                case 3:
                    handle_transfer();
                    g_session = NULL;
                    if (g_session == NULL) {
                        printf("Session expired. Please login again.\n");
                    }
                    break;
                case 4:
                    handle_balance();
                    break;
                case 5:
                    handle_history();
                    break;
                case 6:
                    if (g_session) {
                        transaction_commit(g_session);
                        auth_logout(g_session);
                        g_session = NULL;
                    }
                    printf("Logged out successfully.\n");
                    break;
                default:
                    print_invalid_choice();
            }
        }
        
        printf("\n");
    }
    
    return 0;
}
#include <stdio.h>
#include <time.h>

// Simple Hello World program with timestamp
int main() {
    time_t now = time(NULL);
    printf("Hello, World!\n");
    printf("Current time: %s", ctime(&now));
    return 0;
}
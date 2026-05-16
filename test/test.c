#include <stdio.h>

void simple_print(void) {
    size_t i = 0;
    for (; i < 10; i++) 
        fprintf(stdout, "i -> %ld \n", i);
}

int _fib(int n) {
    if (n <= 1) return n;

    return _fib(n - 1) + _fib(n - 2);
}

int _max(const int a, const int b) {
    return a > b ? a : b;
}

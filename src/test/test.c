#include <stdio.h>

typedef struct
{
    const int x;
    int y;
} foo_t;

int main()
{
    foo_t t = {
        .x = 12
    };

    t.y = 2;

    printf("This is a test program\n");

    return 0;
}
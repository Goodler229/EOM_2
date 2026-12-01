#include <stdio.h>

/*
 * Рахує "зважену суму": для кожного k від 1 до steps
 * додає до результату більше з двох чисел, помножене на k,
 * якщо a > b, або різницю (b - a), якщо ні.
 */
int weighted_sum(int a, int b, int steps)
{
    int result = 0;

    for (int k = 1; k <= steps; k++) {
        if (a > b) {
            result += a * k;
        } else {
            result += b - a;
        }
    }

    return result;
}

int main(void)
{
    printf("%d\n", weighted_sum(4, 3, 3));
    printf("%d\n", weighted_sum(2, 9, 3));

    return 0;
}

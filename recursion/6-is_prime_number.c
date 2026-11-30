#include "main.h"

/**
 * _prime_helper - checks if n has a divisor starting from i
 * @n: the number to check
 * @i: the current divisor to test
 *
 * Return: 1 if no divisor is found, 0 otherwise
 */
int _prime_helper(int n, int i)
{
	if ((long)i * i > n)
		return (1);
	if (n % i == 0)
		return (0);
	return (_prime_helper(n, i + 1));
}

/**
 * is_prime_number - checks if an integer is a prime number
 * @n: the number to check
 *
 * Return: 1 if n is a prime number, otherwise 0
 */
int is_prime_number(int n)
{
	if (n <= 1)
		return (0);
	return (_prime_helper(n, 2));
}

#include "main.h"

/**
 * _str_len - returns the length of a string
 * @s: the string
 *
 * Return: the length of s
 */
int _str_len(char *s)
{
	if (*s == '\0')
		return (0);
	return (1 + _str_len(s + 1));
}

/**
 * _check_pal - compares characters from both ends of a string
 * @left: pointer to the left character
 * @right: pointer to the right character
 *
 * Return: 1 if the characters match until the middle, 0 otherwise
 */
int _check_pal(char *left, char *right)
{
	if (left >= right)
		return (1);
	if (*left != *right)
		return (0);
	return (_check_pal(left + 1, right - 1));
}

/**
 * is_palindrome - checks if a string is a palindrome
 * @s: the string to check
 *
 * Return: 1 if s is a palindrome, 0 if not
 */
int is_palindrome(char *s)
{
	int len;

	len = _str_len(s);
	if (len == 0)
		return (1);
	return (_check_pal(s, s + len - 1));
}
